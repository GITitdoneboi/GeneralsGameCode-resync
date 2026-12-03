// Bounded, authenticated checkpoint transfer on a background TCP worker.
// No engine/UI globals are accessed by workers. The trusted LAN is not encrypted.
#pragma pack(push,1)
struct CheckpointOffer {
    unsigned version=1,port=0,saveBytes=0,metaBytes=0;
    IdentityMatch match={};
    CompatDigest save={},meta={};
};
struct CheckpointRequest {
    unsigned magic=0x43505251u,slot=0;
    IdentityPublic pub={};IdentitySignature signature={};
};
#pragma pack(pop)
static constexpr unsigned CHECKPOINT_TRANSFER_LIMIT=64u*1024u*1024u;
static constexpr unsigned CHECKPOINT_OFFER_BYTES=sizeof(CheckpointOffer)+IDENTITY_PUBLIC_BYTES+IDENTITY_SIGNATURE_BYTES;
static constexpr unsigned CHECKPOINT_REQUEST_DOMAIN=0x43505251u;
static_assert(CHECKPOINT_OFFER_BYTES<=COMPAT_CHUNK,"checkpoint offer too large");
struct CheckpointSocket {
    SOCKET value=INVALID_SOCKET;
    ~CheckpointSocket(){if(value!=INVALID_SOCKET)closesocket(value);}
};
static bool checkpointReadBytes(const std::string &path,std::vector<unsigned char> &bytes,unsigned size) {
    if(!size || size>CHECKPOINT_TRANSFER_LIMIT)return false;
    bytes.resize(size);return identityRead(path,bytes.data(),size);
}
static bool checkpointSocketTimeout(SOCKET s) {
    DWORD timeout=15000;
    return !setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(const char*)&timeout,sizeof(timeout)) &&
        !setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,(const char*)&timeout,sizeof(timeout));
}
static bool checkpointTransferBytes(SOCKET sock,void *data,unsigned size,bool sending,const std::atomic<bool> &cancelled) {
    unsigned char *p=(unsigned char*)data;const DWORD started=GetTickCount();
    while(size && !cancelled.load() && GetTickCount()-started<90000u){
        int n=sending?send(sock,(const char*)p,min(size,32768u),0):recv(sock,(char*)p,min(size,32768u),0);
        if(n<=0 || (unsigned)n>size)return false;
        p+=n;size-=(unsigned)n;
    }
    return size==0 && !cancelled.load();
}
static bool checkpointRequestHash(const CheckpointOffer &offer,const IdentityMatch &attempt,const unsigned char nonce[16],unsigned slot,CompatDigest &hash) {
    unsigned char payload[16+sizeof(CheckpointOffer)]={};
    memcpy(payload,attempt.data(),16);memcpy(payload+16,&offer,sizeof(offer));
    return identityChallengeHash(CHECKPOINT_REQUEST_DOMAIN,slot,nonce,payload,sizeof(payload),hash);
}
static bool checkpointOfferSign(const CheckpointOffer &offer,const IdentityMatch &attempt,unsigned char *wire,const CompatDigest &host) {
    IdentityKey key;CompatDigest hash;IdentitySignature sig;
    if(!key.open() || key.digest!=host || !identityChallengeHash(0x43504f46u,0,attempt.data(),&offer,sizeof(offer),hash) || !key.sign(hash,sig))return false;
    memcpy(wire,&offer,sizeof(offer));memcpy(wire+sizeof(offer),key.pub.data(),key.pub.size());
    memcpy(wire+sizeof(offer)+key.pub.size(),sig.data(),sig.size());return true;
}
static bool checkpointOfferVerify(const unsigned char *wire,const IdentityMatch &attempt,CheckpointOffer &offer,CompatDigest &host) {
    IdentityPublic pub;IdentitySignature sig;CompatDigest hash;
    memcpy(&offer,wire,sizeof(offer));memcpy(pub.data(),wire+sizeof(offer),pub.size());memcpy(sig.data(),wire+sizeof(offer)+pub.size(),sig.size());
    return offer.version==1 && offer.port>=1024 && offer.port<=65535 && offer.saveBytes>=16 &&
        offer.saveBytes<=CHECKPOINT_TRANSFER_LIMIT && offer.metaBytes>0 && offer.metaBytes<2048 &&
        identityChallengeHash(0x43504f46u,0,attempt.data(),&offer,sizeof(offer),hash) && identityVerify(pub,hash,sig,host);
}
struct CheckpointHostTransfer {
    std::atomic<bool> cancelled{false};
    std::atomic<unsigned> completed{0};
    CheckpointSocket listener;
    CheckpointOffer offer;
    IdentityMatch attempt;
    IdentityReceipt receipt;
    unsigned ips[MAX_SLOTS]={};
    std::vector<unsigned char> save,meta;
    unsigned char wire[CHECKPOINT_OFFER_BYTES]={};
    void run(){
        const DWORD started=GetTickCount();
        while(!cancelled.load() && GetTickCount()-started<180000u){
            fd_set ready;FD_ZERO(&ready);FD_SET(listener.value,&ready);timeval wait={0,100000};
            int n=select(0,&ready,nullptr,nullptr,&wait);if(n<0)break;if(!n)continue;
            sockaddr_in from={};int length=sizeof(from);CheckpointSocket peer;
            peer.value=accept(listener.value,(sockaddr*)&from,&length);
            if(peer.value==INVALID_SOCKET)continue;
            int slot=-1;
            for(int i=1;i<MAX_SLOTS;++i)if(ips[i] && ips[i]==ntohl(from.sin_addr.s_addr)){slot=i;break;}
            if(slot<0 || !checkpointSocketTimeout(peer.value))continue;
            unsigned char challenge[16]={};
            CheckpointRequest request;CompatDigest hash={},fingerprint={};
            if(BCryptGenRandom(nullptr,challenge,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0 ||
                !checkpointTransferBytes(peer.value,challenge,16,true,cancelled) ||
                !checkpointTransferBytes(peer.value,&request,sizeof(request),false,cancelled) ||
                request.magic!=CHECKPOINT_REQUEST_DOMAIN || request.slot!=(unsigned)slot ||
                !checkpointRequestHash(offer,attempt,challenge,slot,hash) ||
                !identityVerify(request.pub,hash,request.signature,fingerprint) || fingerprint!=receipt.members[slot])continue;
            if(checkpointTransferBytes(peer.value,meta.data(),(unsigned)meta.size(),true,cancelled) &&
               checkpointTransferBytes(peer.value,save.data(),(unsigned)save.size(),true,cancelled))
                completed.fetch_or(1u<<slot);
        }
    }
};
struct CheckpointGuestTransfer {
    std::atomic<bool> cancelled{false};std::atomic<int> status{0};
    CheckpointOffer offer;IdentityMatch attempt;std::string path;
    unsigned localIP=0,hostIP=0,slot=0;
    std::shared_ptr<IdentityKey> key;
    void run(){
        CheckpointSocket peer;peer.value=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        if(peer.value==INVALID_SOCKET || !checkpointSocketTimeout(peer.value)){status=-1;return;}
        sockaddr_in source={},target={};source.sin_family=target.sin_family=AF_INET;
        source.sin_addr.s_addr=htonl(localIP);target.sin_addr.s_addr=htonl(hostIP);target.sin_port=htons((unsigned short)offer.port);
        // Bounded nonblocking connection; socket transfers then use timeouts.
        u_long one=1,zero=0;
        if(bind(peer.value,(sockaddr*)&source,sizeof(source)) || ioctlsocket(peer.value,FIONBIO,&one)){status=-1;return;}
        int result=connect(peer.value,(sockaddr*)&target,sizeof(target));
        if(result && WSAGetLastError()!=WSAEWOULDBLOCK){status=-1;return;}
        const DWORD started=GetTickCount();
        while(result && !cancelled.load() && GetTickCount()-started<15000u){
            fd_set writable,errors;FD_ZERO(&writable);FD_ZERO(&errors);FD_SET(peer.value,&writable);FD_SET(peer.value,&errors);
            timeval wait={0,100000};int n=select(0,nullptr,&writable,&errors,&wait);
            if(n<0 || FD_ISSET(peer.value,&errors))break;
            if(n>0 && FD_ISSET(peer.value,&writable)){int err=0,len=sizeof(err);if(!getsockopt(peer.value,SOL_SOCKET,SO_ERROR,(char*)&err,&len) && !err)result=0;else break;}
        }
        if(result || cancelled.load() || ioctlsocket(peer.value,FIONBIO,&zero)){status=-1;return;}
        unsigned char challenge[16]={};CheckpointRequest request;request.slot=slot;request.pub=key->pub;CompatDigest hash={};
        if(!checkpointTransferBytes(peer.value,challenge,16,false,cancelled) || !checkpointRequestHash(offer,attempt,challenge,slot,hash) ||
           !key->sign(hash,request.signature) || !checkpointTransferBytes(peer.value,&request,sizeof(request),true,cancelled)){status=-1;return;}
        std::vector<unsigned char> meta(offer.metaBytes),save(offer.saveBytes);CompatDigest metaHash={},saveHash={};
        if(!checkpointTransferBytes(peer.value,meta.data(),offer.metaBytes,false,cancelled) ||
           !checkpointTransferBytes(peer.value,save.data(),offer.saveBytes,false,cancelled) ||
           !compatDigest(meta.data(),offer.metaBytes,metaHash) || metaHash!=offer.meta ||
           !compatDigest(save.data(),offer.saveBytes,saveHash) || saveHash!=offer.save ||
           cancelled.load()){status=-1;return;}
        if(!identityWriteNew(path,save.data(),offer.saveBytes)){status=-1;return;}
        if(cancelled.load() || !identityWriteNew(path+".txt",meta.data(),offer.metaBytes)){DeleteFileA(path.c_str());status=-1;return;}
        status=1;
    }
};
static std::shared_ptr<CheckpointHostTransfer> checkpointHostTransfer;
static std::shared_ptr<CheckpointGuestTransfer> checkpointGuestTransfer;
static std::string checkpointSelectedPath,checkpointReceivedPath;
static void checkpointCancelTransfer(){
    if(checkpointHostTransfer)checkpointHostTransfer->cancelled=true;
    if(checkpointGuestTransfer)checkpointGuestTransfer->cancelled=true;
    checkpointHostTransfer.reset();checkpointGuestTransfer.reset();checkpointReceivedPath.clear();
}
static void checkpointResetSelection(){checkpointCancelTransfer();checkpointSelectedPath.clear();}
static bool checkpointStartHostTransfer(const CompatMatchBinding &binding,const unsigned char nonce[16],unsigned localIP,const unsigned ips[MAX_SLOTS]) {
    if(!binding.resume || !binding.identityBound || binding.identity.slot!=0)return false;
    auto job=std::make_shared<CheckpointHostTransfer>();
    job->offer.match=binding.identity.match;job->offer.save=binding.resumeSave;job->offer.meta=binding.resumeMeta;
    job->receipt=binding.identity;memcpy(job->attempt.data(),nonce,16);memcpy(job->ips,ips,sizeof(job->ips));
    job->offer.saveBytes=binding.resumeState[5];
    WIN32_FILE_ATTRIBUTE_DATA attr={};
    if(!GetFileAttributesExA((binding.resumePath+".txt").c_str(),GetFileExInfoStandard,&attr) || attr.nFileSizeHigh || !attr.nFileSizeLow || attr.nFileSizeLow>=2048)return false;
    job->offer.metaBytes=attr.nFileSizeLow;CompatDigest sh={},mh={};
    if(!checkpointReadBytes(binding.resumePath,job->save,job->offer.saveBytes) ||
       !checkpointReadBytes(binding.resumePath+".txt",job->meta,job->offer.metaBytes) ||
       !compatDigest(job->save.data(),job->offer.saveBytes,sh) || sh!=job->offer.save ||
       !compatDigest(job->meta.data(),job->offer.metaBytes,mh) || mh!=job->offer.meta)return false;
    job->listener.value=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);if(job->listener.value==INVALID_SOCKET)return false;
    sockaddr_in address={};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(localIP);int len=sizeof(address);
    if(bind(job->listener.value,(sockaddr*)&address,sizeof(address)) || listen(job->listener.value,MAX_SLOTS) ||
       getsockname(job->listener.value,(sockaddr*)&address,&len))return false;
    job->offer.port=ntohs(address.sin_port);
    if(!checkpointOfferSign(job->offer,job->attempt,job->wire,binding.identity.host))return false;
    // Corruption is injected only in an isolated transfer regression.
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) &&
       GetEnvironmentVariableA("GENERALS_RESYNC_TEST_TRANSFER_CORRUPT",nullptr,0))job->save[0]^=1;
    try{std::thread([job](){try{job->run();}catch(...){job->cancelled=true;}}).detach();}catch(...){return false;}
    checkpointHostTransfer=job;return true;
}
static bool checkpointStartGuestTransfer(const unsigned char *wire,const unsigned char nonce[16],unsigned slot,unsigned localIP,unsigned hostIP) {
    IdentityMatch attempt;memcpy(attempt.data(),nonce,16);CheckpointOffer offer;CompatDigest host={};
    if(!checkpointOfferVerify(wire,attempt,offer,host) || !slot || slot>=MAX_SLOTS)return false;
    if(checkpointGuestTransfer && checkpointGuestTransfer->attempt==attempt)
        return !memcmp(&checkpointGuestTransfer->offer,&offer,sizeof(offer));
    IdentityReceipt receipt;
    auto key=std::make_shared<IdentityKey>();
    if(!identityReadReceipt(offer.match,receipt) || receipt.slot!=slot || receipt.host!=host ||
       !(receipt.mask&(1u<<slot)) || !key->open() || key->digest!=receipt.members[slot])return false;
    if(checkpointGuestTransfer)checkpointGuestTransfer->cancelled=true;
    checkpointReceivedPath.clear();auto job=std::make_shared<CheckpointGuestTransfer>();
    job->offer=offer;job->attempt=attempt;job->slot=slot;job->localIP=localIP;job->hostIP=hostIP;job->key=key;
    job->path=identityDirectory()+"\\received-"+identityHex(attempt.data(),16)+".sav";
    try{std::thread([job](){try{job->run();}catch(...){job->status=-1;}}).detach();}catch(...){return false;}
    checkpointGuestTransfer=job;return true;
}
