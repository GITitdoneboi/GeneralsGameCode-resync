#!/usr/bin/env python3
"""Read-only local viewer for experimental Operation Salvage diagnostics."""

# TheSuperHackers @feature Copilot 12/12/2026 Inspect existing local Salvage diagnostics without controlling the game.
import argparse
import collections
import ctypes
import csv
import datetime
import errno
import io
import json
import os
import pathlib
import queue
import re
import secrets
import socket
import sqlite3
import struct
import subprocess
import sys
import threading
import time


NETWORK_NAME = re.compile(r"private-network-diagnostics-.*-p(\d+)-f\d+\.txt$")
FIELD = re.compile(r"([a-zA-Z][a-zA-Z0-9_]*)=([^\s]+)")
NETWORK_FIELDS = re.compile(
    r"^(frame|sample_ms|sim_fps|target_fps|draw_fps|router|local|ack_ms|"
    r"rx_Bps|tx_Bps|rx_pps|tx_pps|unknown_pps|mismatch|salvage_telemetry_error|"
    r"slot\d+_(connected|engine_fps_estimate|ack_ms)|"
    r"(client|network|logic|post_logic|pacer|base|hero|reinforce|scout|"
    r"engagement|expansion_search|expansion_advance|main_base|recruit)_(avg_ms|peak_ms|n))$"
)
EVENT_FIELDS = {
    "kind", "frame", "role", "local_slot", "human_count", "result",
    "checkpoint_type", "reason", "crc_before", "crc_after", "rng_before",
    "rng_after", "snapshot_bytes", "capture_duration_ms", "worker_ms",
    "worker_stage", "worker_last_error", "bytes", "match_id", "roster_mask",
}
SOURCES = {
    "checkpoint": ("private-checkpoint-diagnostics.txt",),
    "recovery": ("private-rejoin.txt", "private-manual-checkpoints.txt"),
    "construction": ("salvage-build-trace.tsv", "salvage-expansion-trace.tsv"),
    "movement": ("salvage-stuck-trace.tsv", "salvage-overtake.tsv"),
}
TSV_COLUMNS = {
    "salvage-build-trace.tsv": (
        "frame", "plan", "site", "result", "can_make", "terrain", "flatness",
        "overlap", "path", "shroud", "supplies", "other", "build_failed",
    ),
    "salvage-expansion-trace.tsv": (
        "frame", "site", "stage", "action", "builder", "x", "y", "dock",
        "dock_x", "dock_y", "angle",
    ),
    "salvage-stuck-trace.tsv": (
        "frame", "action", "id", "type", "x", "y", "goal_x", "goal_y", "attempt",
    ),
    "salvage-overtake.tsv": ("frame", "id", "target", "phase", "side", "offset", "event"),
}
UNIT_FIELDS = {
    "frame", "map", "id", "route", "type", "x", "y", "state",
    "stalled_seconds", "nearby_patrols",
}
MAX_READ = 256 * 1024
MAX_LINE = 16 * 1024
PORT = 46193
UNIT_TIMEOUT = 2.0
NATIVE_CATEGORIES = {"summary", "unit", "area", "crc", "checkpoint", "recovery",
                     "construction", "movement", "patrol"}
TELEMETRY_FAILURES = {
    "1": "invalid_session", "2": "event_creation", "3": "thread_creation",
    "4": "winsock_startup", "5": "socket_creation", "6": "socket_bind",
    "7": "nonblocking_socket", "8": "socket_address",
}


def utc_now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def active_pids():
    if os.name != "nt":
        return set()
    result = subprocess.run(
        ["tasklist", "/FO", "CSV", "/NH"], capture_output=True, text=True,
        check=True, timeout=5,
    )
    names = {"generalszh.exe", "generalszh-salvage-lan.exe"}
    return {
        int(row[1]) for row in csv.reader(io.StringIO(result.stdout))
        if len(row) >= 2 and row[0].lower() in names and row[1].isdigit()
    }


