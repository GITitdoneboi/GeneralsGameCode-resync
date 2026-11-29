/*
 * Private LAN compatibility preflight (Zero Hour).
 * Included by LANAPI.cpp: the stock LAN transport remains unchanged.
 * All state lives on the lobby/UI thread. No files or session secrets are sent;
 * only normalized virtual game paths and SHA-256 digests.
 */
#include "Common/FileSystem.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "Common/file.h"
#include <bcrypt.h>
#include <array>
#include <map>
#include <string>
#include <vector>

namespace {
using CompatDigest=std::array<unsigned char,32>;
using CompatManifest=std::map<std::string,CompatDigest>;
constexpr unsigned COMPAT_VERSION=1, COMPAT_LIMIT=1024*1024, COMPAT_WINDOW=4;
constexpr unsigned COMPAT_ROOT=1, COMPAT_ROOT_REPLY=2, COMPAT_CHUNKS=3, COMPAT_CHUNK_REPLY=4, COMPAT_ERROR=5;
#pragma pack(push,1)
struct CompatWire {
    unsigned version,kind,offset,total,count;
    unsigned char nonce[16],tag[32];
    unsigned char data[sizeof(((LANMessage*)nullptr)->GameOptions.options)-68];
};
#pragma pack(pop)
static_assert(sizeof(CompatWire)<=sizeof(((LANMessage*)nullptr)->GameOptions.options),"compat packet too large");
constexpr unsigned COMPAT_CHUNK=sizeof(CompatWire::data);
struct CompatHash {
    BCRYPT_ALG_HANDLE alg=nullptr; BCRYPT_HASH_HANDLE hash=nullptr;
    std::vector<unsigned char> object;
    bool ready=false;
    CompatHash(const char *key=nullptr) {
        DWORD size=0,n=0;
        if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,key?BCRYPT_ALG_HANDLE_HMAC_FLAG:0)!=0 ||
           BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,(PUCHAR)&size,sizeof(size),&n,0)!=0 || !size || size>65536) return;
        object.resize(size);
        ready=BCryptCreateHash(alg,&hash,object.data(),size,key?(PUCHAR)key:nullptr,key?32:0,0)==0;
    }
    ~CompatHash(){if(hash) BCryptDestroyHash(hash);if(alg) BCryptCloseAlgorithmProvider(alg,0);}
    bool add(const void *p,unsigned n){return ready && BCryptHashData(hash,(PUCHAR)p,n,0)==0;}
    bool finish(CompatDigest &out){return ready && BCryptFinishHash(hash,out.data(),(ULONG)out.size(),0)==0;}
};
static bool compatDigest(const void *p,unsigned n,CompatDigest &out,const char *key=nullptr) {
    CompatHash h(key);return h.add(p,n)&&h.finish(out);
}
static bool compatToken(char token[33]) {
    return GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",token,33)==32;
}
static bool compatPrivateIP(unsigned ip) {
    return (ip>>24)==10 || (ip>>24)==127 || (ip&0xfff00000u)==0xac100000u ||
           (ip&0xffff0000u)==0xc0a80000u || (ip&0xffc00000u)==0x64400000u || (ip&0xffff0000u)==0xa9fe0000u;
}
static bool compatPath(const std::string &p) {
    if(p.empty()||p.size()>240||p.find("..")!=std::string::npos||p.find(':')!=std::string::npos||
       p[0]=='\\'||p[0]=='/') return false;
    for(unsigned char c:p) if(c<32||c>126) return false;
    return true;
}
static bool compatVirtualFile(const char *path,CompatDigest &hash) {
    File *f=TheFileSystem->openFile(path,File::READ|File::BINARY);
    if(!f)return false;
    CompatHash h;
    unsigned char b[16384]; Int remaining=f->size(); bool ok=remaining>=0;
    while(ok && remaining>0){Int n=f->read(b,min(remaining,(Int)sizeof(b)));if(n<=0||n>remaining){ok=false;break;}ok=h.add(b,n);remaining-=n;}
    f->close();return ok&&h.finish(hash);
}
static bool compatDiskExe(CompatDigest &hash) {
    char exe[32768]={};
    DWORD len=GetModuleFileNameA(nullptr,exe,sizeof(exe));if(!len||len>=sizeof(exe))return false;
    FILE *f=fopen(exe,"rb");if(!f)return false;
    CompatHash h;unsigned char b[32768];bool ok=true;size_t n;
    while((n=fread(b,1,sizeof(b),f))!=0)if(!h.add(b,(unsigned)n)){ok=false;break;}
    ok=ok&&!ferror(f);fclose(f);return ok&&h.finish(hash);
}
static bool compatAddDir(CompatManifest &m,const AsciiString &dir,const char *pattern,const char *prefix=nullptr) {
    FilenameList list;
    TheFileSystem->getFileListInDirectory(dir,pattern,list,TRUE);
    for(const auto &file:list){
        char key[1024]={};if(!FileSystem::makePathKey(key,sizeof(key),file.str()))return false;
        std::string name=key;
        if(prefix){
            size_t pos=name.find_last_of("\\/");name=std::string(prefix)+(pos==std::string::npos?name:name.substr(pos+1));
        }
        if(!compatPath(name)||m.size()>=8192)return false;
        if(!compatVirtualFile(file.str(),m[name]))return false;
    }
    return true;
}
static bool compatBuildManifest(const AsciiString &map,CompatManifest &m,std::string &bytes,CompatDigest &root) {
    if(!TheFileSystem||map.isEmpty())return false;
    if(!compatDiskExe(m["@executable"]) ||
       !compatDigest(&TheGlobalData->m_iniCRC,sizeof(TheGlobalData->m_iniCRC),m["@loaded-ini-crc"])) return false;
    unsigned version=COMPAT_VERSION;
    if(!compatDigest(&version,sizeof(version),m["@compatibility-protocol"]))return false;
    if(!compatAddDir(m,"Data\\INI\\","*.ini") || !compatAddDir(m,"Data\\Scripts\\","*") ||
       !compatAddDir(m,"Data\\AI\\","*"))return false;
    if(!compatVirtualFile(map.str(),m["@selected-map"]))return false;
    // Include map-specific rule/script overrides; names are relative to the map,
    // not to players' personal installation or Documents paths.
    std::string mapName=map.str(); size_t sep=mapName.find_last_of("\\/");
    if(sep!=std::string::npos){
        AsciiString dir(mapName.substr(0,sep+1).c_str());
        const char *patterns[]={"*.ini","*.scb","*.lua","*.xml"};
        for(auto pattern:patterns)if(!compatAddDir(m,dir,pattern,"@map/"))return false;
    }
    if(m.size()<5)return false;
    static const char hex[]="0123456789abcdef";
    bytes.clear();
    for(const auto &entry:m){
        for(unsigned char c:entry.second){bytes+=hex[c>>4];bytes+=hex[c&15];}
        bytes+='\t';bytes+=entry.first;bytes+='\n';
        if(bytes.size()>COMPAT_LIMIT)return false;
    }
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_COMPAT_LOBBY",nullptr,0)){
        AsciiString path=TheGlobalData->getPath_UserData();path.concat("compat-test-manifest.txt");
        FILE *f=fopen(path.str(),"wb");if(f){fwrite(bytes.data(),1,bytes.size(),f);fclose(f);}
    }
    return compatDigest(bytes.data(),(unsigned)bytes.size(),root);
}
static int compatHex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;}
static bool compatParseManifest(const std::string &bytes,CompatManifest &m) {
    if(bytes.empty()||bytes.size()>COMPAT_LIMIT)return false;
    size_t start=0;
    while(start<bytes.size()){
        size_t end=bytes.find('\n',start);if(end==std::string::npos||end-start<66||bytes[start+64]!='\t')return false;
        std::string name=bytes.substr(start+65,end-start-65);
        if(!compatPath(name)||m.count(name)||m.size()>=8192)return false;
        CompatDigest hash={};
        for(unsigned i=0;i<32;++i){int a=compatHex(bytes[start+2*i]),b=compatHex(bytes[start+2*i+1]);if(a<0||b<0)return false;hash[i]=(unsigned char)((a<<4)|b);}
        m.emplace(name,hash);start=end+1;
    }
    return m.count("@executable")&&m.count("@selected-map")&&m.count("@compatibility-protocol");
}
static bool compatSign(CompatWire &w,const char *key) {
    memset(w.tag,0,sizeof(w.tag));CompatDigest tag;
    if(!compatDigest(&w,sizeof(w),tag,key))return false;
    memcpy(w.tag,tag.data(),tag.size());return true;
}
static bool compatVerify(CompatWire &w,const char *key) {
    unsigned char tag[32];memcpy(tag,w.tag,32);
    if(!compatSign(w,key))return false;
    unsigned char diff=0;for(unsigned i=0;i<32;++i)diff|=tag[i]^w.tag[i];return diff==0;
}
struct CompatPeer {
    unsigned ip=0,total=0;
    int status=0; // 0 root pending, 1 full manifest pending, 2 passed, 3 different, 4 failed
    CompatDigest root={};std::string body;std::vector<unsigned char> chunks;
};
struct CompatHost {
    LANGameInfo *game=nullptr;AsciiString map;UnicodeString name;
    char token[33]={};unsigned char nonce[16]={};
    CompatManifest manifest;std::string body;CompatDigest root={};
    CompatPeer peers[MAX_SLOTS];DWORD started=0,completed=0,lastSend=0;
    int status=0; // 0 idle, 1 checking, 2 pass, 3 fail
};
struct CompatGuest {
    LANGameInfo *game=nullptr;unsigned hostIP=0;AsciiString map;unsigned char nonce[16]={};
    std::string body;CompatDigest root={};bool ready=false;
};
static CompatHost compatHost;
static CompatGuest compatGuest;
static void compatLog(const char *line) {
    AsciiString path=TheGlobalData->getPath_UserData();path.concat("private-compatibility.txt");
    FILE *f=fopen(path.str(),"a");if(f){fprintf(f,"%s\n",line);fclose(f);}
}
static void compatReport(const UnicodeString &text) {
    AsciiString line;line.translate(text);compatLog(line.str());
    UnicodeString shortText=text;if(shortText.getLength()>g_lanMaxChatLength)shortText.truncateTo(g_lanMaxChatLength);
    TheLAN->RequestChat(shortText,LANAPIInterface::LANCHAT_SYSTEM);
}
static void compatSlotReport(int slot,const char *reason) {
    UnicodeString text; text.format(L"Compatibility: %ls - %hs",compatHost.game->getSlot(slot)->getName().str(),reason);
    compatReport(text);
}
static bool compatRosterValid() {
    char token[33]={};
    if(!TheLAN||!TheLAN->AmIHost()||!compatToken(token)||memcmp(token,compatHost.token,33))return false;
    auto game=TheLAN->GetMyGame();
    if(!game||game!=compatHost.game||game->isGameInProgress()||game->getMap()!=compatHost.map||game->getName()!=compatHost.name)return false;
    for(int i=1;i<MAX_SLOTS;++i){
        auto slot=game->getSlot(i);unsigned ip=slot&&slot->isHuman()?slot->getIP():0;
        if(ip!=compatHost.peers[i].ip || (ip&&!slot->isAccepted()))return false;
    }
    return true;
}
static void compatCompare(int slot,CompatPeer &p) {
    CompatDigest root;CompatManifest remote;
    if(!compatDigest(p.body.data(),(unsigned)p.body.size(),root)||root!=p.root||!compatParseManifest(p.body,remote)){
        p.status=4;compatSlotReport(slot,"manifest invalid or incomplete");return;
    }
    unsigned differences=0;
    // Concrete paths first, then aggregate metadata.
    std::vector<std::string> reasons;
    auto add=[&](const std::string &name,const char *why){++differences;reasons.push_back(name+" ("+why+")");};
    for(const auto &entry:compatHost.manifest){
        auto it=remote.find(entry.first);
        if(it==remote.end())add(entry.first,"missing on guest");
        else if(it->second!=entry.second)add(entry.first,"different content");
    }
    for(const auto &entry:remote)if(!compatHost.manifest.count(entry.first))add(entry.first,"extra on guest");
    std::stable_sort(reasons.begin(),reasons.end(),[](const std::string &a,const std::string &b){return (a[0]=='@')<(b[0]=='@');});
    for(unsigned i=0;i<reasons.size();++i){
        if(i<3)compatSlotReport(slot,reasons[i].c_str());
        else {char line[512];snprintf(line,sizeof(line),"slot %d: %s",slot,reasons[i].c_str());compatLog(line);}
    }
    char summary[128];snprintf(summary,sizeof(summary),"%u difference(s); game start blocked. See private-compatibility.txt.",differences);
    compatSlotReport(slot,summary);p.status=3;
}
template<class Send> static void compatSend(CompatWire &w,unsigned ip,const char *token,Send send){
    w.version=COMPAT_VERSION;if(!compatSign(w,token))return;
    LANMessage msg={};msg.messageType=LANMessage::MSG_PRIVATE_COMPAT;
    memcpy(msg.GameOptions.options,&w,sizeof(w));send(msg,ip);
}
template<class Send> static void compatReceive(const LANMessage &msg,unsigned from,Send send) {
    if(!TheLAN||!compatPrivateIP(from)||!compatPrivateIP(TheLAN->GetLocalIP()))return;
    auto game=TheLAN->GetMyGame();char token[33]={};
    if(!game||game->isGameInProgress()||!compatToken(token))return;
    CompatWire w={};memcpy(&w,msg.GameOptions.options,sizeof(w));
    if(w.version!=COMPAT_VERSION||!compatVerify(w,token))return;
    if(TheLAN->AmIHost()){
        if(compatHost.status!=1||!compatRosterValid()||memcmp(w.nonce,compatHost.nonce,16))return;
        for(int i=1;i<MAX_SLOTS;++i){
            auto &p=compatHost.peers[i];if(!p.ip||p.ip!=from)continue;
            if(w.kind==COMPAT_ERROR && p.status<2){p.status=4;compatSlotReport(i,"could not hash local game files");return;}
            if(w.kind==COMPAT_ROOT_REPLY && p.status==0){
                if(!w.total||w.total>COMPAT_LIMIT)return;
                memcpy(p.root.data(),w.data,32);p.total=w.total;
                if(p.root==compatHost.root){p.status=2;compatSlotReport(i,"compatible");}
                else {p.status=1;p.body.resize(p.total);p.chunks.resize((p.total+COMPAT_CHUNK-1)/COMPAT_CHUNK);}
                return;
            }
            if(w.kind==COMPAT_CHUNK_REPLY && p.status==1 && w.total==p.total && w.offset<p.chunks.size()){
                unsigned start=w.offset*COMPAT_CHUNK, count=min(COMPAT_CHUNK,p.total-start);
                if(w.count!=count)return;
                memcpy(&p.body[start],w.data,count);p.chunks[w.offset]=1;
                if(std::find(p.chunks.begin(),p.chunks.end(),0)==p.chunks.end())compatCompare(i,p);
                return;
            }
        }
    }else if(from==game->getIP(0)){
        if(w.kind==COMPAT_ROOT){
            if(compatGuest.game!=game||compatGuest.hostIP!=from||compatGuest.map!=game->getMap()||memcmp(w.nonce,compatGuest.nonce,16)){
                compatGuest=CompatGuest();compatGuest.game=game;compatGuest.hostIP=from;compatGuest.map=game->getMap();
                memcpy(compatGuest.nonce,w.nonce,16);CompatManifest m;
                compatGuest.ready=compatBuildManifest(compatGuest.map,m,compatGuest.body,compatGuest.root);
            }
            CompatWire r={};memcpy(r.nonce,w.nonce,16);
            r.kind=compatGuest.ready?COMPAT_ROOT_REPLY:COMPAT_ERROR;
            r.total=(unsigned)compatGuest.body.size();memcpy(r.data,compatGuest.root.data(),32);compatSend(r,from,token,send);
        }else if(w.kind==COMPAT_CHUNKS && compatGuest.ready && compatGuest.game==game && compatGuest.map==game->getMap() &&
                 !memcmp(w.nonce,compatGuest.nonce,16) && w.count<=COMPAT_WINDOW){
            unsigned total=(unsigned)compatGuest.body.size(),chunks=(total+COMPAT_CHUNK-1)/COMPAT_CHUNK;
            for(unsigned n=0;n<w.count && w.offset+n<chunks;++n){
                CompatWire r={};r.kind=COMPAT_CHUNK_REPLY;memcpy(r.nonce,w.nonce,16);r.offset=w.offset+n;r.total=total;
                unsigned start=r.offset*COMPAT_CHUNK;r.count=min(COMPAT_CHUNK,total-start);
                memcpy(r.data,compatGuest.body.data()+start,r.count);compatSend(r,from,token,send);
            }
        }
    }
}
template<class Send> static void compatTick(Send send) {
    if(!TheLAN||!TheLAN->GetMyGame()||TheLAN->GetMyGame()->isGameInProgress()){
        if(compatHost.status)compatHost=CompatHost();if(compatGuest.game)compatGuest=CompatGuest();return;
    }
    if(compatHost.status!=1)return;
    if(GetTickCount()-compatHost.lastSend<200)return;
    compatHost.lastSend=GetTickCount();
    if(!compatRosterValid()){compatHost.status=3;compatReport(UnicodeString(L"Compatibility check cancelled: lobby, map or session code changed."));return;}
    bool pending=false,failed=false;
    for(int i=1;i<MAX_SLOTS;++i){
        auto &p=compatHost.peers[i];if(!p.ip)continue;
        if(p.status<2){
            if(GetTickCount()-compatHost.started>(p.status==0?30000:90000)){p.status=4;compatSlotReport(i,"no verified response: check patch, recovery code, and connection");failed=true;continue;}
            pending=true;CompatWire w={};memcpy(w.nonce,compatHost.nonce,16);
            if(p.status==0)w.kind=COMPAT_ROOT;else{
                w.kind=COMPAT_CHUNKS;w.offset=(unsigned)(std::find(p.chunks.begin(),p.chunks.end(),0)-p.chunks.begin());
                w.count=min(COMPAT_WINDOW,(unsigned)p.chunks.size()-w.offset);
            }
            compatSend(w,p.ip,compatHost.token,send);
        }else if(p.status!=2)failed=true;
    }
    if(!pending){
        compatHost.status=failed?3:2;compatHost.completed=GetTickCount();
        compatReport(UnicodeString(failed?L"Compatibility failed. Resolve the reported differences and try Start again.":L"All players compatible. Press Start again to begin."));
    }
}
} // namespace

