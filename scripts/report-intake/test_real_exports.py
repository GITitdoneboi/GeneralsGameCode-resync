import http.client
import json
from pathlib import Path
import tempfile, threading, sys
from intake import Intake
with tempfile.TemporaryDirectory() as d:
    with Intake(("127.0.0.1", 0), d, allow_full=True) as s:
        t=threading.Thread(target=s.serve_forever,daemon=True)
        t.start()
        try:
            receipts=[]
            for report in sorted(Path(sys.argv[1]).glob("*.zip")):
                c=http.client.HTTPConnection("127.0.0.1",s.server_port,timeout=10)
                c.request("POST","/v1/reports",body=report.read_bytes(),headers={"Content-Type":"application/zip"})
                r=c.getresponse()
                receipt=json.loads(r.read())
                assert r.status==201,(report,r.status,receipt)
                receipts.append(receipt["receipt"])
                c.close()
            assert len(set(receipts))==3
            print("ANONYMOUS_REAL_REPORTS_3_PASS")
        finally:
            s.shutdown()
            t.join()
