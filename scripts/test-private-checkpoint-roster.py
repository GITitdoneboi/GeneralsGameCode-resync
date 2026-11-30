"""Exercise the offline roster auditor using malformed and valid snapshot blocks."""
from contextlib import redirect_stdout
import importlib.util
import io
from pathlib import Path
import struct
import tempfile

script=Path(__file__).with_name("audit-private-checkpoint-roster.py")
spec=importlib.util.spec_from_file_location("roster_audit",script)
mod=importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

def snapshot(ids=(1,9,20), keys=(1,2,1), *, version=12, toc_version=1,
             frame=100, toc=((1,b"UnitA"),(2,b"UnitB")), block_size=5,
             count=None, append=b""):
    body=bytearray(struct.pack("<BIBI",version,frame,toc_version,len(toc)))
    for key,name in toc:
        body+=bytes([len(name)])+name+struct.pack("<H",key)
    body+=struct.pack("<I",len(ids) if count is None else count)
    for key,objid in zip(keys,ids):
        body+=struct.pack("<HIBI",key,block_size,9,objid)
    body+=append
    name=b"CHUNK_GameLogic"
    return bytes([len(name)])+name+struct.pack("<I",len(body))+body

cases=[
 ("valid",snapshot(),21,100,True),
 ("valid_gap",snapshot(),100,100,True),
 ("duplicate",snapshot(ids=(1,9,9)),21,100,False),
 ("zero_id",snapshot(ids=(1,0,20)),21,100,False),
 ("counter_equal",snapshot(),20,100,False),
 ("counter_lower",snapshot(),9,100,False),
 ("unknown_template",snapshot(keys=(1,9,1)),21,100,False),
 ("duplicate_template",snapshot(toc=((1,b"UnitA"),(1,b"UnitB"))),21,100,False),
 ("empty_template",snapshot(toc=((1,b"UnitA"),(2,b""))),21,100,False),
 ("invalid_frame",snapshot(),21,101,False),
 ("invalid_logic_version",snapshot(version=11),21,100,False),
 ("invalid_toc_version",snapshot(toc_version=2),21,100,False),
 ("truncated_chunk",snapshot()[:-1],21,100,False),
 ("short_object",snapshot(block_size=4),21,100,False),
 ("oversized_object",snapshot(block_size=99999),21,100,False),
 ("object_count_too_large",snapshot(count=4),21,100,False),
 ("missing_chunk",b"",21,100,False),
]
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/"fixture.sav"
    for name,data,counter,frame,valid in cases:
        p.write_bytes(data)
        try:
            with redirect_stdout(io.StringIO()):
                mod.audit(p,counter,frame)
            result=True
        except (ValueError,struct.error,UnicodeDecodeError):
            result=False
        if result!=valid:raise AssertionError(name)
    p.write_bytes(snapshot())
    for valid,body in [(True,"object 1 UnitA\nobject 9 UnitB\nobject 20 UnitA\n"),(False,"object 1 UnitA\nobject 9 WRONG\nobject 20 UnitA\n"),(False,"object 1 UnitA\nobject 1 UnitA\nobject 9 UnitB\nobject 20 UnitA\n")]:
        dump=Path(d)/"dump.txt";dump.write_text(body,encoding="utf-8")
        try:
            with redirect_stdout(io.StringIO()):
                mod.audit(p,21,100,dump)
            result=True
        except ValueError: result=False
        assert result==valid
print(f"CHECKPOINT_ROSTER_AUDITOR_TEST_PASS cases={len(cases)+3}")
