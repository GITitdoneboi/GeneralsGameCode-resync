"""Anonymous write-only mismatch intake. Bind to loopback behind a TLS proxy.

No archive is extracted or executed. Only known entries, sizes and hashes
are accepted. Storage must be private and outside any HTTP document root.
"""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import zlib
import socket
import tempfile
import threading
import time
from http.server import BaseHTTPRequestHandler, HTTPServer
from zipfile import ZipFile, BadZipFile, ZIP_STORED, ZIP_DEFLATED

MAX_UPLOAD = 32 * 1024 * 1024
MAX_EXPANDED = 256 * 1024 * 1024
MAX_STATE = 16 * 1024 * 1024
RAW_NAMES = {"state.txt", "recent-commands.bin", "pre-recovery.sav", "recovery.txt"}
SAFE_NAMES = {"diagnostic-state.txt", "report.json"}
STATE_PATTERNS = [
    r"(format|frame|slot|humans|next_object_id|object_count)=\d+",
    r"(crc|rng|object_crc|player_crc|partition_crc|ai_crc)=[0-9A-F]{8}",
    r"object_id=\d+ crc=[0-9A-F]{8}",
    r"PRIVATE_LAN_CRC_HISTORY_(BEGIN count=\d+|END)",
    r"CRC_SAMPLE source=\d+ observed=\d+ first_seen=\d+ expected=[0-9A-F]{2} received=[0-9A-F]{2} outcome=(agreed|different|incomplete)( slot[1-8]=[0-9A-F]{8}){0,8}",
    r"recent_commands=(saved|unavailable)",
]
STATE_LINE = re.compile("(?:" + "|".join(STATE_PATTERNS) + r")\Z", re.ASCII)
HEX = re.compile(r"[0-9A-F]{64}\Z")

class InvalidReport(ValueError):
    pass

def validate_archive(data: bytes, allow_full: bool):
    try:
        with ZipFile(io.BytesIO(data)) as z:
            entries = z.infolist()
            names = {e.filename for e in entries}
            if len(names) != len(entries) or names not in (SAFE_NAMES, SAFE_NAMES | RAW_NAMES):
                raise InvalidReport("Unexpected archive entries")
            if len(entries) > 6 or sum(e.file_size for e in entries) > MAX_EXPANDED:
                raise InvalidReport("Expanded size exceeds limit")
            for e in entries:
                cap = 128 * 1024 * 1024 if e.filename in RAW_NAMES else MAX_STATE
                if e.filename == "report.json":
                    cap = 32 * 1024
                if not 0 < e.file_size <= cap or e.flag_bits & 1 or e.compress_type not in (ZIP_STORED, ZIP_DEFLATED):
                    raise InvalidReport("Unsupported entry")
            m = json.loads(z.read("report.json"))
            keys = {"format", "scope", "frame", "slot", "correlationHint", "recovery", "exporterRevision", "createdUtc", "files"}
            if not isinstance(m, dict) or set(m) != keys or type(m["format"]) is not int or m["format"] != 1:
                raise InvalidReport("Invalid manifest")
            full = m["scope"] == "full"
            if (full and not allow_full) or m["scope"] not in ("full", "sanitized-metadata"):
                raise InvalidReport("Report scope not accepted")
            if names != (SAFE_NAMES | RAW_NAMES if full else SAFE_NAMES):
                raise InvalidReport("Incorrect scope")
            if type(m["frame"]) is not int or not 0 <= m["frame"] <= 2**31-1 or type(m["slot"]) is not int or not 1 <= m["slot"] <= 8:
                raise InvalidReport("Invalid frame or slot")
            if not isinstance(m["correlationHint"], str) or not re.fullmatch(r"unavailable|[0-9A-F]{24}", m["correlationHint"]):
                raise InvalidReport("Invalid correlation hint")
            if m["recovery"] not in ("unknown", "passed", "failed"):
                raise InvalidReport("Invalid recovery status")
            if not isinstance(m["exporterRevision"], str) or not re.fullmatch(r"unknown|[0-9a-f]{40}", m["exporterRevision"]):
                raise InvalidReport("Invalid revision")
            if not isinstance(m["createdUtc"], str) or not re.fullmatch(r"\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}\.\d{1,7}Z", m["createdUtc"]):
                raise InvalidReport("Invalid timestamp")
            hashes = m["files"]
            if not isinstance(hashes, dict) or set(hashes) != names - {"report.json"}:
                raise InvalidReport("Missing file digest")
            for name, digest in hashes.items():
                if not isinstance(digest, str) or not HEX.fullmatch(digest):
                    raise InvalidReport("Invalid digest")
                h = hashlib.sha256()
                remaining = z.getinfo(name).file_size
                with z.open(name) as f:
                    while remaining:
                        part = f.read(min(65536, remaining))
                        if not part:
                            raise InvalidReport("Truncated file")
                        h.update(part)
                        remaining -= len(part)
                    if f.read(1):
                        raise InvalidReport("Expanded size mismatch")
                if h.hexdigest().upper() != digest:
                    raise InvalidReport("Hash mismatch")
            state = z.read("diagnostic-state.txt").decode("utf-8")
            lines = state.splitlines()
            if not lines or any(not STATE_LINE.fullmatch(line) for line in lines):
                raise InvalidReport("Unexpected metadata")
            expected = {"format": "1", "frame": str(m["frame"]), "slot": str(m["slot"])}
            for field in ("format", "frame", "slot", "humans", "crc", "rng"):
                values = [line.split("=", 1)[1] for line in lines if line.startswith(field + "=")]
                if len(values) != 1 or (field in expected and values[0] != expected[field]):
                    raise InvalidReport("Incomplete or inconsistent metadata")
            # Dedup independent of ZIP timestamps and creation timestamps.
            identity = json.dumps({"scope": m["scope"], "files": hashes}, sort_keys=True).encode()
            return hashlib.sha256(identity).hexdigest()
    except (BadZipFile, KeyError, TypeError, UnicodeError, OSError, RuntimeError, OverflowError, zlib.error, ValueError) as exc:
        raise InvalidReport("Unreadable report") from exc

