"""Check a trusted private checkpoint (GameLogic version 12) without loading it."""
import argparse
from collections import Counter
from pathlib import Path
import struct

def audit(snapshot, counter, frame=None, dump=None):
    data=Path(snapshot).read_bytes()
    cursor=0
    while cursor<len(data):
        n=data[cursor]
        block=cursor+1+n
        if block+4>len(data): raise ValueError("Incomplete chunk header")
        name=data[cursor+1:block]
        size,=struct.unpack_from("<I",data,block)
        begin=block+4
        end=begin+size
        if end>len(data): raise ValueError("Incomplete chunk")
        if name==b"CHUNK_GameLogic":break
        cursor=end
    else: raise ValueError("GameLogic chunk missing")
    if end-begin<10: raise ValueError("Short GameLogic chunk")
    version,saved_frame,toc_version,toc_count=struct.unpack_from("<BIBI",data,begin)
    if version!=12 or toc_version!=1 or (frame is not None and saved_frame!=frame):
        raise ValueError("Unexpected private snapshot version or frame")
    pos=begin+10
    toc={}
    for _ in range(toc_count):
        if pos>=end: raise ValueError("Truncated template table")
        n=data[pos]
        if n==0 or pos+1+n+2>end: raise ValueError("Invalid template table entry")
        name=data[pos+1:pos+1+n].decode("ascii")
        pos+=1+n
        key,=struct.unpack_from("<H",data,pos)
        pos+=2
        if key in toc: raise ValueError("Duplicate template identifier")
        toc[key]=name
    if pos+4>end: raise ValueError("Missing object count")
    count,=struct.unpack_from("<I",data,pos);pos+=4
    roster={}
    for _ in range(count):
        if pos+6>end: raise ValueError("Short object header")
        key,size=struct.unpack_from("<HI",data,pos);pos+=6
        if key not in toc or size<5 or pos+size>end: raise ValueError("Invalid object block")
        objversion,objid=struct.unpack_from("<BI",data,pos)
        if not objversion or objid==0 or objid>=counter or objid in roster:
            raise ValueError("Invalid or duplicate object ID: "+str(objid))
        roster[objid]=toc[key]
        pos+=size
    if dump:
        expected={}
        for line in Path(dump).read_text(encoding="utf-8").splitlines():
            parts=line.split()
            if len(parts)>2 and parts[0]=="object":
                objid=int(parts[1])
                if objid in expected: raise ValueError("Duplicate authoritative object ID")
                expected[objid]=parts[2]
        if roster!=expected: raise ValueError("Snapshot roster differs from authoritative dump")
    print(f"CHECKPOINT_ROSTER_PASS frame={saved_frame} objects={count} min={min(roster,default=0)} max={max(roster,default=0)} counter={counter} templates={len(toc)} authoritativeVerified={bool(dump)}")
    return roster

if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("snapshot",type=Path)
    ap.add_argument("--counter",type=int,required=True)
    ap.add_argument("--frame",type=int)
    ap.add_argument("--dump",type=Path)
    args=ap.parse_args()
    if not 0<args.counter<=0xffffffff: ap.error("counter out of range")
    audit(args.snapshot,args.counter,args.frame,args.dump)
