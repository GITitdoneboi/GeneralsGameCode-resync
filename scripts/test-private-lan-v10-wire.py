"""Compile actual v10 wire helpers against in-memory transport/auth doubles."""
from pathlib import Path
import subprocess
import tempfile
import os

source = (Path(__file__).resolve().parents[1] / "GeneralsMD/Code/GameEngine/Source/Common/GameEngine.cpp").read_text()
def extract(first, last):
    start = source.index(first)
    return source[start:source.index(last, start)]

program = r'''
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <zlib.h>
using UnsignedInt=uint32_t;
using Int=int;
using DWORD=unsigned;
using SOCKET=int;
constexpr UnsignedInt RECOVERY_MAGIC=0x5253594e, RECOVERY_PROTOCOL=10, RECOVERY_LIMIT=64*1024*1024;
DWORD GetTickCount(){return 0;}
struct CRC {
    unsigned value=0;
    void computeCRC(const void *p,Int n){value=crc32(0,(const Bytef*)p,n);}
    unsigned get(){return value;}
};
std::vector<unsigned> wire;
std::vector<unsigned char> payload;
bool authOK=true;
bool resyncWords(SOCKET,UnsignedInt *w,unsigned n,bool send){
    if(send)wire.assign(w,w+n);
    else {if(wire.size()!=n)return false;memcpy(w,wire.data(),n*sizeof(*w));}
    return true;
}
bool resyncTransfer(SOCKET,void *p,size_t n,bool send,bool){
    if(send)payload.assign((unsigned char*)p,(unsigned char*)p+n);
    else {if(payload.size()!=n)return false;memcpy(p,payload.data(),n);}
    return true;
}
struct ResyncAuth { bool tag(SOCKET,unsigned,UnsignedInt*,unsigned,const void*,size_t,bool){return authOK;} };
''' + extract("static bool privateSnapshotWire(", "static bool privateWriteReceivedSnapshot(") + extract("static bool privateBackupAvailabilityWire(", "static bool privateTestRejectCandidate(") + extract("static bool privateCandidateReportWire(", "static void privateCandidateAnnouncement(") + r'''
int main(){
    ResyncAuth auth;
    bool available=true;
    if(!privateBackupAvailabilityWire(0,auth,42,2,available,true))return 1;
    available=false;
    if(!privateBackupAvailabilityWire(0,auth,42,2,available,false)||!available)return 2;
    wire[3]=3;
    if(privateBackupAvailabilityWire(0,auth,42,2,available,false))return 3;
    unsigned mask=5;
    if(!privateBackupMaskWire(0,auth,42,7,mask,true))return 4;
    wire[4]=8;
    if(privateBackupMaskWire(0,auth,42,7,mask,false))return 5;
    unsigned vote[3]={11,12,13};
    PrivateRestoreState state;state.verdict=PRIVATE_RESTORE_VERIFIED;state.frame=42;state.crc=11;state.rng=12;state.counter=13;
    if(!privateCandidateReportWire(0,auth,42,0,1,2,vote,state,true))return 6;
    wire[8]=99;
    if(privateCandidateReportWire(0,auth,42,0,1,2,vote,state,false))return 7;
    wire[8]=11;wire[6]=3;
    if(privateCandidateReportWire(0,auth,42,0,1,2,vote,state,false))return 8;
    PrivateCandidateDecision decision=PRIVATE_CANDIDATE_COMMIT;
    if(!privateCandidateDecisionWire(0,auth,42,0,1,7,decision,true))return 9;
    wire[6]=3;
    if(privateCandidateDecisionWire(0,auth,42,0,1,7,decision,false))return 10;
    std::vector<unsigned char> data(8192,42),received;
    CRC crc;crc.computeCRC(data.data(),data.size());
    unsigned header[7]={RECOVERY_MAGIC,10,42,11,12,(unsigned)data.size(),crc.get()},out[7]={};
    if(!privateSnapshotWire(stdout,0,auth,32,header,data,42,11,12,true)||wire[7]!=1)return 11;
    if(!privateSnapshotWire(stdout,0,auth,32,out,received,42,11,12,false)||received!=data)return 12;
    wire[6]^=1;
    if(privateSnapshotWire(stdout,0,auth,32,out,received,42,11,12,false))return 13;
    wire[6]^=1;authOK=false;
    if(privateSnapshotWire(stdout,0,auth,32,out,received,42,11,12,false))return 14;
    authOK=true;wire[5]=RECOVERY_LIMIT+1;
    if(privateSnapshotWire(stdout,0,auth,32,out,received,42,11,12,false))return 15;
    puts("PRIVATE_LAN_V10_WIRE_PASS");return 0;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    cpp = Path(tmp)/"wire.cpp"
    exe = Path(tmp)/"wire"
    cpp.write_text(program)
    subprocess.run([os.environ.get("CXX","g++"),"-std=c++17",str(cpp),"-lz","-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