def udp_owner_matches(port, pid):
    if os.name != "nt":
        raise OSError("live telemetry requires Windows UDP owner information")
    from ctypes import wintypes
    api = ctypes.WinDLL("iphlpapi.dll").GetExtendedUdpTable
    api.argtypes = [ctypes.c_void_p, ctypes.POINTER(wintypes.ULONG), wintypes.BOOL,
                    wintypes.ULONG, ctypes.c_int, wintypes.ULONG]
    api.restype = wintypes.DWORD
    size = wintypes.ULONG()
    status = api(None, ctypes.byref(size), False, socket.AF_INET, 1, 0)
    if status != 122 or size.value > 4 * 1024 * 1024:
        raise OSError("cannot read UDP owner table: %d" % status)
    for _ in range(2):
        buffer = ctypes.create_string_buffer(size.value)
        status = api(buffer, ctypes.byref(size), False, socket.AF_INET, 1, 0)
        if status != 122:
            break
    if status:
        raise OSError("cannot read UDP owner table: %d" % status)
    data = buffer.raw
    count = struct.unpack_from("<I", data)[0]
    if count > (len(data) - 4) // 12:
        raise OSError("invalid UDP owner table")
    loopback = struct.unpack("<I", socket.inet_aton("127.0.0.1"))[0]
    return any(address == loopback and socket.ntohs(network_port & 0xffff) == port
               and owner == pid
               for address, network_port, owner in
               struct.iter_unpack("<III", data[4:4 + count * 12]))


def profiles():
    root = os.environ.get("LOCALAPPDATA")
    if not root:
        return []
    return sorted((pathlib.Path(root) / "OperationSalvageLAN").glob("*/UserData"))


def fields(line, allowed):
    return {name: value for name, value in FIELD.findall(line) if allowed(name)}


def latest_network_line(path):
    with path.open("rb") as stream:
        stream.seek(0, os.SEEK_END)
        stream.seek(max(0, stream.tell() - MAX_READ))
        data = stream.read(MAX_READ)
    lines = data.decode("utf-8", errors="replace").splitlines(keepends=True)
    for line in reversed(lines):
        if not line.endswith("\n"):
            continue
        parsed = fields(line, NETWORK_FIELDS.fullmatch)
        if "frame" in parsed:
            return parsed
    return {}


def patrol_units(path):
    with path.open("rb") as stream:
        before = os.fstat(stream.fileno())
        data = stream.read(4 * 1024 * 1024 + 1)
        after = os.fstat(stream.fileno())
    if (len(data) > 4 * 1024 * 1024 or not data.endswith(b"\n")
            or before.st_size != after.st_size or before.st_mtime_ns != after.st_mtime_ns):
        raise OSError("patrol snapshot changed while reading or is too large")
    reader = csv.DictReader(io.StringIO(data.decode("utf-8", errors="replace")), delimiter="\t")
    if not reader.fieldnames or not UNIT_FIELDS.issubset(reader.fieldnames):
        raise OSError("patrol snapshot has incomplete columns")
    result = {}
    for row in reader:
        unit_id = row.get("id", "")
        if unit_id.isdecimal():
            result[unit_id] = {k: v for k, v in row.items() if k in UNIT_FIELDS}
    return result, datetime.datetime.fromtimestamp(
        after.st_mtime, datetime.timezone.utc
    ).isoformat()


class History:
    def __init__(self, path, limit):
        self.lock = threading.Lock()
        self.limit = limit
        self.db = sqlite3.connect(str(path), check_same_thread=False)
        self.db.execute(
            "CREATE TABLE IF NOT EXISTS events "
            "(id INTEGER PRIMARY KEY, timestamp TEXT NOT NULL, session TEXT NOT NULL, "
            "peer INTEGER NOT NULL, category TEXT NOT NULL, data TEXT NOT NULL)"
        )
        self.db.commit()

    def add(self, event):
        with self.lock:
            self.db.execute(
                "INSERT INTO events(timestamp,session,peer,category,data) VALUES(?,?,?,?,?)",
                (event["timestamp"], event["session"], event["peer"], event["category"],
                 json.dumps(event["data"], separators=(",", ":"))),
            )
            self.db.execute(
                "DELETE FROM events WHERE id <= COALESCE("
                "(SELECT id FROM events ORDER BY id DESC LIMIT 1 OFFSET ?),0)", (self.limit,)
            )
            self.db.commit()

    def read(self, session, peer, after, limit):
        with self.lock:
            rows = self.db.execute(
                "SELECT id,timestamp,category,data FROM events "
                "WHERE session=? AND peer=? AND id>? ORDER BY id LIMIT ?",
                (session, peer, after, limit),
            ).fetchall()
        return [
            {"id": row[0], "timestamp": row[1], "category": row[2],
             "data": json.loads(row[3])}
            for row in rows
        ]

    def close(self):
        with self.lock:
            self.db.close()


