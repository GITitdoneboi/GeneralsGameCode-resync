import hashlib
import http.client
import io
import json
from pathlib import Path
import tempfile
import threading
import unittest
from zipfile import ZipFile, ZIP_DEFLATED

from intake import Intake, MAX_UPLOAD

def archive(full=False, extra=False, private=False, wrong_hash=False):
    state = "format=1\nframe=210\nslot=1\nhumans=2\ncrc=11111111\nrng=22222222\n"
    if private:
        state += "name=PRIVATE_PERSON\n"
    files = {"diagnostic-state.txt": state.encode()}
    if full:
        files.update({"state.txt": b"raw", "recent-commands.bin": b"cmd", "pre-recovery.sav": b"save", "recovery.txt": b"log"})
    m = {"format": 1, "scope": "full" if full else "sanitized-metadata", "frame": 210, "slot": 1,
         "correlationHint": "A"*24, "recovery": "passed", "exporterRevision": "unknown",
         "createdUtc": "2026-11-30T06:00:00.1234567Z",
         "files": {p: hashlib.sha256(v).hexdigest().upper() for p, v in files.items()}}
    if wrong_hash:
        m["files"]["diagnostic-state.txt"] = "0"*64
    b = io.BytesIO()
    with ZipFile(b, "w", ZIP_DEFLATED) as z:
        for p, v in files.items():
            z.writestr(p, v)
        z.writestr("report.json", json.dumps(m))
        if extra:
            z.writestr("../bad.txt", "not allowed")
    return b.getvalue()

class Tests(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.start()
    def start(self, **kwargs):
        self.server = Intake(("127.0.0.1", 0), self.dir.name, **kwargs)
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True)
        self.thread.start()
    def stop(self):
        self.server.shutdown()
        self.thread.join()
        self.server.server_close()
    def tearDown(self):
        self.stop()
        self.dir.cleanup()
    def req(self, data=None, method="POST", path="/v1/reports", headers=None):
        c = http.client.HTTPConnection("127.0.0.1", self.server.server_port, timeout=5)
        try:
            c.request(method, path, body=data, headers=headers or {"Content-Type": "application/zip"})
            r = c.getresponse()
            return r.status, json.loads(r.read())
        finally:
            c.close()
    def test_anonymous_and_private(self):
        code, result = self.req(archive())
        self.assertEqual(code, 201)
        self.assertFalse(result["duplicate"])
        code, result2 = self.req(archive())
        self.assertEqual(code, 200)
        self.assertTrue(result2["duplicate"])
        self.assertEqual(result["receipt"], result2["receipt"])
        self.assertEqual(len(list(Path(self.dir.name).glob("*.zip"))), 1)
        self.assertEqual(self.req(method="GET")[0], 404)
        self.assertEqual(self.req(method="GET", path="/v1/reports/"+result["receipt"])[0], 404)
    def test_rejection(self):
        for data in (b"not a zip", archive(extra=True), archive(private=True), archive(wrong_hash=True), archive(full=True)):
            self.assertEqual(self.req(data)[0], 400)
        self.assertEqual(self.req(b"x", headers={"Content-Type": "text/plain"})[0], 415)
        self.assertEqual(self.req(b"", headers={"Content-Type": "application/zip", "Content-Length": str(MAX_UPLOAD+1)})[0], 413)
        self.assertFalse(list(Path(self.dir.name).glob("*.zip")))
    def test_full_opt_in(self):
        self.stop()
        self.start(allow_full=True)
        self.assertEqual(self.req(archive(full=True))[0], 201)
    def test_limits(self):
        self.stop()
        self.start(quota=1, per_minute=2)
        self.assertEqual(self.req(archive())[0], 507)
        self.assertEqual(self.req(archive())[0], 507)
        self.assertEqual(self.req(archive())[0], 429)

if __name__ == "__main__":
    unittest.main(verbosity=2)
