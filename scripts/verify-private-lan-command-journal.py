"""Validate a regression-only command journal from independent LAN peers."""
import argparse
import hashlib
import math
from pathlib import Path
import re
import struct

parser=argparse.ArgumentParser()
parser.add_argument("run",type=Path)
parser.add_argument("--players",type=int,required=True)
parser.add_argument("--start",type=int,required=True)
parser.add_argument("--end",type=int,required=True)
args=parser.parse_args()
assert 2<=args.players<=8 and 20<=args.start<args.end<=100000 and args.end-args.start<=10000
sizes=(1,1,1,1,1,1,3,2,4,1,1)
reference=None
for slot in range(args.players):
    base=args.run/f"slot{slot}"
    data=(base/"private-command-journal.bin").read_bytes()
    assert 16<=len(data)<=4194320 and len(data)%4==0,(slot,len(data))
    words=struct.unpack(f"<{len(data)//4}I",data)
    assert words[:4]==(0x4a524e31,1,args.start,args.end),(slot,words[:4])
    pos=4;commands=[]
    for frame in range(args.start,args.end):
        assert pos+3<=len(words),(slot,frame,"missing frame")
        actual,count,size=words[pos:pos+3];pos+=3
        assert actual==frame and size<=16384 and pos+size<=len(words),(slot,frame,actual,size)
        limit=pos+size
        for _ in range(count):
            assert pos+3<=limit,(slot,frame,"missing command")
            kind,player,argc=words[pos:pos+3];pos+=3
            assert 1000<kind<1999 and argc<=255 and player<32,(slot,frame,kind,player,argc)
            values=[]
            for _ in range(argc):
                assert pos<limit
                typ=words[pos];pos+=1
                assert typ<len(sizes)
                n=sizes[typ]
                assert pos+n<=limit
                values.append((typ,tuple(words[pos:pos+n])))
                pos+=n
            commands.append((frame,kind,player,values))
        assert pos==limit,(slot,frame,"trailing frame data")
    assert pos==len(words),(slot,"trailing journal data")
    stderr=(base/"stderr.txt").read_text(errors="replace")
    assert re.search(rf"PRIVATE_JOURNAL_PASS first={args.start} through={args.end-1} frames={args.end-args.start} commands={len(commands)}\b",stderr),(slot,"missing completion")
    if reference is None:
        reference=data
        ref_commands=commands
    else:
        assert data==reference,(slot,"journal differs from slot 0")
trace=(args.run/"slot1"/"startup-trace.txt").read_text(errors="replace")
m=re.search(r"PRIVATE_JOURNAL_MOVE_SENT frame=(\d+) object=(\d+) player=(\d+) selection_type=(\d+) move_type=(\d+)",trace)
assert m,"test player did not send the move"
sent,obj,player,selection,move=map(int,m.groups())
assert sent==args.start+30
sel=[i for i,c in enumerate(ref_commands) if c[1:3]==(selection,player) and c[3]==[(2,(1,)),(3,(obj,))]]
assert sel,"actual selection command absent"
moves=[i for i,c in enumerate(ref_commands) if c[1:3]==(move,player) and len(c[3])>=1 and c[3][0][0]==6 and i>sel[0]]
assert moves,"actual movement command absent or out of order"
move_frame=ref_commands[moves[0]][0]
assert move_frame>=sent
coords=struct.unpack("<fff",struct.pack("<III",*ref_commands[moves[0]][3][0][1]))
assert all(math.isfinite(v) for v in coords)
print(f"PRIVATE_COMMAND_JOURNAL_PASS players={args.players} first={args.start} through={args.end-1} frames={args.end-args.start} commands={len(ref_commands)} move_frame={move_frame} object={obj} sha256={hashlib.sha256(reference).hexdigest()}")