class Monitor:
    def __init__(self, roots, history, categories, verbosity, pid_provider=active_pids,
                 udp_owner=udp_owner_matches):
        self.roots = roots
        self.history = history
        self.categories = set(categories)
        self.verbosity = verbosity
        self.pid_provider = pid_provider
        self.udp_owner = udp_owner
        self.lock = threading.Lock()
        self.sessions = {}
        self.offsets = {}
        self.events = queue.Queue(maxsize=256)
        self.dropped = 0
        self.stop = threading.Event()
        self.thread = None
        self.found = []
        self.detected_pids = set()
        self.active_process_count = 0
        self.next_discovery = 0.0
        self.mismatch = {}
        self.failures = {}
        self.native = {}
        self.pending = {}
        self.socket = None
        self.native_thread = None
        self.owners = collections.OrderedDict()
        self.owner_error = False

    def discover(self):
        pids = self.pid_provider()
        self.detected_pids = pids
        self.active_process_count = len(pids)
        found = []
        for root in self.roots():
            if not (root / "salvage-road-routes.tsv").is_file():
                continue
            latest = {}
            for path in root.glob("private-network-diagnostics-*-p*-f*.txt"):
                match = NETWORK_NAME.fullmatch(path.name)
                if not match:
                    continue
                pid = int(match.group(1))
                if pid not in pids:
                    continue
                stamp = path.stat().st_mtime_ns
                if pid not in latest or stamp > latest[pid][0]:
                    latest[pid] = (stamp, path)
            for pid, (_, path) in latest.items():
                found.append((root, pid, path))
        return found

    def emit(self, event):
        self.history.add(event)
        try:
            self.events.put_nowait(event)
        except queue.Full:
            self.dropped += 1

    def tail(self, path, session, peer, category):
        try:
            stat = path.stat()
            key = (str(path), session, peer)
            previous = self.offsets.get(key)
            identity = (stat.st_dev, stat.st_ino)
            if previous is None or previous[0] != identity or stat.st_size < previous[1]:
                # Attach to future events only; old content is not attributed to this session.
                self.offsets[key] = (identity, stat.st_size, "")
                return
            _, offset, pending = previous
            with path.open("rb") as stream:
                stream.seek(offset)
                data = stream.read(MAX_READ)
                offset = stream.tell()
            text = pending + data.decode("utf-8", errors="replace")
            lines = text.split("\n")
            pending = lines.pop()[-MAX_LINE:]
            self.offsets[key] = (identity, offset, pending)
            for line in lines:
                if len(line) > MAX_LINE:
                    continue
                safe = fields(line, EVENT_FIELDS.__contains__)
                if category in ("construction", "movement"):
                    columns = line.rstrip("\r").split("\t")
                    names = TSV_COLUMNS[path.name]
                    if len(columns) == len(names) and columns[0].isdigit():
                        safe = {name: value[:256] for name, value in zip(names, columns)}
                        safe["source"] = path.name
                elif category == "recovery":
                    tag = line.split(" ", 1)[0]
                    if re.fullmatch(r"[A-Z][A-Z_]{1,79}", tag):
                        safe["event"] = tag
                if safe:
                    self.emit({"timestamp": utc_now(), "session": session, "peer": peer,
                               "category": category, "data": safe})
        except (FileNotFoundError, PermissionError, OSError):
            return

    def poll(self):
        now = time.monotonic()
        if now >= self.next_discovery:
            self.found = self.discover()
            self.next_discovery = now + 1.0
        found = self.found
        counts = collections.Counter(str(root) for root, _, _ in found)
        current = {}
        with self.lock:
            live_pids = {item["peer"] for item in self.native.values()
                         if now - item["seen"] <= 5}
        for root, pid, network in found:
            if pid in live_pids:
                continue
            session = network.stem
            key = (session, pid)
            try:
                summary = latest_network_line(network) if "network" in self.categories else {}
                mismatch = summary.get("mismatch")
                if mismatch == "1" and self.mismatch.get(key) != "1":
                    self.emit({"timestamp": utc_now(), "session": session, "peer": pid,
                               "category": "network",
                               "data": {"event": "crc_mismatch", "frame": summary.get("frame")}})
                if mismatch is not None:
                    self.mismatch[key] = mismatch
                failure = summary.get("salvage_telemetry_error")
                if failure and failure != self.failures.get(key):
                    self.emit({"timestamp": utc_now(), "session": session, "peer": pid,
                               "category": "network",
                               "data": {"event": "telemetry_start_failed",
                                        "reason": TELEMETRY_FAILURES.get(failure, "unknown"),
                                        "code": failure, "frame": summary.get("frame")}})
                if failure:
                    self.failures[key] = failure
                unambiguous = counts[str(root)] == 1 and self.active_process_count == 1
                unit_scope = "disabled" if "units" not in self.categories else (
                    "unavailable_ambiguous_processes" if not unambiguous else "unavailable"
                )
                units, units_updated_at = {}, None
                if "units" in self.categories and unambiguous:
                    try:
                        units, units_updated_at = patrol_units(root / "salvage-patrol-status.tsv")
                        unit_scope = "tracked_patrols_only"
                    except (FileNotFoundError, PermissionError, OSError):
                        unit_scope = "unavailable_or_snapshot_changing"
                current[key] = {
                    "session": session, "peer": pid, "profile": str(root),
                    "sampled_at": utc_now(), "network": summary, "units": units,
                    "network_updated_at": datetime.datetime.fromtimestamp(
                        network.stat().st_mtime, datetime.timezone.utc
                    ).isoformat(),
                    "units_updated_at": units_updated_at,
                    "unit_scope": unit_scope,
                }
                for category, names in SOURCES.items():
                    if category not in self.categories or not unambiguous:
                        continue
                    for name in names:
                        self.tail(root / name, session, pid, category)
            except (FileNotFoundError, PermissionError, OSError):
                continue
        # A matching executable name alone does not establish that it is Salvage.
        known_pids = {item["peer"] for item in current.values()} | live_pids
        for pid in self.detected_pids - known_pids:
            session = "candidate-pid-%d" % pid
            current[(session, pid)] = {
                "session": session, "peer": pid, "identity": "unverified_executable_name",
                "sampled_at": utc_now(), "network": {}, "units": {},
                "unit_scope": "unavailable_no_diagnostics",
            }
        self.offsets = {key: value for key, value in self.offsets.items()
                        if (key[1], key[2]) in current}
        self.mismatch = {key: value for key, value in self.mismatch.items() if key in current}
        self.failures = {key: value for key, value in self.failures.items() if key in current}
        with self.lock:
            self.sessions = current

    def run(self):
        while not self.stop.is_set():
            try:
                self.poll()
            except (OSError, sqlite3.Error, subprocess.SubprocessError) as exc:
                print("monitor error: " + str(exc), file=sys.stderr, flush=True)
            self.stop.wait(0.25)

    def start(self):
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        if os.name == "nt":
            self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        self.socket.bind(("127.0.0.1", PORT))
        self.socket.settimeout(0.2)
        self.native_thread = threading.Thread(target=self.receive, name="salvage-udp", daemon=True)
        self.native_thread.start()
        self.thread = threading.Thread(target=self.run, name="salvage-monitor", daemon=True)
        self.thread.start()

    def close(self):
        self.stop.set()
        if self.thread:
            self.thread.join()
        if self.native_thread:
            self.native_thread.join()
        if self.socket:
            self.socket.close()
        self.history.close()

    def receive(self):
        while not self.stop.is_set():
            try:
                packet, address = self.socket.recvfrom(4096)
            except socket.timeout:
                continue
            except OSError as exc:
                if exc.errno == errno.EMSGSIZE or getattr(exc, "winerror", None) == 10040:
                    self.dropped += 1
                    continue
                if not self.stop.is_set():
                    print("telemetry socket error: " + str(exc), file=sys.stderr, flush=True)
                return
            try:
                message = json.loads(packet)
                session, peer, port = message["session"], message["peer"], message["port"]
                category, frame, data = message["category"], message["frame"], message["data"]
                if (address[0] != "127.0.0.1" or type(peer) is not int or peer <= 0
                        or type(port) is not int or port != address[1]
                        or not isinstance(session, str) or not re.fullmatch(r"[A-Za-z0-9_.-]{1,64}", session)
                        or category not in NATIVE_CATEGORIES or type(frame) is not int
                        or not isinstance(data, dict) or message.get("version") != 1
                        or not isinstance(message.get("timestamp"), str)
                        or type(message.get("dropped")) is not int):
                    continue
                owner_key = (port, peer)
                now = time.monotonic()
                if now >= self.owners.get(owner_key, 0):
                    if not self.udp_owner(port, peer):
                        continue
                    self.owners[owner_key] = now + 1
                    self.owners.move_to_end(owner_key)
                    if len(self.owners) > 128:
                        self.owners.popitem(last=False)
                    self.owner_error = False
                key = (session, peer)
                with self.lock:
                    if key not in self.native and len(self.native) >= 128:
                        oldest = min(self.native, key=lambda k: self.native[k]["seen"])
                        del self.native[oldest]
                    item = self.native.setdefault(key, {"session": session, "peer": peer,
                                                        "transport": "live_udp"})
                    item.update(seen=time.monotonic(), sampled_at=message["timestamp"],
                                frame=frame, port=port, transport_dropped=message["dropped"])
                    if category == "summary" and "network" in self.categories:
                        item["network"] = data
                        item["summary_frame"] = frame
                        item["summary_sampled_at"] = message["timestamp"]
                    if category == "unit":
                        pending = self.pending.get(data.get("request"))
                        if pending and pending.get("kind") == "unit" and pending["key"] == key and pending["id"] == data.get("id"):
                            pending["data"] = data
                            pending["event"].set()
                    if category == "area":
                        pending = self.pending.get(data.get("request"))
                        if (pending and pending.get("kind") == "area" and
                                pending["key"] == key and pending["port"] == port):
                            self.receive_area(pending, frame, data)
                if category not in ("summary", "unit", "area") and category in self.categories:
                    self.emit({"timestamp": message["timestamp"], "session": session, "peer": peer,
                               "category": category, "data": {"frame": frame, **data}})
            except (UnicodeDecodeError, json.JSONDecodeError, KeyError, TypeError, ValueError):
                continue
            except OSError as exc:
                if not self.owner_error:
                    print("telemetry peer verification error: " + str(exc), file=sys.stderr, flush=True)
                    self.owner_error = True
            except sqlite3.Error as exc:
                print("telemetry history error: " + str(exc), file=sys.stderr, flush=True)

    def inspect_unit(self, session, peer, unit_id):
        key = (session, peer)
        token = secrets.token_hex(16)
        pending = {"event": threading.Event(), "kind": "unit", "key": key, "id": unit_id, "data": None}
        with self.lock:
            item = self.native.get(key)
            if not item or time.monotonic() - item["seen"] > 5:
                raise ValueError("live peer is unavailable or stale")
            if len(self.pending) >= 32:
                raise ValueError("too many pending unit requests")
            self.pending[token] = pending
            port = item["port"]
        try:
            self.socket.sendto(("unit %d %s" % (unit_id, token)).encode("ascii"),
                               ("127.0.0.1", port))
            if not pending["event"].wait(UNIT_TIMEOUT):
                raise ValueError("unit request timed out; game may be paused or telemetry packets dropped")
            return {"unit": pending["data"], "scope": "live_object", "sampled_at": utc_now()}
        finally:
            with self.lock:
                self.pending.pop(token, None)

    def receive_area(self, pending, frame, data):
        if data.get("kind") == "meta":
            count, matched, scanned = data.get("count"), data.get("matched"), data.get("scanned")
            valid = (type(count) is int and 0 <= count <= 64
                     and type(matched) is int and count <= matched <= 8192
                     and type(scanned) is int and matched <= scanned <= 8192
                     and type(data.get("scan_truncated")) is bool
                     and isinstance(data.get("captured_at"), str)
                     and (data.get("x"), data.get("y"), data.get("radius")) == pending["area"])
            if not valid or (pending["meta"] is not None and pending["meta"] != (frame, data)):
                pending["error"] = "invalid or conflicting snapshot metadata"
            else:
                pending["meta"] = (frame, data)
        elif data.get("kind") == "object":
            index = data.get("index")
            if type(index) is not int or not 0 <= index < 64 or type(data.get("id")) is not int:
                pending["error"] = "invalid snapshot object"
            elif index in pending["objects"] and pending["objects"][index] != (frame, data):
                pending["error"] = "conflicting snapshot object"
            else:
                pending["objects"][index] = (frame, data)
        else:
            pending["error"] = "invalid snapshot packet"
        if pending["meta"] is not None:
            expected_frame, meta = pending["meta"]
            if any(index >= meta["count"] or obj_frame != expected_frame
                   for index, (obj_frame, _) in pending["objects"].items()):
                pending["error"] = "snapshot packets disagree on frame or count"
            if all(index in pending["objects"] for index in range(meta["count"])):
                pending["event"].set()
        if pending["error"]:
            pending["event"].set()

    def inspect_area(self, session, peer, x, y, radius):
        key = (session, peer)
        token = secrets.token_hex(16)
        pending = {"event": threading.Event(), "kind": "area", "key": key,
                   "area": (x, y, radius), "meta": None, "objects": {}, "error": None}
        with self.lock:
            item = self.native.get(key)
            if not item or time.monotonic() - item["seen"] > 5:
                raise ValueError("live peer is unavailable or stale")
            areas = [p for p in self.pending.values() if p.get("kind") == "area"]
            if len(areas) >= 4 or any(p["key"] == key for p in areas):
                raise ValueError("too many pending area snapshots")
            pending["port"] = item["port"]
            dropped_before = item.get("transport_dropped", 0)
            self.pending[token] = pending
        try:
            self.socket.sendto(("area %d %d %d %s" % (x, y, radius, token)).encode("ascii"),
                               ("127.0.0.1", pending["port"]))
            pending["event"].wait(UNIT_TIMEOUT)
            with self.lock:
                meta = pending["meta"]
                objects = dict(pending["objects"])
                error = pending["error"]
                dropped_after = self.native.get(key, {}).get("transport_dropped", dropped_before)
            metadata = meta[1] if meta else None
            missing = ([i for i in range(metadata["count"]) if i not in objects]
                       if metadata else None)
            transport_complete = bool(metadata is not None and not missing and not error)
            scope_complete = bool(metadata is not None and not metadata["scan_truncated"]
                                  and metadata["matched"] == metadata["count"])
            result = {
                "request": token, "frame": meta[0] if meta else None,
                "metadata": metadata, "objects": [objects[i][1] for i in sorted(objects)],
                "transport_complete": transport_complete, "scope_complete": scope_complete,
                "complete": transport_complete and scope_complete,
                "missing_indices": missing,
                "error": error or (None if transport_complete else "snapshot timed out or packets were lost"),
                "game_dropped_before": dropped_before, "game_dropped_after": dropped_after,
                "monitor_event_queue_dropped": self.dropped,
            }
            self.history.add({"timestamp": metadata["captured_at"] if metadata else utc_now(),
                              "session": session, "peer": peer,
                              "category": "area_snapshot", "data": result})
            return result
        finally:
            with self.lock:
                self.pending.pop(token, None)

    def list_sessions(self):
        with self.lock:
            now = time.monotonic()
            for key in [key for key, item in self.native.items() if now - item["seen"] > 30]:
                del self.native[key]
            native = [
                {k: v for k, v in item.items() if k not in ("network", "seen", "port")}
                | {"stale": now - item["seen"] > 5}
                for item in self.native.values()
            ]
            native_pids = {item["peer"] for item in native if not item["stale"]}
            return native + [
                {k: v for k, v in item.items() if k not in ("units", "network")}
                for item in self.sessions.values()
                if item["peer"] not in native_pids
            ]

    def session(self, session, peer):
        with self.lock:
            native = self.native.get((session, peer))
            if native:
                return {k: v for k, v in native.items() if k not in ("seen", "port")} | {
                    "stale": time.monotonic() - native["seen"] > 5, "units": {},
                    "unit_scope": "live_object"}
            data = self.sessions.get((session, peer))
            if data is None:
                raise ValueError("unknown or inactive session/peer")
            return json.loads(json.dumps(data))


