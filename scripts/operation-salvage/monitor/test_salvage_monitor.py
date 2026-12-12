import io
import json
import os
import pathlib
import socket
import tempfile
import threading
import time
import unittest
from unittest import mock

import salvage_monitor as sm


class MonitorTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.tmp.name)
        (self.root / "salvage-road-routes.tsv").write_text("route\tpoint\tx\ty\n")
        self.network = self.root / "private-network-diagnostics-20261212-100000-000-p123-f0.txt"
        self.network.write_text(
            "header\n2026-12-12 10:00:00 frame=300 sim_fps=30.0 "
            "mismatch=0 local_ip=secret slot0_connected=1\n", encoding="utf-8"
        )
        self.checkpoint = self.root / "private-checkpoint-diagnostics.txt"
        self.checkpoint.write_text("frame=100 result=OLD\n", encoding="utf-8")
        self.units = self.root / "salvage-patrol-status.tsv"
        self.units.write_text(
            "frame\tmap\tid\troute\ttype\tx\ty\tstate\tstalled_seconds\tnearby_patrols\n"
            "300\tUSA05\t42\t2\tHumvee\t1\t2\tpatrol\t4.0\t3\n", encoding="utf-8"
        )
        self.history = sm.History(":memory:", 2)
        self.monitor = sm.Monitor(lambda: [self.root], self.history,
                                  {"network", "units", "checkpoint"}, "events",
                                  pid_provider=lambda: {123}, udp_owner=lambda port, pid: True)
        self.monitor.poll()
        self.session = self.network.stem

    def tearDown(self):
        self.monitor.close()
        self.tmp.cleanup()

    def test_discovery_and_tracked_unit_scope(self):
        sessions = self.monitor.list_sessions()
        self.assertEqual(len(sessions), 1)
        self.assertEqual(sessions[0]["peer"], 123)
        summary = sm.invoke(self.monitor, "summary", {"session": self.session, "peer": 123})
        self.assertEqual(summary["network"]["frame"], "300")
        self.assertNotIn("local_ip", summary["network"])
        unit = sm.invoke(self.monitor, "unit", {"session": self.session, "peer": 123, "id": 42})
        self.assertEqual(unit["unit"]["state"], "patrol")
        self.assertEqual(unit["scope"], "tracked_patrols_only")
        self.assertIsNone(sm.invoke(self.monitor, "unit",
                                    {"session": self.session, "peer": 123, "id": 43})["unit"])

    def test_detects_unverified_process_without_logs(self):
        self.monitor.pid_provider = lambda: {123, 456}
        self.monitor.next_discovery = 0
        self.monitor.poll()
        candidate = next(item for item in self.monitor.list_sessions() if item["peer"] == 456)
        self.assertEqual(candidate["identity"], "unverified_executable_name")
        self.assertEqual(candidate["session"], "candidate-pid-456")
        self.assertEqual(sm.invoke(self.monitor, "unit", {"session": candidate["session"],
                                                           "peer": 456, "id": 42})["scope"],
                         "unavailable_no_diagnostics")
        self.monitor.pid_provider = lambda: {123}
        self.monitor.next_discovery = 0
        self.monitor.poll()
        self.assertNotIn(456, [item["peer"] for item in self.monitor.list_sessions()])

    def test_only_new_complete_events_and_bounded_history(self):
        with self.checkpoint.open("a", encoding="utf-8") as file:
            file.write("frame=301 result=PASS local_ip=secret\nframe=302 result=")
        self.monitor.poll()
        self.assertEqual(self.monitor.events.qsize(), 1)
        with self.checkpoint.open("a", encoding="utf-8") as file:
            file.write("FAIL\nframe=303 result=PASS\n")
        self.monitor.poll()
        records = self.history.read(self.session, 123, 0, 10)
        self.assertEqual([x["data"]["frame"] for x in records], ["302", "303"])
        self.assertNotIn("secret", json.dumps(records))

    def test_shared_profile_never_attributes_patrols_or_events(self):
        second = self.root / "private-network-diagnostics-20261212-100001-000-p456-f0.txt"
        second.write_text("frame=300 sim_fps=30\n")
        self.monitor.pid_provider = lambda: {123, 456}
        self.monitor.next_discovery = 0
        self.monitor.poll()
        result = sm.invoke(self.monitor, "unit", {"session": self.session, "peer": 123, "id": 42})
        self.assertEqual(result["scope"], "unavailable_ambiguous_processes")
        self.assertIsNone(result["unit"])
        with self.checkpoint.open("a") as file:
            file.write("frame=301 result=PASS\n")
        self.monitor.poll()
        self.assertEqual(self.monitor.events.qsize(), 0)

    def test_inactive_pid_and_bounded_event_queue(self):
        event = {"timestamp": "now", "session": self.session, "peer": 123,
                 "category": "checkpoint", "data": {"frame": "1"}}
        for _ in range(260):
            self.monitor.emit(event)
        self.assertEqual(self.monitor.events.qsize(), 256)
        self.assertEqual(self.monitor.dropped, 4)
        self.monitor.pid_provider = lambda: set()
        self.monitor.next_discovery = 0
        self.monitor.poll()
        self.assertEqual(self.monitor.list_sessions(), [])

    def test_partial_patrol_snapshot_is_not_reported_as_empty(self):
        self.units.write_text("frame\tid\n300\t42", encoding="utf-8")
        self.monitor.poll()
        result = sm.invoke(self.monitor, "unit", {"session": self.session, "peer": 123, "id": 42})
        self.assertIsNone(result["unit"])
        self.assertEqual(result["scope"], "unavailable_or_snapshot_changing")

    def test_completed_network_samples_and_mismatch_events(self):
        with self.network.open("a", encoding="utf-8") as file:
            file.write("2026-12-12 10:00:05 frame=450 mismatch=1")
        self.monitor.poll()
        self.assertEqual(self.monitor.events.qsize(), 0)
        with self.network.open("a", encoding="utf-8") as file:
            file.write("\n")
        self.monitor.poll()
        self.monitor.poll()
        self.assertEqual(self.monitor.events.qsize(), 1)
        event = self.monitor.events.get_nowait()
        self.assertEqual(event["data"], {"event": "crc_mismatch", "frame": "450"})

    def test_native_startup_failure_appears_once_from_peer_log(self):
        with self.network.open("a", encoding="utf-8") as file:
            file.write("2026-12-12 10:00:05 frame=450 salvage_telemetry_error=1\n")
        self.monitor.poll()
        self.monitor.poll()
        self.assertEqual(self.monitor.events.qsize(), 1)
        event = self.monitor.events.get_nowait()
        self.assertEqual(event["data"], {"event": "telemetry_start_failed",
                                        "reason": "invalid_session", "code": "1", "frame": "450"})

    def test_existing_construction_event_fields(self):
        self.monitor.categories.add("construction")
        path = self.root / "salvage-build-trace.tsv"
        path.write_text("frame\tplan\tsite\tresult\tcan_make\tterrain\tflatness\toverlap\tpath\tshroud\tsupplies\tother\tbuild_failed\n")
        self.monitor.poll()
        with path.open("a") as file:
            file.write("333\tPower\tBase\tFAIL\t1\t0\t0\t1\t0\t0\t0\t0\t0\n")
        self.monitor.poll()
        event = self.monitor.events.get_nowait()
        self.assertEqual(event["data"]["result"], "FAIL")
        self.assertEqual(event["data"]["plan"], "Power")

    def test_mcp_framing_tools_and_errors(self):
        requests = [
            {"jsonrpc": "2.0", "id": 1, "method": "initialize",
             "params": {"protocolVersion": "2024-11-05"}},
            {"jsonrpc": "2.0", "method": "notifications/initialized"},
            {"jsonrpc": "2.0", "id": 2, "method": "tools/list"},
            {"jsonrpc": "2.0", "id": 3, "method": "tools/call",
             "params": {"name": "unit", "arguments": {
                 "session": self.session, "peer": 123, "id": 42}}},
            {"jsonrpc": "2.0", "id": 4, "method": "unknown"},
            {"jsonrpc": "2.0", "id": 5, "method": "initialize", "params": []},
        ]
        output = io.StringIO()
        sm.mcp(self.monitor, io.StringIO("".join(json.dumps(r) + "\n" for r in requests)), output)
        responses = [json.loads(line) for line in output.getvalue().splitlines()]
        self.assertEqual([r["id"] for r in responses], [1, 2, 3, 4, 5])
        self.assertEqual(responses[0]["result"]["protocolVersion"], "2024-11-05")
        self.assertEqual(len(responses[1]["result"]["tools"]), 5)
        self.assertEqual(json.loads(responses[2]["result"]["content"][0]["text"])["unit"]["id"], "42")
        self.assertEqual(responses[3]["error"]["code"], -32601)
        self.assertEqual(responses[4]["error"]["code"], -32600)

    def test_mcp_oversized_input_and_invalid_history_cursor(self):
        requests = ("x" * (1024 * 1024 + 8) + "\n" +
                    json.dumps({"jsonrpc": "2.0", "id": 6, "method": "tools/call",
                                "params": {"name": "history", "arguments": {
                                    "session": self.session, "peer": 123,
                                    "after": 2**80}}}) + "\n")
        output = io.StringIO()
        sm.mcp(self.monitor, io.StringIO(requests), output)
        responses = [json.loads(line) for line in output.getvalue().splitlines()]
        self.assertEqual(responses[0]["error"]["code"], -32600)
        self.assertTrue(responses[1]["result"]["isError"])

    def test_native_udp_discovery_events_and_unit_request(self):
        self.monitor.categories.update({"crc"})
        with mock.patch.object(sm, "PORT", 0):
            self.monitor.start()
        address = self.monitor.socket.getsockname()
        peer = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        peer.bind(("127.0.0.1", 0))
        peer.settimeout(3)
        def packet(category, data, frame=42):
            return json.dumps({"version": 1, "timestamp": "now", "session": "match",
                               "peer": 123, "port": peer.getsockname()[1],
                               "category": category, "frame": frame, "dropped": 0,
                               "data": data}).encode()
        try:
            peer.sendto(b"not-json", address)
            peer.sendto(b"x" * 8192, address)
            peer.sendto(packet("summary", {"sim_fps": 30, "traffic_sample_frame": 36,
                                            "traffic_ground_units_dropped": 2,
                                            "traffic_tracking_drops": 4,
                                            "traffic_blocker_drops": 5,
                                            "traffic_blocker_event_drops": 6,
                                            "traffic_decision_event_overwrites": 7}), address)
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline and not any(
                    item["session"] == "match" for item in self.monitor.list_sessions()):
                time.sleep(0.01)
            summary = sm.invoke(self.monitor, "summary", {"session": "match", "peer": 123})
            self.assertEqual(summary["network"]["sim_fps"], 30)
            self.assertEqual(summary["network"]["traffic_sample_frame"], 36)
            self.assertEqual(summary["network"]["traffic_ground_units_dropped"], 2)
            self.assertEqual(summary["network"]["traffic_tracking_drops"], 4)
            self.assertEqual(summary["network"]["traffic_blocker_drops"], 5)
            self.assertEqual(summary["network"]["traffic_blocker_event_drops"], 6)
            self.assertEqual(summary["network"]["traffic_decision_event_overwrites"], 7)
            self.assertFalse(summary["stale"])
            def respond():
                request, source = peer.recvfrom(1024)
                action, unit_id, token = request.decode().split()
                self.assertEqual((action, unit_id), ("unit", "42"))
                peer.sendto(packet("unit", {"request": token, "id": 42, "found": True}), source)
            responder = threading.Thread(target=respond)
            responder.start()
            result = sm.invoke(self.monitor, "unit", {"session": "match", "peer": 123, "id": 42})
            responder.join()
            self.assertTrue(result["unit"]["found"])
            peer.sendto(packet("crc", {"peers": {"0": "ABCDEF00"}}, frame=45), address)
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline and self.monitor.events.empty():
                time.sleep(0.01)
            self.assertEqual(self.monitor.events.get_nowait()["category"], "crc")
            latest = sm.invoke(self.monitor, "summary", {"session": "match", "peer": 123})
            self.assertEqual(latest["frame"], 45)
            self.assertEqual(latest["summary_frame"], 42)
            self.assertEqual(latest["summary_sampled_at"], "now")
        finally:
            peer.close()

    def test_native_multiple_peers_and_invalid_packets(self):
        with mock.patch.object(sm, "PORT", 0):
            self.monitor.start()
        address = self.monitor.socket.getsockname()
        sockets = [socket.socket(socket.AF_INET, socket.SOCK_DGRAM) for _ in range(2)]
        try:
            for number, peer in enumerate(sockets, 1):
                peer.bind(("127.0.0.1", 0))
                message = {"version": 1, "timestamp": "now", "session": "match",
                           "peer": number, "port": peer.getsockname()[1],
                           "category": "summary", "frame": 10, "dropped": 0,
                           "data": {"local_slot": number}}
                peer.sendto(json.dumps(message).encode(), address)
            message.update(session="forged", port=1)
            sockets[0].sendto(json.dumps(message).encode(), address)
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline and len(
                    [item for item in self.monitor.list_sessions()
                     if item["session"] == "match"]) < 2:
                time.sleep(0.01)
            peers = [item for item in self.monitor.list_sessions() if item["session"] == "match"]
            self.assertEqual({item["peer"] for item in peers}, {1, 2})
            self.assertNotIn("forged", {item["session"] for item in self.monitor.list_sessions()})
            self.assertEqual(sm.invoke(self.monitor, "summary", {"session": "match", "peer": 2})
                             ["network"]["local_slot"], 2)
            with self.assertRaisesRegex(ValueError, "32-bit"):
                sm.invoke(self.monitor, "unit", {"session": "match", "peer": 2, "id": 2**32})
        finally:
            for peer in sockets:
                peer.close()

    def test_native_unit_timeout_releases_pending_request(self):
        with mock.patch.object(sm, "PORT", 0):
            self.monitor.start()
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as peer:
            peer.bind(("127.0.0.1", 0))
            packet = {"version": 1, "timestamp": "now", "session": "live",
                      "peer": 123, "port": peer.getsockname()[1],
                      "category": "summary", "frame": 10, "dropped": 0, "data": {}}
            peer.sendto(json.dumps(packet).encode(), self.monitor.socket.getsockname())
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline and not any(
                    p["session"] == "live" for p in self.monitor.list_sessions()):
                time.sleep(0.01)
            with mock.patch.object(sm, "UNIT_TIMEOUT", 0.05):
                with self.assertRaisesRegex(ValueError, "timed out"):
                    sm.invoke(self.monitor, "unit", {"session": "live", "peer": 123, "id": 42})
            self.assertEqual(self.monitor.pending, {})

    def test_area_snapshot_reorders_packets_and_retains_frame_and_history(self):
        with mock.patch.object(sm, "PORT", 0):
            self.monitor.start()
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as peer:
            peer.bind(("127.0.0.1", 0))
            peer.settimeout(3)
            address = self.monitor.socket.getsockname()
            def send(category, data, frame=123):
                packet = {"version": 1, "timestamp": "sent", "session": "live",
                          "peer": 123, "port": peer.getsockname()[1],
                          "category": category, "frame": frame, "dropped": 7, "data": data}
                peer.sendto(json.dumps(packet).encode(), address)
            send("summary", {})
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline and not any(
                    p["session"] == "live" for p in self.monitor.list_sessions()):
                time.sleep(0.01)
            def respond():
                command, _ = peer.recvfrom(1024)
                action, x, y, radius, token = command.decode().split()
                self.assertEqual((action, x, y, radius), ("area", "1170", "1170", "200"))
                send("area", {"request": token, "kind": "object", "index": 1, "id": 1090})
                send("area", {"request": token, "kind": "meta", "count": 2, "matched": 2,
                              "scanned": 50, "scan_truncated": False, "x": 1170, "y": 1170,
                              "radius": 200, "captured_at": "2026-12-12T00:00:00Z"})
                send("area", {"request": token, "kind": "object", "index": 0, "id": 1137})
            responder = threading.Thread(target=respond)
            responder.start()
            result = sm.invoke(self.monitor, "area_snapshot", {"session": "live", "peer": 123,
                                                               "x": 1170, "y": 1170, "radius": 200})
            responder.join()
            self.assertTrue(result["complete"])
            self.assertEqual(result["frame"], 123)
            self.assertEqual([o["id"] for o in result["objects"]], [1137, 1090])
            self.assertEqual(result["missing_indices"], [])
            self.assertEqual(result["game_dropped_before"], 7)
            records = self.history.read("live", 123, 0, 10)
            self.assertEqual(records[0]["timestamp"], "2026-12-12T00:00:00Z")
            self.assertEqual(records[0]["category"], "area_snapshot")
            self.assertEqual(records[0]["data"], result)
            self.assertEqual(self.monitor.pending, {})

    def test_area_snapshot_reports_loss_truncation_and_bad_frame(self):
        with mock.patch.object(sm, "PORT", 0):
            self.monitor.start()
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as peer:
            peer.bind(("127.0.0.1", 0))
            peer.settimeout(3)
            address = self.monitor.socket.getsockname()
            def send(category, data, frame=123):
                peer.sendto(json.dumps({"version": 1, "timestamp": "sent", "session": "live",
                                        "peer": 123, "port": peer.getsockname()[1],
                                        "category": category, "frame": frame, "dropped": 1,
                                        "data": data}).encode(), address)
            send("summary", {})
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline and not any(
                    p["session"] == "live" for p in self.monitor.list_sessions()):
                time.sleep(0.01)
            def respond(wrong_frame):
                command, _ = peer.recvfrom(1024)
                token = command.decode().split()[-1]
                send("area", {"request": token, "kind": "meta", "count": 2, "matched": 70,
                              "scanned": 8192, "scan_truncated": True, "x": 0, "y": 0,
                              "radius": 100, "captured_at": "capture"})
                send("area", {"request": token, "kind": "object", "index": 0, "id": 5},
                     frame=124 if wrong_frame else 123)
            for wrong_frame in (False, True):
                responder = threading.Thread(target=respond, args=(wrong_frame,))
                responder.start()
                with mock.patch.object(sm, "UNIT_TIMEOUT", 0.1):
                    result = sm.invoke(self.monitor, "area_snapshot",
                                       {"session": "live", "peer": 123, "x": 0, "y": 0, "radius": 100})
                responder.join()
                self.assertFalse(result["complete"])
                self.assertFalse(result["transport_complete"])
                self.assertFalse(result["scope_complete"])
                self.assertEqual(result["missing_indices"], [1])
                self.assertIn("frame" if wrong_frame else "timed out", result["error"])
            self.assertEqual(self.monitor.pending, {})
            with self.assertRaisesRegex(ValueError, "radius"):
                sm.invoke(self.monitor, "area_snapshot",
                          {"session": "live", "peer": 123, "x": 0, "y": 0, "radius": 2001})

    @unittest.skipUnless(os.name == "nt", "Windows UDP owner table")
    def test_native_socket_owner_check(self):
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as peer:
            peer.bind(("127.0.0.1", 0))
            port = peer.getsockname()[1]
            self.assertTrue(sm.udp_owner_matches(port, os.getpid()))
            self.assertFalse(sm.udp_owner_matches(port, 0))

    @unittest.skipUnless(os.name == "nt", "Windows UDP owner table")
    def test_native_rejects_spoofed_process_id(self):
        self.monitor.udp_owner = sm.udp_owner_matches
        with mock.patch.object(sm, "PORT", 0):
            self.monitor.start()
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as peer:
            peer.bind(("127.0.0.1", 0))
            packet = {"version": 1, "timestamp": "now", "session": "live",
                      "peer": os.getpid() + 1000000, "port": peer.getsockname()[1],
                      "category": "summary", "frame": 10, "dropped": 0, "data": {}}
            peer.sendto(json.dumps(packet).encode(), self.monitor.socket.getsockname())
            time.sleep(0.1)
            self.assertFalse(any(p["session"] == "live" for p in self.monitor.list_sessions()))
            packet["peer"] = os.getpid()
            peer.sendto(json.dumps(packet).encode(), self.monitor.socket.getsockname())
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline and not any(
                    p["session"] == "live" for p in self.monitor.list_sessions()):
                time.sleep(0.01)
            self.assertTrue(any(p["session"] == "live" for p in self.monitor.list_sessions()))


if __name__ == "__main__":
    unittest.main()
