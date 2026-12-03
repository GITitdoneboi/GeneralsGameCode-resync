import struct,sys
from pathlib import Path

def imports(data):
    def u16(off): return struct.unpack_from("<H",data,off)[0]
    def u32(off): return struct.unpack_from("<I",data,off)[0]
    if data[:2]!=b"MZ": raise ValueError("not a PE image")
    pe=u32(0x3c)
    if data[pe:pe+4]!=b"PE\0\0" or u16(pe+4) not in (0x14c,0x8664): raise ValueError("not x86/x64 PE")
    count=u16(pe+6); opt=pe+24; optsize=u16(pe+20)
    is64=u16(pe+4)==0x8664
    if u16(opt)!=(0x20b if is64 else 0x10b):raise ValueError("PE header architecture mismatch")
    imagebase=struct.unpack_from("<Q",data,opt+24)[0] if is64 else u32(opt+28)
    hdrsize=u32(opt+60); dd=112 if is64 else 96; directories=u32(opt+dd-4)
    sections=[]
    for s in range(opt+optsize,opt+optsize+count*40,40):
        sections.append((u32(s+12),u32(s+16),u32(s+20)))
    def offset(rva):
        if 0<=rva<hdrsize and rva<len(data):return rva
        for va,size,raw in sections:
            if va<=rva<va+size and raw+rva-va<len(data):return raw+rva-va
        raise ValueError(f"invalid RVA {rva:x}")
    def string(rva):
        start=offset(rva); end=data.index(b"\0",start,min(len(data),start+1024))
        return data[start:end].decode("ascii").lower()
    ret=set()
    for i,stride,nameoffset in [(1,20,12),(13,32,4)]:
        if i>=directories or opt+dd+8*(i+1)>opt+optsize:continue
        rva,size=struct.unpack_from("<II",data,opt+dd+8*i)
        if not rva:continue
        if not size or size>1<<20:raise ValueError("invalid import directory size")
        for j in range(size//stride):
            off=offset(rva+j*stride)
            row=data[off:off+stride]
            if len(row)!=stride:raise ValueError("truncated descriptor")
            if not any(row):break
            name=u32(off+nameoffset)
            if i==13 and not u32(off)&1:name-=imagebase
            ret.add(string(name))
        else:raise ValueError("unterminated import directory")
    if not ret:raise ValueError("empty import table")
    return ret

if __name__=="__main__":
    files=imports(Path(sys.argv[1]).read_bytes())
    print(*sorted(files),sep="\n")
    if "--sdk-free" in sys.argv[2:]:
        forbidden=files&{"d3dx8.dll","d3dx8d.dll","libwinpthread-1.dll"}
        if forbidden: raise SystemExit("Legacy dependency present: "+", ".join(sorted(forbidden)))