TOOLS = [
    {"name": "list_peers", "description": "List detected local peers and session identifiers.",
     "inputSchema": {"type": "object", "properties": {}}},
    {"name": "summary", "description": "Read latest available network and performance sample.",
     "inputSchema": {"type": "object", "properties": {"session": {"type": "string"},
                     "peer": {"type": "integer"}}, "required": ["session", "peer"]}},
    {"name": "unit", "description": "Inspect a live object by ID, or a tracked patrol from legacy logs.",
     "inputSchema": {"type": "object", "properties": {"session": {"type": "string"},
                     "peer": {"type": "integer"}, "id": {"type": "integer"}},
                     "required": ["session", "peer", "id"]}},
    {"name": "area_snapshot", "description": "Capture a bounded single-frame snapshot of nearby objects; incomplete results explicitly report truncation or missing packets.",
     "inputSchema": {"type": "object", "properties": {"session": {"type": "string"},
                     "peer": {"type": "integer"}, "x": {"type": "integer"},
                     "y": {"type": "integer"}, "radius": {"type": "integer"}},
                     "required": ["session", "peer", "x", "y", "radius"]}},
    {"name": "history", "description": "Read bounded, locally recorded diagnostic events.",
     "inputSchema": {"type": "object", "properties": {"session": {"type": "string"},
                     "peer": {"type": "integer"}, "after": {"type": "integer"},
                     "limit": {"type": "integer"}}, "required": ["session", "peer"]}},
]


