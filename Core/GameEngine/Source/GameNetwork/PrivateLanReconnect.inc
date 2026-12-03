// First-stage crash-rejoin credentials and authenticated proof.
// Snapshot staging is QA-only; no UDP session key or gameplay admission is granted.
static constexpr unsigned REJOIN_MAX_GENERATIONS=32;
struct RejoinTicket {
    unsigned version=2,localIP=0,hostIP=0,port=0,optionsBytes=0,generation=0;
    int seed=0;
    IdentityReceipt receipt={};
    CompatDigest executable={};
    char options[4096]={};
};
static std::string rejoinPath(const IdentityMatch &match) {
    return identityDirectory()+"\\rejoin-"+identityHex(match.data(),16)+".dpapi";
}
static bool rejoinValidTicket(const RejoinTicket &t,const IdentityMatch &match) {
    IdentityReceipt receipt;IdentityKey key;CompatDigest exe;
    return t.version==2 && t.generation<=REJOIN_MAX_GENERATIONS && t.receipt.match==match && t.receipt.slot<MAX_SLOTS &&
        (t.receipt.mask&(1u<<t.receipt.slot)) && (t.receipt.mask&1u) &&
        compatEndpoint(t.localIP) && compatEndpoint(t.hostIP) && t.port>=1025+4*t.generation && t.port<=65533 &&
        t.optionsBytes>0 && t.optionsBytes<sizeof(t.options) && t.options[t.optionsBytes]==0 &&
        strlen(t.options)==t.optionsBytes &&
        identityReadReceipt(match,receipt) && !memcmp(&receipt,&t.receipt,sizeof(receipt)) &&
        key.open() && key.digest==receipt.members[receipt.slot] &&
        compatDiskExe(exe) && exe==t.executable;
}
static bool rejoinReadTicket(const IdentityMatch &match,RejoinTicket &t) {
    FILE *f=fopen(rejoinPath(match).c_str(),"rb");if(!f)return false;
    unsigned char blob[8192];const size_t n=fread(blob,1,sizeof(blob),f);
    const bool readable=n>0 && n<sizeof(blob) && feof(f) && !ferror(f);fclose(f);
    if(!readable)return false;
    DATA_BLOB input={(DWORD)n,blob},output={};
    if(!CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output))return false;
    const bool sizeOK=output.cbData==sizeof(t);
    if(sizeOK)memcpy(&t,output.pbData,sizeof(t));
    SecureZeroMemory(output.pbData,output.cbData);LocalFree(output.pbData);
    return sizeOK && rejoinValidTicket(t,match);
}
static bool rejoinCheckSetupAndRules(const RejoinTicket &t){
    // Reconstruct detached original lobby data without creating a LAN socket
    // or emitting gameplay traffic. Verify the current effective map/rules.
    LANGameInfo game(t.localIP);game.enterGame();
    if(!ParseAsciiStringToGameInfo(&game,AsciiString(t.options)) || game.getSeed()!=t.seed ||
        game.getConstLANSlot(t.receipt.slot)->getIP()!=t.localIP || game.getConstLANSlot(0)->getIP()!=t.hostIP)return false;
    CompatDigest setup={},rules={};unsigned roster=0;CompatManifest manifest;CompatSources sources;
    return compatSetupDigest(&game,setup,roster) && setup==t.receipt.setup && roster==t.receipt.mask &&
        compatBuildRulesManifest(game.getMap(),manifest,sources,rules) && rules==t.receipt.rules;
}
static bool rejoinWriteTicket(const RejoinTicket &t) {
    DATA_BLOB input={sizeof(t),(BYTE*)&t},output={};
    if(!CryptProtectData(&input,L"Private LAN reconnect ticket",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output))return false;
    const std::string path=rejoinPath(t.receipt.match),temp=path+".pending-"+std::to_string(GetCurrentProcessId());
    bool ok=output.cbData<8192 && identityWriteNew(temp,output.pbData,output.cbData);
    LocalFree(output.pbData);
    if(ok){ok=MoveFileExA(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;if(!ok)DeleteFileA(temp.c_str());}
    return ok;
}
static bool rejoinStoreTicket(const CompatMatchBinding &binding,LANGameInfo *game,RejoinTicket &t) {
    if(!binding.valid || !binding.identityBound || !game)return false;
    const int slot=game->getLocalSlotNum();
    if(slot<0 || slot>=MAX_SLOTS || slot!=(int)binding.identity.slot)return false;
    t.receipt=binding.identity;t.seed=binding.seed;
    t.localIP=game->getConstLANSlot(slot)->getIP();t.hostIP=game->getConstLANSlot(0)->getIP();
    unsigned base=38088;char portText[16]={};DWORD len=GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_PORT",portText,sizeof(portText));
    if(len){if(len>=sizeof(portText))return false;char *end=nullptr;base=strtoul(portText,&end,10);if(*end)return false;}
    if(base<1024 || base>65532)return false;t.port=base+1;
    AsciiString opts=GameInfoToAsciiString(game);
    if(opts.isEmpty() || opts.getLength()>=sizeof(t.options))return false;
    t.optionsBytes=opts.getLength();memcpy(t.options,opts.str(),t.optionsBytes);
    return compatDiskExe(t.executable) && rejoinValidTicket(t,t.receipt.match) && rejoinWriteTicket(t);
}
#pragma pack(push,1)
struct RejoinHello {
    unsigned magic=0x524a4f49u,version=1,slot=0;
    IdentityMatch match={};CompatDigest rules={},setup={},roster={},executable={};
    unsigned char guestNonce[16]={};
};
struct RejoinProof {
    unsigned char hostNonce[16]={};
    IdentityPublic pub={};IdentitySignature signature={};
};
struct RejoinSnapshot {
    unsigned version=1,frame=0,crc=0,rng=0,counter=0,bytes=0;
    CompatDigest sha={};
};
#pragma pack(pop)
static bool rejoinProofHash(unsigned domain,const RejoinHello &hello,const unsigned char hostNonce[16],CompatDigest &hash){
    CompatHash h;return h.add(&domain,sizeof(domain)) && h.add(&hello,sizeof(hello)) && h.add(hostNonce,16) && h.finish(hash);
}
static bool rejoinSnapshotHash(const RejoinHello &hello,const unsigned char hostNonce[16],const RejoinSnapshot &snap,CompatDigest &hash){
    const unsigned domain=0x524a534eu;CompatHash h;
    return h.add(&domain,sizeof(domain)) && h.add(&hello,sizeof(hello)) && h.add(hostNonce,16) &&
        h.add(&snap,sizeof(snap)) && h.finish(hash);
}
static bool rejoinHelloMatches(const RejoinHello &hello,const RejoinTicket &ticket) {
    return hello.magic==0x524a4f49u && hello.version==1 && hello.slot>0 && hello.slot<MAX_SLOTS &&
        (ticket.receipt.mask&(1u<<hello.slot)) && hello.match==ticket.receipt.match &&
        hello.rules==ticket.receipt.rules && hello.setup==ticket.receipt.setup &&
        hello.roster==ticket.receipt.roster && hello.executable==ticket.executable;
}
static void rejoinLog(const std::string &path,const char *event,unsigned slot){
    if(FILE *f=fopen(path.c_str(),"a")){fprintf(f,"%s slot=%u\n",event,slot);fclose(f);}
}
struct RejoinHostProbe {
    RejoinTicket ticket;
    unsigned ips[MAX_SLOTS]={};
    std::string log;
    std::shared_ptr<IdentityKey> key;
    std::atomic<bool> cancelled{false};
    std::atomic<unsigned> snapshotRequest{0};
    std::atomic<int> snapshotState{0};
    RejoinSnapshot snapshot;
    std::vector<unsigned char> payload;
    CheckpointSocket listener;
    void run(){
        const DWORD start=GetTickCount();
        while(!cancelled.load() && GetTickCount()-start<180000u){
            fd_set ready;FD_ZERO(&ready);FD_SET(listener.value,&ready);timeval wait={0,100000};
            int n=select(0,&ready,nullptr,nullptr,&wait);if(n<0)break;if(!n)continue;
            sockaddr_in from={};int len=sizeof(from);CheckpointSocket peer;
            peer.value=accept(listener.value,(sockaddr*)&from,&len);
            if(peer.value==INVALID_SOCKET || !checkpointSocketTimeout(peer.value))continue;
            RejoinHello hello;RejoinProof hostProof,guestProof;CompatDigest hash={},fingerprint={};
            if(!checkpointTransferBytes(peer.value,&hello,sizeof(hello),false,cancelled) || !rejoinHelloMatches(hello,ticket) ||
                ips[hello.slot]!=ntohl(from.sin_addr.s_addr)){
                rejoinLog(log,"REJOIN_HELLO_REJECTED",hello.slot);continue;
            }
            hostProof.pub=key->pub;
            if(BCryptGenRandom(nullptr,hostProof.hostNonce,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0 ||
                !rejoinProofHash(0x524a484fu,hello,hostProof.hostNonce,hash) || !key->sign(hash,hostProof.signature) ||
                !checkpointTransferBytes(peer.value,&hostProof,sizeof(hostProof),true,cancelled) ||
                !checkpointTransferBytes(peer.value,&guestProof,sizeof(guestProof),false,cancelled) ||
                memcmp(hostProof.hostNonce,guestProof.hostNonce,16) ||
                !rejoinProofHash(0x524a4755u,hello,hostProof.hostNonce,hash) || !identityVerify(guestProof.pub,hash,guestProof.signature,fingerprint) ||
                fingerprint!=ticket.receipt.members[hello.slot]){
                rejoinLog(log,"REJOIN_IDENTITY_REJECTED",hello.slot);continue;
            }
            // Signed acknowledgement proves the live original host verified the
            // original guest. This is not a grant of a network player slot.
            IdentitySignature ack;
            if(!rejoinProofHash(0x524a4143u,hello,hostProof.hostNonce,hash) || !key->sign(hash,ack) ||
                !checkpointTransferBytes(peer.value,ack.data(),(unsigned)ack.size(),true,cancelled))continue;
            rejoinLog(log,"REJOIN_AUTHENTICATED_NOT_JOINED",hello.slot);
            // Only the game thread may serialize game objects. A single
            // request is staged; this prototype grants no simulation access.
            snapshotRequest=hello.slot;
            const DWORD requested=GetTickCount();
            while(!cancelled.load() && snapshotState.load()==0 && GetTickCount()-requested<30000u)Sleep(10);
            if(!cancelled.load() && snapshotState.load()==1 && payload.size()==snapshot.bytes &&
                compatDigest(payload.data(),snapshot.bytes,snapshot.sha) &&
                rejoinSnapshotHash(hello,hostProof.hostNonce,snapshot,hash) && key->sign(hash,ack) &&
                checkpointTransferBytes(peer.value,&snapshot,sizeof(snapshot),true,cancelled) &&
                checkpointTransferBytes(peer.value,ack.data(),(unsigned)ack.size(),true,cancelled) &&
                checkpointTransferBytes(peer.value,payload.data(),snapshot.bytes,true,cancelled)){
                if(FILE *f=fopen(log.c_str(),"a")){
                    fprintf(f,"REJOIN_SNAPSHOT_SENT slot=%u frame=%u crc=%08X rng=%08X counter=%u bytes=%u sha256=%s\n",
                        hello.slot,snapshot.frame,snapshot.crc,snapshot.rng,snapshot.counter,snapshot.bytes,
                        identityHex(snapshot.sha.data(),32).c_str());fclose(f);
                }
            }else rejoinLog(log,"REJOIN_SNAPSHOT_FAILED",hello.slot);
            // One snapshot per probe; no post-timeout publication race.
            break;
        }
    }
};
static bool autoRejoinEnabled();
static void autoRejoinCancel();
static void autoRejoinStart(const RejoinTicket &,LANGameInfo *,const std::string &);
static std::shared_ptr<RejoinHostProbe> rejoinHostProbe;
static void rejoinCancelProbe(){autoRejoinCancel();if(rejoinHostProbe)rejoinHostProbe->cancelled=true;rejoinHostProbe.reset();}
static void rejoinRecordStart(const CompatMatchBinding &binding,LANGameInfo *game){
    RejoinTicket ticket;
    const std::string log=std::string(TheGlobalData->getPath_UserData().str())+"private-rejoin.txt";
    if(!rejoinStoreTicket(binding,game,ticket)){rejoinLog(log,"REJOIN_TICKET_FAILED",binding.identity.slot);return;}
    rejoinLog(log,"REJOIN_TICKET_SAVED",ticket.receipt.slot);
    if(autoRejoinEnabled()){autoRejoinStart(ticket,game,log);return;}
    // Prototype listener only in isolated test profiles. No listener or
    // reconnect behavior is enabled in production until live rebase exists.
    if(ticket.receipt.slot || !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
        !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_HOST",nullptr,0))return;
    rejoinCancelProbe();auto job=std::make_shared<RejoinHostProbe>();job->ticket=ticket;job->log=log;
    job->key=std::make_shared<IdentityKey>();
    if(!job->key->open() || job->key->digest!=ticket.receipt.host)return;
    for(int i=0;i<MAX_SLOTS;++i)if(ticket.receipt.mask&(1u<<i))job->ips[i]=game->getConstLANSlot(i)->getIP();
    job->listener.value=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(job->listener.value==INVALID_SOCKET)return;
    sockaddr_in address={};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(ticket.hostIP);address.sin_port=htons((unsigned short)ticket.port);
    if(bind(job->listener.value,(sockaddr*)&address,sizeof(address)) || listen(job->listener.value,MAX_SLOTS))return;
    try{std::thread([job](){try{job->run();}catch(...){job->cancelled=true;}}).detach();}catch(...){return;}
    rejoinHostProbe=job;rejoinLog(log,"REJOIN_PROBE_LISTENING",0);
}
static bool rejoinGuestProbe(const RejoinTicket &t,bool wrongProof,std::string &receivedPath,RejoinSnapshot &receivedSnapshot){
    if(!t.receipt.slot)return false;
    // A restarted process may not yet have initialized the LAN socket layer.
    WSADATA winsock={};if(WSAStartup(MAKEWORD(2,2),&winsock))return false;
    struct SocketScope{~SocketScope(){WSACleanup();}} socketScope;
    IdentityKey key;if(!key.open())return false;
    CheckpointSocket peer;peer.value=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(peer.value==INVALID_SOCKET || !checkpointSocketTimeout(peer.value))return false;
    sockaddr_in source={},target={};source.sin_family=target.sin_family=AF_INET;
    source.sin_addr.s_addr=htonl(t.localIP);target.sin_addr.s_addr=htonl(t.hostIP);target.sin_port=htons((unsigned short)t.port);
    u_long one=1,zero=0;
    if(bind(peer.value,(sockaddr*)&source,sizeof(source)) || ioctlsocket(peer.value,FIONBIO,&one))return false;
    int result=connect(peer.value,(sockaddr*)&target,sizeof(target));
    if(result && WSAGetLastError()!=WSAEWOULDBLOCK)return false;
    if(result){fd_set write,err;FD_ZERO(&write);FD_ZERO(&err);FD_SET(peer.value,&write);FD_SET(peer.value,&err);timeval wait={10,0};
        int error=0,len=sizeof(error);if(select(0,nullptr,&write,&err,&wait)<=0 || FD_ISSET(peer.value,&err) ||
            getsockopt(peer.value,SOL_SOCKET,SO_ERROR,(char*)&error,&len) || error)return false;}
    if(ioctlsocket(peer.value,FIONBIO,&zero))return false;
    std::atomic<bool> cancelled{false};RejoinHello hello;RejoinProof host,guest;CompatDigest hash={},fingerprint={};
    hello.slot=t.receipt.slot;hello.match=t.receipt.match;hello.rules=t.receipt.rules;hello.setup=t.receipt.setup;
    hello.roster=t.receipt.roster;hello.executable=t.executable;
    if(BCryptGenRandom(nullptr,hello.guestNonce,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0 ||
        !checkpointTransferBytes(peer.value,&hello,sizeof(hello),true,cancelled) ||
        !checkpointTransferBytes(peer.value,&host,sizeof(host),false,cancelled) ||
        !rejoinProofHash(0x524a484fu,hello,host.hostNonce,hash) || !identityVerify(host.pub,hash,host.signature,fingerprint) ||
        fingerprint!=t.receipt.host)return false;
    memcpy(guest.hostNonce,host.hostNonce,16);guest.pub=key.pub;
    if(!rejoinProofHash(0x524a4755u,hello,host.hostNonce,hash) || !key.sign(hash,guest.signature))return false;
    if(wrongProof)guest.signature[0]^=1;
    IdentitySignature ack;
    if(!checkpointTransferBytes(peer.value,&guest,sizeof(guest),true,cancelled) ||
        !checkpointTransferBytes(peer.value,ack.data(),(unsigned)ack.size(),false,cancelled) ||
        !rejoinProofHash(0x524a4143u,hello,host.hostNonce,hash) || !identityVerify(host.pub,hash,ack,fingerprint) ||
        fingerprint!=t.receipt.host)return false;
    RejoinSnapshot snap;
    if(!checkpointTransferBytes(peer.value,&snap,sizeof(snap),false,cancelled) ||
        !checkpointTransferBytes(peer.value,ack.data(),(unsigned)ack.size(),false,cancelled) ||
        snap.version!=1 || !snap.frame || snap.bytes<16 || snap.bytes>CHECKPOINT_TRANSFER_LIMIT ||
        !rejoinSnapshotHash(hello,host.hostNonce,snap,hash) || !identityVerify(host.pub,hash,ack,fingerprint) ||
        fingerprint!=t.receipt.host)return false;
    std::vector<unsigned char> bytes(snap.bytes);CompatDigest actual;
    if(!checkpointTransferBytes(peer.value,bytes.data(),snap.bytes,false,cancelled) ||
        !compatDigest(bytes.data(),snap.bytes,actual) || actual!=snap.sha)return false;
    const std::string path=identityDirectory()+"\\rejoin-live-"+identityHex(t.receipt.match.data(),16)+"-"+identityHex(host.hostNonce,16)+".sav";
    if(!identityWriteNew(path,bytes.data(),snap.bytes))return false;
    char meta[1024]={};int count=snprintf(meta,sizeof(meta),
        "type=REJOIN_PROBE_ONLY\nframe=%u\ncrc=%08X\nrng=%08X\nobject_counter=%u\nbytes=%u\nsha256=%s\n",
        snap.frame,snap.crc,snap.rng,snap.counter,snap.bytes,identityHex(snap.sha.data(),32).c_str());
    if(count<=0 || (unsigned)count>=sizeof(meta) || !identityWriteNew(path+".txt",meta,count)){
        DeleteFileA(path.c_str());return false;
    }
    receivedPath=path;receivedSnapshot=snap;return true;
}
#include "PrivateLanReconnectAutomatic.inc"