class Intake(HTTPServer):
    def __init__(self, address, storage, allow_full=False, quota=1024**3, per_minute=30, max_reports=10000):
        self.storage = Path(storage).resolve()
        self.storage.mkdir(parents=True, exist_ok=True, mode=0o700)
        self.allow_full, self.quota, self.per_minute, self.max_reports = allow_full, quota, per_minute, max_reports
        self.recent = []
        super().__init__(address, Handler)
    def get_request(self):
        sock, addr = super().get_request()
        sock.settimeout(15)
        return sock, addr
    def store(self, body, identity):
        path = self.storage / (identity + ".zip")
        if path.exists():
            return False
        existing = list(self.storage.glob("*.zip"))
        if len(existing) >= self.max_reports or sum(p.stat().st_size for p in existing) + len(body) > self.quota:
            raise OverflowError("Storage quota")
        fd, tmp = tempfile.mkstemp(prefix=".incoming-", dir=self.storage)
        try:
            with os.fdopen(fd, "wb") as f:
                f.write(body)
                f.flush()
                os.fsync(f.fileno())
            os.replace(tmp, path)
        finally:
            if os.path.exists(tmp):
                os.unlink(tmp)
        return True

class Handler(BaseHTTPRequestHandler):
    server_version = "MismatchIntake"
    sys_version = ""
    def log_message(self, *unused):
        # No IP address, account name, or request payload in application logs.
        pass
    def reply(self, code, fields):
        data = json.dumps(fields, separators=(",", ":")).encode()
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Connection", "close")
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(data)
    def do_GET(self):
        self.reply(404, {"error": "not found"})
    def do_POST(self):
        if self.path != "/v1/reports":
            self.reply(404, {"error": "not found"})
            return
        lengths = self.headers.get_all("Content-Length") or []
        if self.headers.get("Transfer-Encoding") or len(lengths) != 1 or not re.fullmatch(r"\d{1,9}", lengths[0]):
            self.reply(411, {"error": "content length required"})
            return
        size = int(lengths[0])
        if not 0 < size <= MAX_UPLOAD:
            self.reply(413, {"error": "upload too large"})
            return
        if self.headers.get("Content-Type") != "application/zip":
            self.reply(415, {"error": "expected application/zip"})
            return
        now = time.monotonic()
        self.server.recent = [t for t in self.server.recent if now-t < 60]
        if len(self.server.recent) >= self.server.per_minute:
            # Discard the already buffered bounded request before closing.
            # Otherwise Winsock can reset the connection before 429 arrives.
            try:
                remaining = size
                while remaining:
                    part = self.rfile.read(min(65536, remaining))
                    if not part:
                        return
                    remaining -= len(part)
            except OSError:
                return
            self.reply(429, {"error": "try later"})
            return
        self.server.recent.append(now)
        try:
            body = self.rfile.read(size)
            if len(body) != size:
                raise InvalidReport("Truncated request")
            identity = validate_archive(body, self.server.allow_full)
            new = self.server.store(body, identity)
        except (InvalidReport, ValueError):
            self.reply(400, {"error": "invalid or unsupported report"})
            return
        except OverflowError:
            self.reply(507, {"error": "storage full"})
            return
        except (OSError, socket.timeout):
            self.close_connection = True
            return
        self.reply(201 if new else 200, {"receipt": identity, "duplicate": not new})

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--storage", type=Path, required=True)
    p.add_argument("--port", type=int, default=8787)
    p.add_argument("--allow-full", action="store_true", help="Allow explicitly consented full archives")
    p.add_argument("--quota-mib", type=int, default=1024)
    a = p.parse_args()
    if not 1 <= a.quota_mib <= 1024*1024:
        p.error("invalid quota")
    with Intake(("127.0.0.1", a.port), a.storage, a.allow_full, a.quota_mib * 1024**2) as server:
        print(f"Write-only intake listening on loopback port {server.server_port}", flush=True)
        server.serve_forever()

if __name__ == "__main__":
    main()