def invoke(monitor, name, args):
    if name == "list_peers":
        return monitor.list_sessions()
    if not isinstance(args, dict):
        raise ValueError("tool arguments must be an object")
    session, peer = args["session"], args["peer"]
    if not isinstance(session, str) or len(session) > 256 or type(peer) is not int or not 0 <= peer <= 0xffffffff:
        raise ValueError("session must be a short string and peer must be a 32-bit unsigned integer")
    if name == "history":
        after, limit = args.get("after", 0), args.get("limit", 50)
        if type(after) is not int or not 0 <= after <= 0x7fffffffffffffff:
            raise ValueError("after must be a nonnegative 64-bit integer")
        if type(limit) is not int or not 1 <= limit <= 200:
            raise ValueError("limit must be between 1 and 200")
        return monitor.history.read(session, peer, after, limit)
    data = monitor.session(session, peer)
    if name == "summary":
        data.pop("units")
        return data
    if name == "unit":
        if type(args["id"]) is not int or not 0 <= args["id"] <= 0xffffffff:
            raise ValueError("id must be a 32-bit unsigned integer")
        if data.get("transport") == "live_udp":
            if "units" not in monitor.categories:
                raise ValueError("unit inspection is disabled")
            return monitor.inspect_unit(session, peer, args["id"])
        unit = data["units"].get(str(args["id"]))
        return {"unit": unit, "scope": data["unit_scope"], "sampled_at": data["sampled_at"]}
    if name == "area_snapshot":
        if data.get("transport") != "live_udp" or "units" not in monitor.categories:
            raise ValueError("area snapshots require enabled live unit diagnostics")
        x, y, radius = args["x"], args["y"], args["radius"]
        if (type(x) is not int or type(y) is not int or type(radius) is not int
                or not -100000 <= x <= 100000 or not -100000 <= y <= 100000
                or not 1 <= radius <= 2000):
            raise ValueError("coordinates must be integers within +/-100000 and radius between 1 and 2000")
        return monitor.inspect_area(session, peer, x, y, radius)
    raise ValueError("unknown tool")


