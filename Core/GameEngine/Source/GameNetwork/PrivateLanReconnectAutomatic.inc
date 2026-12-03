// Experimental autonomous rejoin control plane. No filesystem rendezvous or
// pre-shared replacement key: every connection proves its original identity,
// and establishes an ephemeral ECDH secret for the encrypted new epoch key.
// All engine access is on the main thread; workers operate on immutable tickets,
// sockets and atomically published snapshot/plan data.
#pragma pack(push,1)
struct AutoRejoinHello {
    RejoinHello base;
    unsigned mode=0,generation=0; // 1 watcher, 2 restarted guest
    IdentityPublic identity={},exchange={};
};
struct AutoRejoinProof {
    unsigned char nonce[16]={};
    IdentityPublic identity={},exchange={};
    IdentitySignature signature={};
};
struct AutoRejoinEpoch {
    unsigned version=2,missing=0,mask=0,port=0,generation=0;
    IdentityMatch match={},nonce={};
    RejoinSnapshot snapshot;
};
struct AutoRejoinGrant {
    AutoRejoinEpoch epoch;
    unsigned char encryptedKey[32]={};
    IdentitySignature signature={};
};
#pragma pack(pop)
struct AutoRejoinPlan {
    unsigned state[6]={},digest[8]={},epochDigest[8]={};
    char key[33]={};
    unsigned missing=0,generation=0;
};
struct AutoRejoinECDH {
    BCRYPT_ALG_HANDLE alg=nullptr;
    BCRYPT_KEY_HANDLE key=nullptr;
    IdentityPublic pub={};
    ~AutoRejoinECDH(){if(key)BCryptDestroyKey(key);if(alg)BCryptCloseAlgorithmProvider(alg,0);}
    bool open(){
        ULONG bytes=0;
        return BCryptOpenAlgorithmProvider(&alg,BCRYPT_ECDH_P256_ALGORITHM,nullptr,0)==0 &&
            BCryptGenerateKeyPair(alg,&key,256,0)==0 && BCryptFinalizeKeyPair(key,0)==0 &&
            BCryptExportKey(key,nullptr,BCRYPT_ECCPUBLIC_BLOB,pub.data(),(ULONG)pub.size(),&bytes,0)==0 &&
            bytes==pub.size();
    }
    bool derive(const IdentityPublic &other,const CompatDigest &transcript,CompatDigest &mask){
        BCRYPT_KEY_HANDLE remote=nullptr;BCRYPT_SECRET_HANDLE secret=nullptr;
        bool ok=BCryptImportKeyPair(alg,nullptr,BCRYPT_ECCPUBLIC_BLOB,&remote,(PUCHAR)other.data(),(ULONG)other.size(),0)==0 &&
            BCryptSecretAgreement(key,remote,&secret,0)==0;
        // SHA-256 KDF of the ECDH shared secret with the signed handshake
        // transcript as context; a unique mask is used once per channel.
        wchar_t algorithm[]=BCRYPT_SHA256_ALGORITHM;
        BCryptBuffer buffers[2]={{sizeof(algorithm),KDF_HASH_ALGORITHM,algorithm},
            {(ULONG)transcript.size(),KDF_SECRET_PREPEND,(void*)transcript.data()}};
        BCryptBufferDesc parameters={BCRYPTBUFFER_VERSION,2,buffers};
        ULONG written=0;
        if(ok)ok=BCryptDeriveKey(secret,BCRYPT_KDF_HASH,&parameters,mask.data(),(ULONG)mask.size(),&written,0)==0 &&
            written==mask.size();
        if(secret)BCryptDestroySecret(secret);if(remote)BCryptDestroyKey(remote);return ok;
    }
};
static bool autoRejoinTranscript(const AutoRejoinHello &hello,const AutoRejoinProof &proof,CompatDigest &hash){
    const unsigned domain=0x41524a31u;CompatHash h;
    return h.add(&domain,sizeof(domain)) && h.add(&hello,sizeof(hello)) &&
        h.add(proof.nonce,sizeof(proof.nonce)) && h.add(proof.identity.data(),(unsigned)proof.identity.size()) &&
        h.add(proof.exchange.data(),(unsigned)proof.exchange.size()) && h.finish(hash);
}
static bool autoRejoinHash(unsigned domain,const CompatDigest &transcript,const void *payload,unsigned bytes,CompatDigest &hash){
    CompatHash h;return h.add(&domain,sizeof(domain)) && h.add(transcript.data(),32) &&
        (!bytes || h.add(payload,bytes)) && h.finish(hash);
}
struct AutoRejoinChannel {
    CheckpointSocket socket;
    CompatDigest transcript={},mask={};
    IdentityPublic hostIdentity={};
    ~AutoRejoinChannel(){SecureZeroMemory(mask.data(),mask.size());}
};
static bool autoRejoinConnect(const RejoinTicket &t,CheckpointSocket &peer){
    peer.value=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(peer.value==INVALID_SOCKET || !checkpointSocketTimeout(peer.value))return false;
    sockaddr_in source={},target={};source.sin_family=target.sin_family=AF_INET;
    source.sin_addr.s_addr=htonl(t.localIP);target.sin_addr.s_addr=htonl(t.hostIP);target.sin_port=htons((unsigned short)t.port);
    u_long one=1,zero=0;
    if(bind(peer.value,(sockaddr*)&source,sizeof(source)) || ioctlsocket(peer.value,FIONBIO,&one))return false;
    int result=connect(peer.value,(sockaddr*)&target,sizeof(target));
    if(result && WSAGetLastError()!=WSAEWOULDBLOCK)return false;
    if(result){
        fd_set write,err;FD_ZERO(&write);FD_ZERO(&err);FD_SET(peer.value,&write);FD_SET(peer.value,&err);
        timeval wait={2,0};int error=0,len=sizeof(error);
        if(select(0,nullptr,&write,&err,&wait)<=0 || FD_ISSET(peer.value,&err) ||
            getsockopt(peer.value,SOL_SOCKET,SO_ERROR,(char*)&error,&len) || error)return false;
    }
    return ioctlsocket(peer.value,FIONBIO,&zero)==0;
}
static bool autoRejoinHostProof(AutoRejoinChannel &channel,const AutoRejoinHello &hello,IdentityKey &key,
    const CompatDigest &expected,const std::atomic<bool> &cancelled){
    AutoRejoinECDH ephemeral;AutoRejoinProof proof;
    if(!ephemeral.open() || BCryptGenRandom(nullptr,proof.nonce,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)return false;
    proof.identity=key.pub;proof.exchange=ephemeral.pub;
    CompatDigest hash={},fingerprint={};IdentitySignature sig;
    SOCKET sock=channel.socket.value;
    if(!autoRejoinTranscript(hello,proof,channel.transcript) ||
        !autoRejoinHash(0x4152484fu,channel.transcript,nullptr,0,hash) || !key.sign(hash,proof.signature) ||
        !checkpointTransferBytes(sock,&proof,sizeof(proof),true,cancelled) ||
        !checkpointTransferBytes(sock,sig.data(),(unsigned)sig.size(),false,cancelled) ||
        !autoRejoinHash(0x41524755u,channel.transcript,nullptr,0,hash) ||
        !identityVerify(hello.identity,hash,sig,fingerprint) || fingerprint!=expected ||
        !ephemeral.derive(hello.exchange,channel.transcript,channel.mask))return false;
    return autoRejoinHash(0x41524143u,channel.transcript,nullptr,0,hash) && key.sign(hash,sig) &&
        checkpointTransferBytes(sock,sig.data(),(unsigned)sig.size(),true,cancelled);
}
static bool autoRejoinClientProof(AutoRejoinChannel &channel,const RejoinTicket &t,IdentityKey &key,unsigned mode,
    bool wrong,const std::atomic<bool> &cancelled){
    AutoRejoinECDH ephemeral;AutoRejoinHello hello;AutoRejoinProof proof;
    if(!ephemeral.open())return false;
    hello.mode=mode;hello.generation=t.generation;hello.identity=key.pub;hello.exchange=ephemeral.pub;
    // Negative fixture: send an obsolete handshake generation to the
    // actual current endpoint. Never changes the persisted ticket.
    if(mode==2 && t.generation && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) &&
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_STALE_GENERATION",nullptr,0))--hello.generation;
    hello.base.slot=t.receipt.slot;hello.base.match=t.receipt.match;hello.base.rules=t.receipt.rules;
    hello.base.setup=t.receipt.setup;hello.base.roster=t.receipt.roster;hello.base.executable=t.executable;
    CompatDigest hash={},fingerprint={};IdentitySignature sig;SOCKET sock=channel.socket.value;
    if(BCryptGenRandom(nullptr,hello.base.guestNonce,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0 ||
        !checkpointTransferBytes(sock,&hello,sizeof(hello),true,cancelled) ||
        !checkpointTransferBytes(sock,&proof,sizeof(proof),false,cancelled) ||
        !autoRejoinTranscript(hello,proof,channel.transcript) ||
        !autoRejoinHash(0x4152484fu,channel.transcript,nullptr,0,hash) ||
        !identityVerify(proof.identity,hash,proof.signature,fingerprint) || fingerprint!=t.receipt.host ||
        !ephemeral.derive(proof.exchange,channel.transcript,channel.mask) ||
        !autoRejoinHash(0x41524755u,channel.transcript,nullptr,0,hash) || !key.sign(hash,sig))return false;
    if(wrong)sig[0]^=1;
    channel.hostIdentity=proof.identity;
    return checkpointTransferBytes(sock,sig.data(),(unsigned)sig.size(),true,cancelled) &&
        checkpointTransferBytes(sock,sig.data(),(unsigned)sig.size(),false,cancelled) &&
        autoRejoinHash(0x41524143u,channel.transcript,nullptr,0,hash) &&
        identityVerify(proof.identity,hash,sig,fingerprint) && fingerprint==t.receipt.host;
}
static bool autoRejoinMakePlan(const AutoRejoinEpoch &epoch,const RejoinTicket &t,const char *key,AutoRejoinPlan &plan){
    const auto &s=epoch.snapshot;
    if(epoch.version!=2 || t.generation>=REJOIN_MAX_GENERATIONS || epoch.generation!=t.generation+1 || epoch.match!=t.receipt.match || epoch.mask!=t.receipt.mask ||
        epoch.missing==0 || epoch.missing>=MAX_SLOTS || !(epoch.mask&(1u<<epoch.missing)) ||
        epoch.port!=t.port+1 || epoch.port>=65535 || s.version!=1 || !s.frame ||
        s.frame>0x7fffffffu-4096u || s.bytes<16 || s.bytes>CHECKPOINT_TRANSFER_LIMIT ||
        strlen(key)!=32)return false;
    unsigned char raw[16]={};if(!identityHexRead(key,raw,16))return false;
    SecureZeroMemory(raw,sizeof(raw));
    plan.state[0]=s.frame;plan.state[1]=s.crc;plan.state[2]=s.rng;plan.state[3]=s.counter;
    plan.state[4]=epoch.mask;plan.state[5]=epoch.port;plan.missing=epoch.missing;plan.generation=epoch.generation;
    memcpy(plan.digest,s.sha.data(),32);memcpy(plan.key,key,33);
    CompatDigest hash={};
    if(!compatDigest(&epoch,sizeof(epoch),hash))return false;
    memcpy(plan.epochDigest,hash.data(),32);return true;
}
static bool autoRejoinSendGrant(AutoRejoinChannel &channel,const AutoRejoinEpoch &epoch,const char key[33],
    IdentityKey &identity,const std::atomic<bool> &cancelled){
    AutoRejoinGrant grant;grant.epoch=epoch;CompatDigest hash;
    for(unsigned i=0;i<32;++i)grant.encryptedKey[i]=(unsigned char)key[i]^channel.mask[i];
    bool ok=autoRejoinHash(0x41524752u,channel.transcript,&grant.epoch,sizeof(grant.epoch)+sizeof(grant.encryptedKey),hash) &&
        identity.sign(hash,grant.signature) &&
        checkpointTransferBytes(channel.socket.value,&grant,sizeof(grant),true,cancelled);
    SecureZeroMemory(channel.mask.data(),channel.mask.size());return ok;
}
static bool autoRejoinReceiveGrant(AutoRejoinChannel &channel,const RejoinTicket &t,AutoRejoinEpoch &epoch,
    AutoRejoinPlan &plan,const std::atomic<bool> &cancelled,DWORD waitLimit=0){
    // A watcher may idle for minutes, but the authenticated transfer itself is bounded.
    const DWORD started=GetTickCount();
    while(!cancelled.load() && (!waitLimit || GetTickCount()-started<waitLimit)){
        fd_set ready;FD_ZERO(&ready);FD_SET(channel.socket.value,&ready);timeval wait={0,100000};
        int n=select(0,&ready,nullptr,nullptr,&wait);if(n<0)return false;if(n)break;
    }
    if(cancelled.load() || (waitLimit && GetTickCount()-started>=waitLimit))return false;
    AutoRejoinGrant grant;CompatDigest hash={},fingerprint={};
    if(!checkpointTransferBytes(channel.socket.value,&grant,sizeof(grant),false,cancelled) ||
        !autoRejoinHash(0x41524752u,channel.transcript,&grant.epoch,sizeof(grant.epoch)+sizeof(grant.encryptedKey),hash) ||
        !identityVerify(channel.hostIdentity,hash,grant.signature,fingerprint) || fingerprint!=t.receipt.host)return false;
    char key[33]={};for(unsigned i=0;i<32;++i)key[i]=(char)(grant.encryptedKey[i]^channel.mask[i]);
    SecureZeroMemory(channel.mask.data(),channel.mask.size());epoch=grant.epoch;
    bool ok=autoRejoinMakePlan(epoch,t,key,plan);SecureZeroMemory(key,sizeof(key));return ok;
}

struct AutoRejoinWinsock {
    bool ready=false;
    AutoRejoinWinsock(){WSADATA data={};ready=WSAStartup(MAKEWORD(2,2),&data)==0;}
    ~AutoRejoinWinsock(){if(ready)WSACleanup();}
};
struct AutoRejoinJob {
    RejoinTicket ticket,nextTicket;
    unsigned ips[MAX_SLOTS]={};
    std::string log;
    std::shared_ptr<IdentityKey> key;
    std::atomic<bool> cancelled{false};
    std::atomic<unsigned> snapshotRequest{0};
    std::atomic<int> snapshotState{0},status{0};
    bool nextPersisted=false; // main-thread only
    AutoRejoinPlan plan;
    RejoinSnapshot snapshot;
    std::vector<unsigned char> payload;
    ~AutoRejoinJob(){SecureZeroMemory(plan.key,sizeof(plan.key));}
    void watch(){
        AutoRejoinWinsock winsock;if(!winsock.ready){status=-1;return;}
        std::unique_ptr<AutoRejoinChannel> channel;
        const DWORD started=GetTickCount();
        while(!cancelled.load() && GetTickCount()-started<15000u){
            auto attempt=std::make_unique<AutoRejoinChannel>();
            if(autoRejoinConnect(ticket,attempt->socket) &&
                autoRejoinClientProof(*attempt,ticket,*key,1,false,cancelled)){channel=std::move(attempt);break;}
            Sleep(150);
        }
        if(!channel){rejoinLog(log,"REJOIN_WATCH_FAILED",ticket.receipt.slot);status=-1;return;}
        rejoinLog(log,"REJOIN_WATCH_READY",ticket.receipt.slot);
        if(FILE *f=fopen(log.c_str(),"a")){fprintf(f,"REJOIN_WATCH_EPOCH slot=%u generation=%u port=%u\n",ticket.receipt.slot,ticket.generation,ticket.port);fclose(f);}
        AutoRejoinEpoch epoch;
        if(!autoRejoinReceiveGrant(*channel,ticket,epoch,plan,cancelled) || epoch.missing==ticket.receipt.slot){
            if(!cancelled.load())rejoinLog(log,"REJOIN_WATCH_CLOSED",ticket.receipt.slot);status=-1;return;
        }
        rejoinLog(log,"REJOIN_SIGNED_EPOCH_RECEIVED",ticket.receipt.slot);status=1;
    }
    void host(){
        AutoRejoinWinsock winsock;if(!winsock.ready){status=-1;return;}
        CheckpointSocket listener;listener.value=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        sockaddr_in address={};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(ticket.hostIP);
        address.sin_port=htons((unsigned short)ticket.port);
        if(listener.value==INVALID_SOCKET || bind(listener.value,(sockaddr*)&address,sizeof(address)) ||
            listen(listener.value,MAX_SLOTS)){rejoinLog(log,"REJOIN_LISTENER_FAILED",0);status=-1;return;}
        rejoinLog(log,"REJOIN_PROBE_LISTENING",0);
        if(FILE *f=fopen(log.c_str(),"a")){fprintf(f,"REJOIN_LISTENER_EPOCH generation=%u port=%u\n",ticket.generation,ticket.port);fclose(f);}
        std::unique_ptr<AutoRejoinChannel> watchers[MAX_SLOTS];bool seen[MAX_SLOTS]={};
        // A crash may occur hours into a match. The listener is owned by the
        // active match, and is cancelled on match/lobby teardown, not a clock.
        while(!cancelled.load()){
            fd_set reads;FD_ZERO(&reads);FD_SET(listener.value,&reads);
            for(unsigned i=1;i<MAX_SLOTS;++i)if(watchers[i])FD_SET(watchers[i]->socket.value,&reads);
            timeval wait={0,100000};int selected=select(0,&reads,nullptr,nullptr,&wait);if(selected<0)break;if(!selected)continue;
            // A real crashed process closes its established control socket.
            // Readable data is not part of the watch protocol and is rejected.
            for(unsigned i=1;i<MAX_SLOTS;++i)if(watchers[i] && FD_ISSET(watchers[i]->socket.value,&reads)){
                char b=0;int n=recv(watchers[i]->socket.value,&b,1,MSG_PEEK);
                if(n==0 || n>0 || WSAGetLastError()!=WSAEWOULDBLOCK){
                    watchers[i].reset();rejoinLog(log,"REJOIN_ORIGINAL_CONNECTION_LOST",i);
                }
            }
            if(!FD_ISSET(listener.value,&reads))continue;
            sockaddr_in from={};int len=sizeof(from);auto channel=std::make_unique<AutoRejoinChannel>();
            channel->socket.value=accept(listener.value,(sockaddr*)&from,&len);
            if(channel->socket.value==INVALID_SOCKET || !checkpointSocketTimeout(channel->socket.value))continue;
            AutoRejoinHello hello;
            if(!checkpointTransferBytes(channel->socket.value,&hello,sizeof(hello),false,cancelled) ||
                !rejoinHelloMatches(hello.base,ticket) || ips[hello.base.slot]!=ntohl(from.sin_addr.s_addr) ||
                (hello.mode!=1 && hello.mode!=2)){
                rejoinLog(log,"REJOIN_HELLO_REJECTED",hello.base.slot);continue;
            }
            const unsigned slot=hello.base.slot;
            if(hello.generation!=ticket.generation){
                rejoinLog(log,"REJOIN_STALE_GENERATION_REJECTED",slot);continue;
            }
            bool allOtherWatching=true;
            for(unsigned i=1;i<MAX_SLOTS;++i)if(i!=slot && (ticket.receipt.mask&(1u<<i)) && !watchers[i])allOtherWatching=false;
            if((hello.mode==1 && seen[slot]) ||
                (hello.mode==2 && (!seen[slot] || watchers[slot] || !allOtherWatching))){
                rejoinLog(log,watchers[slot]?"REJOIN_SLOT_STILL_ACTIVE":"REJOIN_ROSTER_NOT_READY",slot);continue;
            }
            if(!autoRejoinHostProof(*channel,hello,*key,ticket.receipt.members[slot],cancelled)){
                rejoinLog(log,"REJOIN_IDENTITY_REJECTED",slot);continue;
            }
            if(hello.mode==1){
                watchers[slot]=std::move(channel);seen[slot]=true;rejoinLog(log,"REJOIN_WATCH_AUTHENTICATED",slot);
                if(FILE *f=fopen(log.c_str(),"a")){fprintf(f,"REJOIN_WATCH_AUTH_EPOCH slot=%u generation=%u port=%u\n",slot,ticket.generation,ticket.port);fclose(f);}
                continue;
            }
            rejoinLog(log,"REJOIN_AUTHENTICATED_NOT_JOINED",slot);
            // The engine supplies a snapshot only when its old UDP lockstep
            // has stalled. Every other player must independently match it.
            snapshotRequest=slot;const DWORD requested=GetTickCount();
            while(!cancelled.load() && snapshotState.load()==0 && GetTickCount()-requested<30000u)Sleep(10);
            AutoRejoinEpoch epoch;epoch.missing=slot;epoch.mask=ticket.receipt.mask;epoch.port=ticket.port+1;
            epoch.match=ticket.receipt.match;epoch.generation=ticket.generation+1;
            unsigned char random[16]={};char newKey[33]={};
            bool ok=!cancelled.load() && snapshotState.load()==1 && payload.size()==snapshot.bytes &&
                compatDigest(payload.data(),snapshot.bytes,snapshot.sha) &&
                BCryptGenRandom(nullptr,epoch.nonce.data(),16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0 &&
                BCryptGenRandom(nullptr,random,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0;
            epoch.snapshot=snapshot;
            if(ok){const auto hex=identityHex(random,16);memcpy(newKey,hex.c_str(),33);ok=autoRejoinMakePlan(epoch,ticket,newKey,plan);}
            SecureZeroMemory(random,sizeof(random));
            if(ok)ok=autoRejoinSendGrant(*channel,epoch,newKey,*key,cancelled) &&
                checkpointTransferBytes(channel->socket.value,payload.data(),snapshot.bytes,true,cancelled);
            if(ok){
                if(FILE *f=fopen(log.c_str(),"a")){
                    fprintf(f,"REJOIN_SNAPSHOT_SENT slot=%u frame=%u crc=%08X rng=%08X counter=%u bytes=%u sha256=%s\n",
                        slot,snapshot.frame,snapshot.crc,snapshot.rng,snapshot.counter,snapshot.bytes,identityHex(snapshot.sha.data(),32).c_str());fclose(f);
                }
                for(unsigned i=1;i<MAX_SLOTS && ok;++i)if(watchers[i]){
                    ok=autoRejoinSendGrant(*watchers[i],epoch,newKey,*key,cancelled);
                    if(ok)rejoinLog(log,"REJOIN_SIGNED_EPOCH_SENT",i);
                }
            }
            SecureZeroMemory(newKey,sizeof(newKey));
            if(ok){rejoinLog(log,"REJOIN_EPOCH_DISTRIBUTED",slot);status=1;}
            else{rejoinLog(log,"REJOIN_SNAPSHOT_FAILED",slot);status=-1;}
            return; // main thread re-arms only after the verified barrier completes
        }
        status=-1;
    }
};
static std::shared_ptr<AutoRejoinJob> autoRejoinJob;
static bool autoRejoinEnabled(){
    char enabled[8]={};
    const bool preview=GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_RECONNECT",enabled,sizeof(enabled))==1 &&
        enabled[0]=='1' && (GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_USERDATA",nullptr,0) ||
                            GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0));
    return preview || (GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) &&
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_AUTO",nullptr,0));
}
static void autoRejoinCancel(){
    if(autoRejoinJob)autoRejoinJob->cancelled=true;
    autoRejoinJob.reset();
}
static void autoRejoinStart(const RejoinTicket &ticket,LANGameInfo *game,const std::string &log){
    autoRejoinCancel();
    auto job=std::make_shared<AutoRejoinJob>();job->ticket=ticket;job->log=log;job->key=std::make_shared<IdentityKey>();
    if(!job->key->open() || job->key->digest!=ticket.receipt.members[ticket.receipt.slot])return;
    for(unsigned i=0;i<MAX_SLOTS;++i)if(ticket.receipt.mask&(1u<<i))job->ips[i]=game->getConstLANSlot(i)->getIP();
    try{std::thread([job](){try{if(job->ticket.receipt.slot)job->watch();else job->host();}
        catch(...){job->status=-1;}}).detach();}catch(...){return;}
    autoRejoinJob=job;
}
static int autoRejoinGuestTransfer(const RejoinTicket &t,IdentityKey &key,bool wrong,const std::string &directory,
    const std::atomic<bool> &cancelled,std::atomic<int> &phase,AutoRejoinPlan &plan,std::string &receivedPath,RejoinSnapshot &receivedSnapshot){
    AutoRejoinWinsock winsock;if(!winsock.ready || !t.receipt.slot)return -2;
    AutoRejoinChannel channel;
    if(!autoRejoinConnect(t,channel.socket))return -2;
    phase=2;
    if(!autoRejoinClientProof(channel,t,key,2,wrong,cancelled))return -3;
    phase=3;
    AutoRejoinEpoch epoch;
    if(!autoRejoinReceiveGrant(channel,t,epoch,plan,cancelled,60000u) || epoch.missing!=t.receipt.slot)return -3;
    phase=4;
    const auto &snap=epoch.snapshot;
    std::vector<unsigned char> bytes(snap.bytes);CompatDigest actual;
    if(!checkpointTransferBytes(channel.socket.value,bytes.data(),snap.bytes,false,cancelled) ||
        !compatDigest(bytes.data(),snap.bytes,actual) || actual!=snap.sha)return -4;
    const std::string path=directory+"\\rejoin-live-"+identityHex(t.receipt.match.data(),16)+"-"+identityHex(epoch.nonce.data(),16)+".sav";
    if(!identityWriteNew(path,bytes.data(),snap.bytes))return -5;
    char meta[1024]={};int n=snprintf(meta,sizeof(meta),
        "type=REJOIN_PROBE_ONLY\nframe=%u\ncrc=%08X\nrng=%08X\nobject_counter=%u\nbytes=%u\nsha256=%s\n",
        snap.frame,snap.crc,snap.rng,snap.counter,snap.bytes,identityHex(snap.sha.data(),32).c_str());
    if(n<=0 || (unsigned)n>=sizeof(meta) || !identityWriteNew(path+".txt",meta,n)){DeleteFileA(path.c_str());return -5;}
    receivedPath=path;receivedSnapshot=snap;return 5;
}
static void autoRejoinPublishGuest(const RejoinTicket &t,AutoRejoinPlan &plan){
    autoRejoinCancel();auto job=std::make_shared<AutoRejoinJob>();job->ticket=t;job->plan=plan;job->status=1;
    job->log=std::string(TheGlobalData->getPath_UserData().str())+"private-rejoin.txt";
    SecureZeroMemory(plan.key,sizeof(plan.key));autoRejoinJob=job;
    rejoinLog(job->log,"REJOIN_SIGNED_EPOCH_RECEIVED",t.receipt.slot);
}
static bool autoRejoinGuest(const RejoinTicket &t,bool wrong,std::string &receivedPath,RejoinSnapshot &receivedSnapshot){
    IdentityKey key;std::atomic<bool> cancelled{false};std::atomic<int> phase{1};AutoRejoinPlan plan;
    if(!key.open())return false;
    const int result=autoRejoinGuestTransfer(t,key,wrong,identityDirectory(),cancelled,phase,plan,receivedPath,receivedSnapshot);
    if(result==5)autoRejoinPublishGuest(t,plan);
    SecureZeroMemory(plan.key,sizeof(plan.key));return result==5;
}
// Main menu recovery owns a separate job; the worker never touches engine state.
struct AutoRejoinMenuRequest {
    RejoinTicket ticket; IdentityKey key; AutoRejoinPlan plan; RejoinSnapshot snapshot;
    std::string directory,path,log;
    std::atomic<bool> cancelled{false};std::atomic<int> phase{1};
    int lastLogged=0;
    ~AutoRejoinMenuRequest(){SecureZeroMemory(plan.key,sizeof(plan.key));}
};
static std::shared_ptr<AutoRejoinMenuRequest> autoRejoinMenuRequest;
static IdentityMatch autoRejoinMenuMatch={};
static bool autoRejoinMenuFound=false;
static int autoRejoinMenuError=0;
static std::string autoRejoinMenuLog(){return std::string(TheGlobalData->getPath_UserData().str())+"private-rejoin-menu.txt";}
static void autoRejoinMenuLogPhase(const std::string &log,const char *event,int phase){
    if(FILE *f=fopen(log.c_str(),"a")){fprintf(f,"%s phase=%d\n",event,phase);fclose(f);}
}
static bool autoRejoinMenuDiscover(){
    autoRejoinMenuFound=false;autoRejoinMenuError=0;
    if(!autoRejoinEnabled() || TheLAN)return false;
    WIN32_FIND_DATAA data={};const HANDLE find=FindFirstFileA((identityDirectory()+"\\rejoin-*.dpapi").c_str(),&data);
    if(find==INVALID_HANDLE_VALUE)return false;
    std::vector<std::pair<ULONGLONG,IdentityMatch>> candidates;
    do{
        const std::string name=data.cFileName;IdentityMatch match;
        if(!(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY) && name.size()==45 &&
            name.compare(0,7,"rejoin-")==0 && name.compare(39,6,".dpapi")==0 &&
            identityHexRead(name.substr(7,32).c_str(),match.data(),16)){
            ULARGE_INTEGER timestamp;timestamp.LowPart=data.ftLastWriteTime.dwLowDateTime;timestamp.HighPart=data.ftLastWriteTime.dwHighDateTime;
            candidates.emplace_back(timestamp.QuadPart,match);
        }
    }while(FindNextFileA(find,&data));
    FindClose(find);std::sort(candidates.begin(),candidates.end(),[](const auto &a,const auto &b){return a.first>b.first;});
    for(const auto &candidate:candidates){
        RejoinTicket ticket;
        if(rejoinReadTicket(candidate.second,ticket) && ticket.receipt.slot && ticket.generation<REJOIN_MAX_GENERATIONS){
            autoRejoinMenuMatch=candidate.second;autoRejoinMenuFound=true;
            rejoinLog(autoRejoinMenuLog(),"REJOIN_MENU_TICKET_DISCOVERED",ticket.receipt.slot);break;
        }
    }
    return autoRejoinMenuFound;
}
static int autoRejoinMenuStatus(){return autoRejoinMenuRequest?autoRejoinMenuRequest->phase.load():autoRejoinMenuError;}
static bool autoRejoinMenuStart(){
    if(!autoRejoinEnabled() || !autoRejoinMenuFound || TheLAN || autoRejoinMenuStatus()>0)return false;
    autoRejoinMenuRequest.reset();autoRejoinMenuError=0;
    auto request=std::make_shared<AutoRejoinMenuRequest>();
    request->directory=identityDirectory();request->log=autoRejoinMenuLog();
    autoRejoinMenuLogPhase(request->log,"REJOIN_MENU_BUTTON_CLICKED",0);
    if(!rejoinReadTicket(autoRejoinMenuMatch,request->ticket) || !request->ticket.receipt.slot ||
        !rejoinCheckSetupAndRules(request->ticket) || !request->key.open()){
        autoRejoinMenuError=-1;autoRejoinMenuLogPhase(request->log,"REJOIN_MENU_FAILED",-1);return false;
    }
    rejoinLog(std::string(TheGlobalData->getPath_UserData().str())+"private-rejoin.txt","REJOIN_SETUP_RULES_VERIFIED",request->ticket.receipt.slot);
    autoRejoinMenuRequest=request;
    try{
        std::thread([request](){
            int result=-5;
            try{result=autoRejoinGuestTransfer(request->ticket,request->key,false,request->directory,
                request->cancelled,request->phase,request->plan,request->path,request->snapshot);}catch(...){}
            if(result<0)autoRejoinMenuLogPhase(request->log,"REJOIN_MENU_FAILED",result);request->phase=result;
        }).detach();
    }catch(...){autoRejoinMenuLogPhase(request->log,"REJOIN_MENU_FAILED",-5);request->phase=-5;return false;}
    return true;
}

// Main thread copies a plan only after the worker's release publication.
static bool autoRejoinGetEpoch(unsigned state[6],unsigned digest[8],unsigned epochDigest[8],char key[33],unsigned &missing,unsigned &generation){
    auto job=autoRejoinJob;
    if(!job || job->cancelled.load() || job->status.load()!=1)return false;
    memcpy(state,job->plan.state,24);memcpy(digest,job->plan.digest,32);memcpy(epochDigest,job->plan.epochDigest,32);
    memcpy(key,job->plan.key,33);missing=job->plan.missing;generation=job->plan.generation;return true;
}
static bool autoRejoinHold(){
    auto job=autoRejoinJob;
    return job && !job->ticket.receipt.slot && !job->cancelled.load() &&
        job->snapshotState.load()==1 && job->status.load()==0;
}
// Before READY, persist the next epoch ticket atomically. This prevents a
// successful release from leaving a restarted player with only the old port.
// A crash during the barrier itself is still a fail-closed QA failure.
static bool autoRejoinPrepareNext(){
    auto job=autoRejoinJob;
    if(!job || job->status.load()!=1 || job->cancelled.load())return false;
    if(job->plan.generation!=job->ticket.generation+1)return false;
    if(job->plan.generation>=REJOIN_MAX_GENERATIONS || job->ticket.port>65529u)return true;
    RejoinTicket next=job->ticket;next.generation=job->plan.generation;next.port+=4;
    if(!rejoinValidTicket(next,next.receipt.match) || !rejoinWriteTicket(next)){
        rejoinLog(job->log,"REJOIN_NEXT_TICKET_FAILED",next.receipt.slot);return false;
    }
    job->nextTicket=next;job->nextPersisted=true;
    if(FILE *f=fopen(job->log.c_str(),"a")){fprintf(f,"REJOIN_NEXT_TICKET_SAVED slot=%u generation=%u port=%u\n",next.receipt.slot,next.generation,next.port);fclose(f);}
    return true;
}
static void autoRejoinComplete(LANGameInfo *game){
    auto job=autoRejoinJob;if(!job)return;
    SecureZeroMemory(job->plan.key,sizeof(job->plan.key));job->status=2;
    if(job->nextPersisted && game)autoRejoinStart(job->nextTicket,game,job->log);
}