// First Start initiates verification; second Start begins the verified match.
bool privateLanLobbyStartCheck() {
    char token[33]={};if(!compatToken(token))return true;
    if(compatHost.status==2 && compatRosterValid() && GetTickCount()-compatHost.completed<60000)return true;
    if(compatHost.status==1 && compatRosterValid())return false;
    compatHost=CompatHost();
    if(!TheLAN||!TheLAN->AmIHost()||!TheLAN->GetMyGame())return false;
    compatHost.game=TheLAN->GetMyGame();compatHost.map=compatHost.game->getMap();compatHost.name=compatHost.game->getName();
    memcpy(compatHost.token,token,33);
    for(int i=1;i<MAX_SLOTS;++i){
        auto slot=compatHost.game->getSlot(i);if(!slot||!slot->isHuman())continue;
        unsigned ip=slot->getIP();if(!compatPrivateIP(ip)||ip==TheLAN->GetLocalIP()||!slot->isAccepted()){
            compatSlotReport(i,"not ready or not on a unique private LAN address");compatHost.status=3;return false;
        }
        for(int j=1;j<i;++j)if(compatHost.peers[j].ip==ip){compatSlotReport(i,"duplicate LAN address");compatHost.status=3;return false;}
        compatHost.peers[i].ip=ip;
    }
    compatReport(UnicodeString(L"Checking executable, effective game rules, scripts and selected map..."));
    if(!compatBuildManifest(compatHost.map,compatHost.manifest,compatHost.body,compatHost.root) ||
       BCryptGenRandom(nullptr,compatHost.nonce,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0){
        compatHost.status=3;compatReport(UnicodeString(L"Compatibility check failed: host could not hash game files or map."));return false;
    }
    char line[128];snprintf(line,sizeof(line),"HOST_MANIFEST files=%u bytes=%u",(unsigned)compatHost.manifest.size(),(unsigned)compatHost.body.size());compatLog(line);
    compatHost.status=1;compatHost.started=GetTickCount();return false;
}
bool privateLanLobbyFinalCheck() {
    char token[33]={};return !compatToken(token)||(compatHost.status==2 && compatRosterValid() && GetTickCount()-compatHost.completed<60000);
}
int privateLanLobbyCompatibilityStatus(){return compatHost.status;}
void privateLanLobbyCompatibilityReset(){compatHost=CompatHost();compatGuest=CompatGuest();}

void privateLanLogLobbyReport(const UnicodeString &message,UnsignedInt senderIP) {
    if(!TheLAN || TheLAN->AmIHost() || !TheLAN->GetMyGame() || senderIP!=TheLAN->GetMyGame()->getIP(0))return;
    AsciiString text;text.translate(message);const char *line=text.str();
    if(!strncmp(line,"Compatibility:",14)||!strncmp(line,"Compatibility failed",20)||
       !strncmp(line,"All players compatible",22)||!strncmp(line,"Checking executable",19)||
       !strncmp(line,"Compatibility check",19))compatLog(line);
}