def mcp(monitor, input_stream, output_stream):
    while True:
        line = input_stream.readline(1024 * 1024 + 1)
        if not line:
            return
        request = None
        try:
            if len(line) > 1024 * 1024:
                while line and not line.endswith("\n"):
                    line = input_stream.readline(1024 * 1024 + 1)
                raise ValueError("request exceeds size limit")
            request = json.loads(line)
            if not isinstance(request, dict) or request.get("jsonrpc") != "2.0":
                raise ValueError("invalid JSON-RPC request")
            method = request.get("method")
            params = request.get("params", {})
            if not isinstance(params, dict):
                raise ValueError("params must be an object")
            if method == "initialize":
                version = params.get("protocolVersion", "2024-11-05")
                if version not in ("2024-11-05", "2025-03-26"):
                    version = "2024-11-05"
                result = {"protocolVersion": version, "capabilities": {"tools": {}},
                          "serverInfo": {"name": "salvage-monitor", "version": "0.1.0"}}
            elif method == "tools/list":
                result = {"tools": TOOLS}
            elif method == "tools/call":
                try:
                    value = invoke(monitor, params["name"], params.get("arguments", {}))
                    result = {"content": [{"type": "text", "text": json.dumps(value)}]}
                except (KeyError, ValueError, TypeError) as exc:
                    result = {"isError": True, "content": [{"type": "text", "text": str(exc)}]}
            elif method == "ping":
                result = {}
            elif isinstance(method, str) and method.startswith("notifications/"):
                continue
            else:
                raise LookupError("method not found")
            if "id" not in request:
                continue
            response = {"jsonrpc": "2.0", "id": request["id"], "result": result}
        except (ValueError, TypeError, LookupError) as exc:
            code = -32700 if isinstance(exc, json.JSONDecodeError) else (
                -32601 if isinstance(exc, LookupError) else -32600
            )
            response = {"jsonrpc": "2.0", "id": request.get("id") if isinstance(request, dict) else None,
                        "error": {"code": code, "message": str(exc)}}
        output_stream.write(json.dumps(response, separators=(",", ":")) + "\n")
        output_stream.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mcp", action="store_true", help="serve local MCP over standard input/output")
    parser.add_argument("--profile", action="append", default=[], help="additional UserData directory")
    parser.add_argument("--history", help="SQLite history location")
    parser.add_argument("--history-limit", type=int, default=10000)
    parser.add_argument("--categories", default="network,units,crc,checkpoint,recovery,construction,movement,patrol")
    parser.add_argument("--verbosity", choices=("normal", "events"), default="events")
    args = parser.parse_args()
    if args.history_limit < 1:
        parser.error("--history-limit must be positive")
    categories = set(args.categories.split(","))
    allowed = {"network", "units", "crc", "patrol", *SOURCES}
    if categories - allowed:
        parser.error("unknown categories: " + ", ".join(sorted(categories - allowed)))
    default_dir = pathlib.Path(os.environ.get("LOCALAPPDATA", pathlib.Path.home())) / "OperationSalvageMonitor"
    path = pathlib.Path(args.history) if args.history else default_dir / "history.sqlite3"
    path.parent.mkdir(parents=True, exist_ok=True)
    monitor = Monitor(lambda: list(dict.fromkeys(profiles() + [pathlib.Path(p) for p in args.profile])),
                      History(path, args.history_limit), categories, args.verbosity)
    monitor.start()
    try:
        if args.mcp:
            mcp(monitor, sys.stdin, sys.stdout)
        else:
            next_summary = 0.0
            while True:
                now = time.monotonic()
                if now >= next_summary:
                    peers = []
                    for peer in monitor.list_sessions():
                        try:
                            summary = monitor.session(peer["session"], peer["peer"])
                            summary.pop("units")
                            peers.append(summary)
                        except ValueError:
                            pass
                    print(json.dumps({"peers": peers, "dropped_events": monitor.dropped}), flush=True)
                    next_summary = now + 1
                try:
                    event = monitor.events.get(timeout=0.1)
                    if args.verbosity == "events":
                        print(json.dumps(event), flush=True)
                except queue.Empty:
                    pass
    except KeyboardInterrupt:
        pass
    finally:
        monitor.close()


if __name__ == "__main__":
    main()
