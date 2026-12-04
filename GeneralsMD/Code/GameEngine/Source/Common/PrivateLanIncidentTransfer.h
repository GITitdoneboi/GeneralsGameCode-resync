#pragma once
// Private LAN incident diagnostics. This worker uses only immutable session
// metadata, bounded game-generated text files, Winsock, and the OS clock.
// It never runs simulation, loads saves, or calls engine/network-pump APIs.
#include <atomic>
#include <thread>
#include <string>
#include <vector>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <map>
#include <sstream>

namespace PrivateIncident {
constexpr unsigned magic=0x494E4344u; // INCD
constexpr unsigned protocol=1;
constexpr unsigned maxFile=4u*1024u*1024u;
constexpr DWORD timeLimit=45000;
constexpr unsigned maxSlots=8;

struct Job {
    unsigned localIP=0, hostIP=0, ips[maxSlots]={}, frame=0, previousFrame=0, slot=0, hostSlot=0, roster=0, outcome=0;
    unsigned short port=0;
    char token[33]={};
    std::string dir, logPath;
    long logOffset=0;
};
struct Socket {
    SOCKET fd=INVALID_SOCKET;
    ~Socket(){if(fd!=INVALID_SOCKET)closesocket(fd);}
    Socket()=default;
    Socket(const Socket&)=delete;
    Socket& operator=(const Socket&)=delete;
    void close(){if(fd!=INVALID_SOCKET)closesocket(fd);fd=INVALID_SOCKET;}
};
struct Winsock {
    bool ready;
    Winsock(){ WSADATA data={};ready=WSAStartup(MAKEWORD(2,2),&data)==0; }
    ~Winsock(){if(ready)WSACleanup();}
};
struct Budget {
    DWORD start=GetTickCount(), limit;
    const std::atomic<bool> &cancel;
    Budget(const std::atomic<bool> &c,DWORD ms=timeLimit):limit(ms),cancel(c){}
    DWORD remaining() const { DWORD n=GetTickCount()-start;return n>=limit?0:limit-n; }
    bool live() const {return !cancel.load()&&remaining()!=0;}
};
static bool nonblock(SOCKET s){u_long on=1;return ioctlsocket(s,FIONBIO,&on)==0;}
static bool ready(SOCKET s,bool write,const Budget &b){
    while(b.live()){
        fd_set f;FD_ZERO(&f);FD_SET(s,&f);
        timeval t={0,50000};
        int n=select(0,write?nullptr:&f,write?&f:nullptr,nullptr,&t);
        if(n>0)return true;if(n<0)return false;
    }
    return false;
}
static bool transfer(SOCKET s,void *data,size_t bytes,bool sendData,const Budget &b){
    char *p=static_cast<char*>(data);
    while(bytes && b.live()){
        if(!ready(s,sendData,b))return false;
        int part=(int)(std::min)(bytes,(size_t)65536);
        int n=sendData?send(s,p,part,0):recv(s,p,part,0);
        if(n==SOCKET_ERROR && WSAGetLastError()==WSAEWOULDBLOCK)continue;
        if(n<=0)return false;
        p+=n;bytes-=n;
    }
    return !bytes;
}
static bool words(SOCKET s,unsigned *w,unsigned n,bool sendData,const Budget &b){
    if(sendData)for(unsigned i=0;i<n;++i)w[i]=htonl(w[i]);
    bool ok=transfer(s,w,n*sizeof(unsigned),sendData,b);
    if(sendData||ok)for(unsigned i=0;i<n;++i)w[i]=ntohl(w[i]);
    return ok;
}
static bool tag(SOCKET s,const Job &j,const unsigned char nonce[32],unsigned domain,
                const unsigned *w,unsigned n,const std::string &a,const std::string &b,
                bool sendData,const Budget &budget){
    BCRYPT_ALG_HANDLE alg=nullptr; BCRYPT_HASH_HANDLE hash=nullptr;
    DWORD bytes=0,returned=0;unsigned char digest[32]={},received[32]={};
    bool ok=BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,BCRYPT_ALG_HANDLE_HMAC_FLAG)==0;
    if(ok)ok=BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,(PUCHAR)&bytes,sizeof(bytes),&returned,0)==0 && bytes>0 && bytes<65536;
    std::vector<unsigned char> object(ok?bytes:0);
    if(ok)ok=BCryptCreateHash(alg,&hash,object.data(),bytes,(PUCHAR)j.token,32,0)==0;
    if(ok)ok=BCryptHashData(hash,(PUCHAR)nonce,32,0)==0 &&
        BCryptHashData(hash,(PUCHAR)&domain,sizeof(domain),0)==0 &&
        BCryptHashData(hash,(PUCHAR)w,n*sizeof(unsigned),0)==0;
    if(ok&&!a.empty())ok=BCryptHashData(hash,(PUCHAR)a.data(),(ULONG)a.size(),0)==0;
    if(ok&&!b.empty())ok=BCryptHashData(hash,(PUCHAR)b.data(),(ULONG)b.size(),0)==0;
    if(ok)ok=BCryptFinishHash(hash,digest,sizeof(digest),0)==0;
    if(hash)BCryptDestroyHash(hash);if(alg)BCryptCloseAlgorithmProvider(alg,0);
    if(!ok)return false;
    if(sendData)return transfer(s,digest,sizeof(digest),true,budget);
    if(!transfer(s,received,sizeof(received),false,budget))return false;
    unsigned char diff=0;for(unsigned i=0;i<sizeof(digest);++i)diff|=digest[i]^received[i];
    return !diff;
}
static sockaddr_in address(unsigned ip,unsigned short port){
    sockaddr_in addr={};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(ip);addr.sin_port=htons(port);return addr;
}
static bool connectPeer(Socket &s,const Job &j,const Budget &outer){
    s.fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    sockaddr_in local=address(j.localIP,0),remote=address(j.hostIP,j.port);
    if(s.fd==INVALID_SOCKET || !nonblock(s.fd) || bind(s.fd,(sockaddr*)&local,sizeof(local)))return false;
    if(connect(s.fd,(sockaddr*)&remote,sizeof(remote))==0)return true;
    int err=WSAGetLastError();
    if(err!=WSAEWOULDBLOCK && err!=WSAEINPROGRESS)return false;
    Budget attempt(outer.cancel,(std::min)(outer.remaining(),(DWORD)500));
    if(!ready(s.fd,true,attempt))return false;
    int size=sizeof(err);
    return getsockopt(s.fd,SOL_SOCKET,SO_ERROR,(char*)&err,&size)==0 && !err;
}
// Read only fixed incident files. The original text log is read from its
// per-incident offset (important for test logs or append-mode logs).
static std::string readText(const std::string &path,long offset){
    if(path.empty()||offset<0)return {};
    FILE *f=fopen(path.c_str(),"rb");
    if(!f)return {};
    std::string out;
    if(!fseek(f,offset,SEEK_SET)){
        char buf[8192];
        while(out.size()<maxFile){
            size_t n=fread(buf,1,(std::min)(sizeof(buf),(size_t)maxFile-out.size()),f);
            if(!n)break;
            out.append(buf,n);
        }
        if(out.size()==maxFile&&fgetc(f)!=EOF){
            const char notice[]="\r\n[diagnostic truncated at 4 MiB]\r\n";
            out.resize(maxFile-(sizeof(notice)-1));out.append(notice);
        }
    }
    fclose(f);return out;
}
static bool writeText(const std::string &path,const std::string &data){
    // Never write using a filename supplied by the peer.
    FILE *f=fopen(path.c_str(),"wb");
    if(!f)return false;
    bool ok=fwrite(data.data(),1,data.size(),f)==data.size();
    if(fclose(f))ok=false;
    if(!ok)DeleteFileA(path.c_str());
    return ok;
}
struct StateIndex {
    std::map<std::string,std::string> fields;
    std::map<unsigned,std::pair<unsigned,std::string>> objects;
    std::map<unsigned,std::string> objectFields;
    unsigned earliest=0;
    explicit StateIndex(const std::string &text){
        std::istringstream in(text);std::string line;
        while(std::getline(in,line)){
            if(!line.empty()&&line.back()=='\r')line.pop_back();
            unsigned id=0,crc=0;
            if(sscanf(line.c_str(),"object_id=%u crc=%x",&id,&crc)==2){
                objects[id]=std::make_pair(crc,line);continue;
            }
            if(sscanf(line.c_str(),"object_fields_id=%u",&id)==1){
                objectFields[id]=line;continue;
            }
            unsigned source=0;
            if(sscanf(line.c_str(),"CRC_SAMPLE source=%u",&source)==1 &&
               line.find(" outcome=different")!=std::string::npos){
                if(!earliest||source<earliest)earliest=source;
            }
            const size_t eq=line.find('=');
            if(eq!=std::string::npos && line.find(' ')==std::string::npos)
                fields[line.substr(0,eq)]=line.substr(eq+1);
        }
    }
    std::string value(const char *name) const {
        auto i=fields.find(name);return i==fields.end()?"unknown":i->second;
    }
};
static void compareState(const Job &j,const std::string &peer,const std::string &base){
    if(peer.empty())return;
    const std::string local=readText(j.dir+"\\state.txt",0);
    if(local.empty())return;
    const StateIndex a(local),b(peer);
    std::ostringstream out;
    out<<"Pre-recovery diagnostic comparison (differences are evidence, not a proven root cause).\n";
    out<<"host_frame="<<a.value("frame")<<" peer_frame="<<b.value("frame")<<"\n";
    out<<"first_recorded_different_crc_sample_host="<<a.earliest
       <<" peer="<<b.earliest<<" (0=not recorded)\n";
    if(a.value("frame")=="unknown"||a.value("frame")!=b.value("frame")){
        out<<"Different or unavailable frames: component and object comparison skipped.\n";
        writeText(base+"-comparison.txt",out.str());return;
    }
    for(const char *field:{"crc","rng","next_object_id","object_crc","player_crc","partition_crc","ai_crc"}){
        const std::string x=a.value(field),y=b.value(field);
        out<<field<<" host="<<x<<" peer="<<y<<" "
           <<(x=="unknown"||y=="unknown"?"unknown":x==y?"match":"DIFFERENT")<<"\n";
    }
    size_t differing=0,onlyHost=0,onlyPeer=0,printed=0;
    for(const auto &entry:a.objects){
        auto other=b.objects.find(entry.first);
        if(other==b.objects.end()){
            ++onlyHost;if(printed++<100)out<<"HOST ONLY: "<<entry.second.second<<"\n";
        }else if(entry.second.first!=other->second.first){
            ++differing;if(printed++<100){
                out<<"DIFFERENT OBJECT: host "<<entry.second.second
                    <<" | peer "<<other->second.second<<"\n";
                const auto af=a.objectFields.find(entry.first),bf=b.objectFields.find(entry.first);
                if(af!=a.objectFields.end() && bf!=b.objectFields.end()){
                    out<<"  host fields: "<<af->second<<"\n  peer fields: "<<bf->second<<"\n";
                    std::istringstream as(af->second),bs(bf->second);
                    std::string x,y;
                    while(as>>x && bs>>y){
                        if(x!=y){
                            out<<"  first differing cumulative field: "<<x<<" | "<<y<<"\n";
                            break;
                        }
                    }
                }
            }
        }
    }
    for(const auto &entry:b.objects)if(a.objects.find(entry.first)==a.objects.end()){
        ++onlyPeer;if(printed++<100)out<<"PEER ONLY: "<<entry.second.second<<"\n";
    }
    out<<"object_crc_differences="<<differing<<" host_only="<<onlyHost<<" peer_only="<<onlyPeer
       <<" (first 100 listed; missing records may be truncated)\n";
    writeText(base+"-comparison.txt",out.str());
}
static bool validJob(const Job &j){
    if(j.slot>=maxSlots||j.hostSlot>=maxSlots||!j.port||strlen(j.token)!=32||
       j.ips[j.slot]!=j.localIP||j.ips[j.hostSlot]!=j.hostIP||!j.localIP||!j.hostIP||
       !(j.roster&(1u<<j.slot))||!(j.roster&(1u<<j.hostSlot)))return false;
    return true;
}
// Host proves knowledge of the match token *before* any diagnostic leaves
// a client. Both fresh nonces bind each transfer to this TCP connection.
// Guest's response includes its own observed mismatch frame (which may be
// different from the host's) and actual recovery outcome.
static bool guestExchange(SOCKET s,const Job &j,const std::string &state,const std::string &log,const Budget &b){
    unsigned char nonce[32]={};
    if(BCryptGenRandom(nullptr,nonce,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0||
       !transfer(s,nonce,16,true,b)||!transfer(s,nonce+16,16,false,b))return false;
    unsigned req[7]={};
    const std::string empty;
    if(!words(s,req,7,false,b)||!tag(s,j,nonce,1,req,7,empty,empty,false,b)||
       req[0]!=magic||req[1]!=protocol||req[3]!=j.roster||req[4]!=j.hostSlot||req[5]!=j.slot||req[6]!=j.previousFrame)return false;
    unsigned response[9]={magic,protocol,req[2],j.frame,j.roster,j.slot,j.outcome,(unsigned)state.size(),(unsigned)log.size()};
    if(!words(s,response,9,true,b)||!tag(s,j,nonce,2,response,9,empty,empty,true,b)||
       !transfer(s,(void*)state.data(),state.size(),true,b)||!transfer(s,(void*)log.data(),log.size(),true,b)||
       !tag(s,j,nonce,3,response,9,state,log,true,b))return false;
    unsigned ack[5]={};
    return words(s,ack,5,false,b)&&tag(s,j,nonce,4,ack,5,empty,empty,false,b)&&
        ack[0]==magic&&ack[1]==protocol&&ack[2]==req[2]&&ack[3]==j.slot&&ack[4]==1;
}
static bool hostExchange(SOCKET s,const Job &j,unsigned slot,FILE *summary,const Budget &b){
    unsigned char nonce[32]={};const std::string empty;
    if(!transfer(s,nonce,16,false,b)||BCryptGenRandom(nullptr,nonce+16,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0||
       !transfer(s,nonce+16,16,true,b))return false;
    unsigned req[7]={magic,protocol,j.frame,j.roster,j.hostSlot,slot,j.previousFrame};
    if(!words(s,req,7,true,b)||!tag(s,j,nonce,1,req,7,empty,empty,true,b))return false;
    unsigned reply[9]={};
    if(!words(s,reply,9,false,b)||!tag(s,j,nonce,2,reply,9,empty,empty,false,b)||
       reply[0]!=magic||reply[1]!=protocol||reply[2]!=j.frame||reply[4]!=j.roster||reply[5]!=slot||
       reply[6]>2||reply[7]>maxFile||reply[8]>maxFile||(!reply[7]&&!reply[8]))return false;
    // A mismatching frame can itself explain failure; keep it rather than
    // rejecting a valid current-session report.
    std::string state(reply[7],'\0'),log(reply[8],'\0');
    if(!transfer(s,state.data(),state.size(),false,b)||!transfer(s,log.data(),log.size(),false,b)||
       !tag(s,j,nonce,3,reply,9,state,log,false,b))return false;
    std::string base=j.dir+"\\peer-slot"+std::to_string(slot+1);
    const bool stateOK=state.empty()||writeText(base+"-state.txt",state);
    const bool logOK=log.empty()||writeText(base+"-resync.txt",log);
    fprintf(summary,"slot=%u frame=%u result=%s state_bytes=%u resync_bytes=%u saved=%d\n",
        slot+1,reply[3],reply[6]==0?"failed":reply[6]==1?"success":"removed",
        reply[7],reply[8],stateOK&&logOK);fflush(summary);
    if(!stateOK||!logOK)return false;
    try{compareState(j,state,base);}catch(...){}
    unsigned ack[5]={magic,protocol,j.frame,slot,1};
    // The report is saved even if the final acknowledgement is lost.
    words(s,ack,5,true,b);tag(s,j,nonce,4,ack,5,empty,empty,true,b);
    return true;
}
static void runHost(const Job &j,const std::atomic<bool> &cancel){
    if(j.dir.empty())return;
    FILE *summary=fopen((j.dir+"\\peer-log-collection.txt").c_str(),"wb");
    if(!summary)return;
    fprintf(summary,"host_frame=%u host_slot=%u result=%s\n",j.frame,j.slot+1,j.outcome==1?"success":"failed");fflush(summary);
    Budget outer(cancel);Socket listener;
    unsigned received=1u<<j.slot;
    while(outer.live()){
        listener.fd=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        sockaddr_in addr=address(j.localIP,j.port);
        if(listener.fd!=INVALID_SOCKET && nonblock(listener.fd)&&bind(listener.fd,(sockaddr*)&addr,sizeof(addr))==0&&listen(listener.fd,maxSlots)==0)break;
        listener.close();Sleep(50);
    }
    if(listener.fd==INVALID_SOCKET)fprintf(summary,"listener_unavailable=1\n");
    while(listener.fd!=INVALID_SOCKET && outer.live() && (received&j.roster)!=j.roster){
        if(!ready(listener.fd,false,outer))break;
        sockaddr_in from={};int len=sizeof(from);Socket peer;
        peer.fd=accept(listener.fd,(sockaddr*)&from,&len);
        if(peer.fd==INVALID_SOCKET || !nonblock(peer.fd))continue;
        unsigned slot=maxSlots;
        for(unsigned i=0;i<maxSlots;++i)if(j.ips[i]&&j.ips[i]==ntohl(from.sin_addr.s_addr)){slot=i;break;}
        if(slot==maxSlots||!(j.roster&(1u<<slot))||(received&(1u<<slot)))continue;
        Budget attempt(cancel,(std::min)(outer.remaining(),(DWORD)12000));
        if(hostExchange(peer.fd,j,slot,summary,attempt))received|=1u<<slot;
        else {fprintf(summary,"slot=%u transfer_rejected_or_incomplete\n",slot+1);fflush(summary);}
    }
    for(unsigned i=0;i<maxSlots;++i)if((j.roster&(1u<<i))&&!(received&(1u<<i)))fprintf(summary,"slot=%u missing=1\n",i+1);
    fprintf(summary,"complete=%d cancelled=%d\n",(received&j.roster)==j.roster,cancel.load());fclose(summary);
}
static void runGuest(const Job &j,const std::atomic<bool> &cancel){
    const std::string state=j.dir.empty()?std::string():readText(j.dir+"\\state.txt",0);
    const std::string log=readText(j.logPath,j.logOffset);
    Budget outer(cancel);bool done=false;
    if(!state.empty()||!log.empty())while(outer.live()){
        Socket peer;
        if(connectPeer(peer,j,outer)){
            Budget attempt(cancel,(std::min)(outer.remaining(),(DWORD)12000));
            if(guestExchange(peer.fd,j,state,log,attempt)){done=true;break;}
        }
        if(outer.live())Sleep(100);
    }
    if(!j.dir.empty())writeText(j.dir+"\\peer-log-upload.txt",done?"acknowledged=1\n":"acknowledged=0\n");
}
static void run(Job j,const std::atomic<bool> &cancel){
    try{Winsock winsock;if(winsock.ready&&validJob(j)){
        if(j.slot==j.hostSlot)runHost(j,cancel);else runGuest(j,cancel);
    }}catch(...){} // Diagnostic collection is best-effort, never a gameplay failure.
}
class Worker {
    std::atomic<bool> cancel{false};
    std::thread thread;
public:
    ~Worker(){stop();}
    void stop(){cancel.store(true);if(thread.joinable())thread.join();}
    void start(Job job,bool wait){
        stop();cancel.store(false);
        try{
            if(wait)run(job,cancel);
            else thread=std::thread([this,job](){run(job,cancel);});
        }catch(...){}
    }
};
}