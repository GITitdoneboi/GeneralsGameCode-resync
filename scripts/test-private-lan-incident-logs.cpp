#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winsock2.h>
#include <bcrypt.h>
#include <cassert>
#include "../GeneralsMD/Code/GameEngine/Source/Common/PrivateLanIncidentTransfer.h"

using namespace PrivateIncident;
static unsigned short freePort(){
    Winsock w;Socket s;s.fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    sockaddr_in a=address(0x7f000001u,0);int len=sizeof(a);
    assert(w.ready&&s.fd!=INVALID_SOCKET&&!bind(s.fd,(sockaddr*)&a,sizeof(a)));
    assert(!getsockname(s.fd,(sockaddr*)&a,&len));return ntohs(a.sin_port);
}
static Job makeJob(const std::string &root,unsigned slot,unsigned short port,unsigned result){
    Job j;j.port=port;j.slot=slot;j.hostSlot=0;j.hostIP=0x7f000001u;
    for(unsigned i=0;i<3;++i)j.ips[i]=0x7f000001u+i;
    j.localIP=j.ips[slot];j.roster=7;j.frame=501+slot;j.previousFrame=42;j.outcome=result;
    strcpy_s(j.token,"0123456789abcdef0123456789abcdef");
    j.dir=root+"\\slot"+std::to_string(slot+1);assert(CreateDirectoryA(j.dir.c_str(),nullptr));
    j.logPath=j.dir+"\\raw.txt";j.logOffset=6;
    assert(writeText(j.dir+"\\state.txt","state "+std::to_string(slot+1)));
    assert(writeText(j.logPath,"prior\nrecovery "+std::to_string(slot+1)));
    return j;
}
int main(int argc,char **argv){
    assert(argc==2);
    std::string base=argv[1];assert(CreateDirectoryA(base.c_str(),nullptr));
    for(unsigned outcome=0;outcome<=1;++outcome){
        const std::string root=base+"\\result"+std::to_string(outcome);
        assert(CreateDirectoryA(root.c_str(),nullptr));
        unsigned short port=freePort();
        Job h=makeJob(root,0,port,outcome),a=makeJob(root,1,port,outcome),b=makeJob(root,2,port,outcome);
        std::atomic<bool> cancel{false},badCancel{false};
        std::thread host([&](){run(h,cancel);});
        Job bad=a;strcpy_s(bad.token,"ffffffffffffffffffffffffffffffff");
        // Invalid credentials cannot result in any file at the coordinator.
        std::thread impostor([&](){run(bad,badCancel);});
        Sleep(900);badCancel.store(true);impostor.join();
        assert(GetFileAttributesA((h.dir+"\\peer-slot2-state.txt").c_str())==INVALID_FILE_ATTRIBUTES);
        std::thread guestA([&](){run(a,cancel);});
        std::thread guestB([&](){run(b,cancel);});
        guestA.join();guestB.join();host.join();
        assert(readText(h.dir+"\\peer-slot2-state.txt",0)=="state 2");
        assert(readText(h.dir+"\\peer-slot3-resync.txt",0)=="recovery 3");
        std::string report=readText(h.dir+"\\peer-log-collection.txt",0);
        assert(report.find("complete=1")!=std::string::npos);
        assert(report.find("slot=2 frame=502")!=std::string::npos);
        assert(report.find(outcome?"result=success":"result=failed")!=std::string::npos);
        assert(readText(a.dir+"\\peer-log-upload.txt",0)=="acknowledged=1\n");
        printf("INCIDENT_LOGS_%s_PASS\n",outcome?"SUCCESS":"FAILURE");
    }
    // The real diagnostic format identifies same-frame component/object
    // differences and avoids false comparisons across different frames.
    {
        Job j;j.dir=base;
        assert(writeText(base+"\\state.txt","frame=500\nobject_crc=1\nai_crc=2\nCRC_SAMPLE source=490 outcome=different\nobject_id=7 crc=111 template=Vehicle\n"));
        compareState(j,"frame=500\nobject_crc=1\nai_crc=3\nCRC_SAMPLE source=490 outcome=different\nobject_id=7 crc=222 template=Vehicle\n",base+"\\diff");
        std::string diff=readText(base+"\\diff-comparison.txt",0);
        assert(diff.find("ai_crc host=2 peer=3 DIFFERENT")!=std::string::npos);
        assert(diff.find("DIFFERENT OBJECT: host object_id=7")!=std::string::npos);
        assert(diff.find("first_recorded_different_crc_sample_host=490 peer=490")!=std::string::npos);
        compareState(j,"frame=501\n",base+"\\different-frame");
        assert(readText(base+"\\different-frame-comparison.txt",0).find("comparison skipped")!=std::string::npos);
        puts("INCIDENT_LOGS_COMPARISON_PASS");
    }
    // Simulate a disconnected peer: cancellation leaves the host's incident
    // intact, and lists the missing slot rather than claiming completeness.
    const std::string root=base+"\\missing";assert(CreateDirectoryA(root.c_str(),nullptr));
    Job h=makeJob(root,0,freePort(),0);
    std::atomic<bool> cancel{false};
    std::thread host([&](){run(h,cancel);});Sleep(300);cancel.store(true);host.join();
    std::string report=readText(h.dir+"\\peer-log-collection.txt",0);
    assert(report.find("slot=2 missing=1")!=std::string::npos&&report.find("complete=0")!=std::string::npos);
    puts("INCIDENT_LOGS_MISSING_PEER_PASS");
}