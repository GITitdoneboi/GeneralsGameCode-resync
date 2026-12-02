/*
 * Private LAN compatibility preflight (Zero Hour).
 * Included by LANAPI.cpp: the stock LAN transport remains unchanged.
 * All state lives on the lobby/UI thread. A fresh key is unicast only to
 * accepted, opted-in LAN guests. The LAN transport is not encrypted.
 * Compatibility data contains normalized virtual paths, SHA-256 digests and sanitized archive basenames.
 * Full local paths are kept on the local machine.
 */
#include "Common/FileSystem.h"
#include "Common/ArchiveFileSystem.h"
#include "Common/LocalFileSystem.h"
#include "GameNetwork/LANAPICallbacks.h"
#include "Common/file.h"
#include <bcrypt.h>
#include "GameNetwork/PrivateLanAddress.h"
#include <array>
#include <map>
#include <string>
#include <vector>

extern bool generatePrivateLanSessionCode(char code[33]);
extern bool applyPrivateLanSessionCode(const char *code);

namespace {
using CompatDigest=std::array<unsigned char,32>;
using CompatManifest=std::map<std::string,CompatDigest>;
struct CompatSource { std::string label, local; };
using CompatSources=std::map<std::string,CompatSource>;
constexpr unsigned COMPAT_VERSION=3, COMPAT_LIMIT=1024*1024, COMPAT_WINDOW=4;
constexpr unsigned COMPAT_ROOT=1, COMPAT_ROOT_REPLY=2, COMPAT_CHUNKS=3, COMPAT_CHUNK_REPLY=4, COMPAT_ERROR=5;
constexpr unsigned COMPAT_KEY_REQUEST=6, COMPAT_KEY_RESPONSE=7, COMPAT_START=8, COMPAT_KEY_CHALLENGE=9, COMPAT_START_MAGIC=0x4c414e32u;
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
static bool compatEndpoint(unsigned ip) {
    return privateLanEndpointValid(ip);
}
static bool compatPath(const std::string &p) {
    if(p.empty()||p.size()>240||p.find("..")!=std::string::npos||p.find(':')!=std::string::npos||
       p[0]=='\\'||p[0]=='/') return false;
    for(unsigned char c:p) if(c<32||c>126) return false;
    return true;
}
static std::string compatFullPath(const char *path) {
    char full[32768]={}; DWORD n=GetFullPathNameA(path,sizeof(full),full,nullptr);
    return n && n<sizeof(full)?std::string(full):std::string(path);
}
static std::string compatSourceLabel(std::string path) {
    size_t sep=path.find_last_of("\\/");
    if(sep!=std::string::npos)path.erase(0,sep+1);
    if(path.empty())return "archive (unknown name)";
    for(char &c:path)if((unsigned char)c<32 || (unsigned char)c>126)c='?';
    if(path.size()>160)path.resize(160);
    return "archive "+path;
}
static bool compatValidSource(const std::string &s) {
    if(s.empty()||s.size()>180)return false;
    for(unsigned char c:s)if(c<32||c>126||c=='\\'||c=='/')return false;
    return true;
}
static bool compatVirtualFile(const char *path,CompatDigest &hash,CompatSource &source) {
    // Follow FileSystem::openFile's normal precedence, recording which source
    // actually opened successfully instead of assuming existence implies use.
    File *f=TheLocalFileSystem?TheLocalFileSystem->openFile(path,File::READ|File::BINARY):nullptr;
    if(f){source.label="loose file";source.local=compatFullPath(path);}
    else if(TheArchiveFileSystem){
        f=TheArchiveFileSystem->openFile(path,0,0);
        if(f){
            AsciiString archive=TheArchiveFileSystem->getArchivePathForFile(AsciiString(path));
            source.label=compatSourceLabel(archive.str());
            source.local=archive.isEmpty()?"archive (unknown path)":compatFullPath(archive.str());
        }
    }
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
static bool compatMakePathKey(char *key, size_t size, const char *path) {
    if(!key || !size || !path) return false;
    const char *pairEnd=path;
    const auto separator=[](char c){return c=='\\'||c=='/';};
    if(separator(path[0]) && separator(path[1])) pairEnd=path+2;
    size_t n=0;
    while(*path){
        unsigned char c=(unsigned char)*path++;
        if(separator((char)c)) c='\\';
        else if(c>='A' && c<='Z') c=(unsigned char)(c+('a'-'A'));
        if(n>=size-1){key[0]=0;return false;}
        key[n++]=(char)c;
        if(c=='\\') while(path>pairEnd && separator(*path)) ++path;
    }
    key[n]=0;return true;
}

static bool compatAddDir(CompatManifest &m,CompatSources &sources,const AsciiString &dir,const char *pattern,const char *prefix=nullptr) {
    FilenameList list;
    TheFileSystem->getFileListInDirectory(dir,pattern,list,TRUE);
    for(const auto &file:list){
        char key[1024]={};if(!compatMakePathKey(key,sizeof(key),file.str()))return false;
        std::string name=key;
        if(prefix){
            size_t pos=name.find_last_of("\\/");name=std::string(prefix)+(pos==std::string::npos?name:name.substr(pos+1));
        }
        if(!compatPath(name)||m.size()>=8192)return false;
        if(!compatVirtualFile(file.str(),m[name],sources[name]))return false;
    }
    return true;
}
static std::string compatCanonicalManifest(const CompatManifest &m) {
    static const char hex[]="0123456789abcdef";
    std::string bytes;
    for(const auto &entry:m){
        for(unsigned char c:entry.second){bytes+=hex[c>>4];bytes+=hex[c&15];}
        bytes+='\t';bytes+=entry.first;bytes+='\n';
    }
    return bytes;
}
static bool compatBuildManifest(const AsciiString &map,CompatManifest &m,CompatSources &sources,std::string &bytes,CompatDigest &root) {
    if(!TheFileSystem||map.isEmpty())return false;
    if(!compatDiskExe(m["@executable"]) ||
       !compatDigest(&TheGlobalData->m_iniCRC,sizeof(TheGlobalData->m_iniCRC),m["@loaded-ini-crc"])) return false;
    unsigned version=COMPAT_VERSION;
    if(!compatDigest(&version,sizeof(version),m["@compatibility-protocol"]))return false;
    if(!compatAddDir(m,sources,"Data\\INI\\","*.ini") || !compatAddDir(m,sources,"Data\\Scripts\\","*") ||
       !compatAddDir(m,sources,"Data\\AI\\","*"))return false;
    if(!compatVirtualFile(map.str(),m["@selected-map"],sources["@selected-map"]))return false;
    sources["@executable"].label="executable";
    char exe[32768]={}; if(GetModuleFileNameA(nullptr,exe,sizeof(exe)))sources["@executable"].local=exe;
    sources["@loaded-ini-crc"].label="loaded rules checksum";
    sources["@compatibility-protocol"].label="compatibility protocol";
    // Include map-specific rule/script overrides; names are relative to the map,
    // not to players' personal installation or Documents paths.
    std::string mapName=map.str(); size_t sep=mapName.find_last_of("\\/");
    if(sep!=std::string::npos){
        AsciiString dir(mapName.substr(0,sep+1).c_str());
        const char *patterns[]={"*.ini","*.scb","*.lua","*.xml"};
        for(auto pattern:patterns)if(!compatAddDir(m,sources,dir,pattern,"@map/"))return false;
    }
    if(m.size()<5)return false;
    // Provenance is diagnostic only: different archives with identical effective
    // file contents are still compatible. Chunks are authenticated as before.
    const std::string canonical=compatCanonicalManifest(m);
    if(canonical.size()>COMPAT_LIMIT)return false;
    bytes.clear(); size_t pos=0;
    for(const auto &entry:m){
        size_t end=canonical.find('\n',pos);
        if(end==std::string::npos)return false;
        bytes.append(canonical,pos,end-pos);pos=end+1;
        const auto source=sources.find(entry.first);
        if(source==sources.end()||!compatValidSource(source->second.label))return false;
        bytes+='\t';bytes+=source->second.label;bytes+='\n';
        if(bytes.size()>COMPAT_LIMIT)return false;
    }
    // Local-only index gives users the full archive/loose filename. Do not
    // transmit directory names or usernames to other players.
    AsciiString index=TheGlobalData->getPath_UserData();index.concat("private-compatibility-sources.txt");
    if(FILE *f=fopen(index.str(),"w")){
        fprintf(f,"Effective game file sources (latest compatibility check)\n");
        for(const auto &entry:sources)fprintf(f,"%s | %s | %s\n",entry.first.c_str(),entry.second.label.c_str(),entry.second.local.c_str());
        fclose(f);
    }
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_COMPAT_LOBBY",nullptr,0)){
        AsciiString path=TheGlobalData->getPath_UserData();path.concat("compat-test-manifest.txt");
        FILE *f=fopen(path.str(),"wb");if(f){fwrite(canonical.data(),1,canonical.size(),f);fclose(f);}
    }
    return compatDigest(canonical.data(),(unsigned)canonical.size(),root);
}
static int compatHex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;}
static bool compatParseManifest(const std::string &bytes,CompatManifest &m,CompatSources &sources) {
    if(bytes.empty()||bytes.size()>COMPAT_LIMIT)return false;
    size_t start=0;
    while(start<bytes.size()){
        size_t end=bytes.find('\n',start);if(end==std::string::npos||end-start<66||bytes[start+64]!='\t')return false;
        size_t sep=bytes.find('\t',start+65);
        if(sep==std::string::npos||sep>=end)return false;
        std::string name=bytes.substr(start+65,sep-start-65);
        std::string source=bytes.substr(sep+1,end-sep-1);
        if(!compatPath(name)||!compatValidSource(source)||m.count(name)||m.size()>=8192)return false;
        sources[name].label=source;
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
    CompatManifest manifest;CompatSources sources;std::string body;CompatDigest root={};
    CompatPeer peers[MAX_SLOTS];DWORD started=0,completed=0,lastSend=0;
    int status=0; // 0 idle, 1 checking, 2 pass, 3 fail
};
struct CompatGuest {
    LANGameInfo *game=nullptr;unsigned hostIP=0;AsciiString map;unsigned char nonce[16]={};
    std::string body;CompatDigest root={};bool ready=false;
};
static CompatHost compatHost;
static CompatGuest compatGuest;
struct LobbySession {
    LANGameInfo *game=nullptr; UnicodeString name;
    unsigned hostIP=0,localIP=0,hostRecoveryEpoch=0; bool enabled=false,preset=false,requested=false,acceptedIntent=false;
    char key[33]={}; unsigned char nonce[16]={},challenge[16]={}; DWORD lastRequest=0;
};
static LobbySession lobbySession;
static bool lobbyMatches() {
    auto game=TheLAN?TheLAN->GetMyGame():nullptr;
    return game && game==lobbySession.game && !game->isGameInProgress() &&
        game->getIP(0)==lobbySession.hostIP &&
        TheLAN->GetLocalIP()==lobbySession.localIP;
}
static bool validLobbyKey(const char *key) {
    for(unsigned i=0;i<32;++i) if(compatHex(key[i])<0) return false;
    return key[32]==0;
}
static bool compatToken(char token[33]) {
    if(!lobbyMatches() || !lobbySession.enabled || !validLobbyKey(lobbySession.key)) return false;
    memcpy(token,lobbySession.key,33);return true;
}
static bool localGuestAccepted() {
    if(!lobbyMatches() || TheLAN->AmIHost())return false;
    int i=lobbySession.game->getLocalSlotNum();
    auto slot=i>0&&i<MAX_SLOTS?lobbySession.game->getSlot(i):nullptr;
    return slot && slot->isHuman() && slot->isAccepted();
}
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
    CompatDigest root;CompatManifest remote;CompatSources remoteSources;
    if(!compatParseManifest(p.body,remote,remoteSources)){
        p.status=4;compatSlotReport(slot,"manifest invalid or incomplete");return;
    }
    std::string canonical=compatCanonicalManifest(remote);
    if(!compatDigest(canonical.data(),(unsigned)canonical.size(),root)||root!=p.root){
        p.status=4;compatSlotReport(slot,"manifest invalid or incomplete");return;
    }
    unsigned differences=0;
    // Concrete paths first, then aggregate metadata.
    std::vector<std::string> reasons;
    std::map<std::string,std::string> origins;
    auto add=[&](const std::string &name,const char *why){
        ++differences;
        const auto host=compatHost.sources.find(name), guest=remoteSources.find(name);
        const std::string hostLabel=host==compatHost.sources.end()?"not present":host->second.label;
        const std::string guestLabel=guest==remoteSources.end()?"not present":guest->second.label;
        const std::string reason=name+" ("+why+")";
        reasons.push_back(reason);
        origins[reason]="Source: host "+hostLabel+"; guest "+guestLabel;
        // Full local host path belongs in the private report, not lobby chat.
        AsciiString player;player.translate(compatHost.game->getSlot(slot)->getName());
        std::string detail="PROBLEM FILE: "+name+" ("+why+") | player: "+player.str()+" | host: "+hostLabel;
        if(host!=compatHost.sources.end()&&!host->second.local.empty())detail+=" ["+host->second.local+"]";
        detail+=" | guest: "+guestLabel;
        compatLog(detail.c_str());
    };
    for(const auto &entry:compatHost.manifest){
        auto it=remote.find(entry.first);
        if(it==remote.end())add(entry.first,"missing on guest");
        else if(it->second!=entry.second)add(entry.first,"different content");
    }
    for(const auto &entry:remote)if(!compatHost.manifest.count(entry.first))add(entry.first,"extra on guest");
    std::stable_sort(reasons.begin(),reasons.end(),[](const std::string &a,const std::string &b){return (a[0]=='@')<(b[0]=='@');});
    for(unsigned i=0;i<reasons.size();++i){
        if(i<3){
            compatSlotReport(slot,reasons[i].c_str());
            UnicodeString origin; origin.format(L"%hs",origins[reasons[i]].c_str());
            compatReport(origin);
        }
        // Every difference already has a complete PROBLEM FILE line above.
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
    if(!TheLAN||!compatEndpoint(from)||!compatEndpoint(TheLAN->GetLocalIP()))return;
    auto game=TheLAN->GetMyGame();char token[33]={};
    if(!game||game->isGameInProgress()||!lobbyMatches()||!lobbySession.enabled)return;
    CompatWire w={};memcpy(&w,msg.GameOptions.options,sizeof(w));
    if(w.version!=COMPAT_VERSION)return;
    // A challenge is emitted only while the host is checking an accepted roster.
    // Its nonce binds requests to that attempt; a guest's own nonce correlates replies.
    if(w.kind==COMPAT_KEY_CHALLENGE){
        if(TheLAN->AmIHost()||lobbySession.preset||!lobbySession.acceptedIntent||
           from!=lobbySession.hostIP||w.offset||w.total||w.count)return;
        unsigned char empty[16]={};if(!memcmp(w.nonce,empty,16))return;
        if(memcmp(w.nonce,lobbySession.challenge,16)){
            memcpy(lobbySession.challenge,w.nonce,16);
            memset(lobbySession.key,0,33);compatGuest=CompatGuest();
            lobbySession.lastRequest=0;lobbySession.requested=false;
        }
        if(validLobbyKey(lobbySession.key))return;
        if(lobbySession.lastRequest&&GetTickCount()-lobbySession.lastRequest<500)return;
        if(!lobbySession.requested){
            if(BCryptGenRandom(nullptr,lobbySession.nonce,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)return;
            lobbySession.requested=true;
            if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY",nullptr,0))compatLog("AUTO_KEY_REQUEST_SENT");
        }
        lobbySession.lastRequest=GetTickCount();
        CompatWire r={};r.version=COMPAT_VERSION;r.kind=COMPAT_KEY_REQUEST;r.count=16;
        memcpy(r.nonce,lobbySession.nonce,16);memcpy(r.data,lobbySession.challenge,16);
        LANMessage out={};out.messageType=LANMessage::MSG_PRIVATE_COMPAT;
        memcpy(out.GameOptions.options,&r,sizeof(r));send(out,from);return;
    }
    // A key request alone conveys no authority: it must come from a unique,
    // accepted guest in the current verified roster during preflight.
    if(w.kind==COMPAT_KEY_REQUEST){
        if(!TheLAN->AmIHost()||lobbySession.preset||compatHost.status!=1||
           !compatRosterValid()||!compatToken(token)||w.offset||w.total||w.count!=16||
           memcmp(w.data,compatHost.nonce,16))return;
        bool accepted=false;
        for(int i=1;i<MAX_SLOTS;++i)if(compatHost.peers[i].ip==from && from)accepted=true;
        unsigned char empty[16]={};
        if(!accepted||!memcmp(w.nonce,empty,16))return;
        CompatWire r={};r.kind=COMPAT_KEY_RESPONSE;r.count=48;
        memcpy(r.nonce,w.nonce,16);memcpy(r.data,token,32);memcpy(r.data+32,compatHost.nonce,16);
        if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY",nullptr,0))compatLog("AUTO_KEY_RESPONSE_SENT");
        compatSend(r,from,token,send);return;
    }
    if(w.kind==COMPAT_KEY_RESPONSE){
        if(TheLAN->AmIHost()||lobbySession.preset||!lobbySession.acceptedIntent||
           !lobbySession.requested||from!=lobbySession.hostIP||
           memcmp(w.nonce,lobbySession.nonce,16)||w.offset||w.total||w.count!=48||
           memcmp(w.data+32,lobbySession.challenge,16))return;
        char newKey[33]={};memcpy(newKey,w.data,32);
        if(!validLobbyKey(newKey)||!compatVerify(w,newKey))return;
        if(memcmp(lobbySession.key,newKey,33)){
            memcpy(lobbySession.key,newKey,33);compatGuest=CompatGuest();
            compatLog("AUTO_KEY_ESTABLISHED");
        }
        lobbySession.requested=false;return;
    }
    if(!compatToken(token)||!compatVerify(w,token))return;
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
                memcpy(compatGuest.nonce,w.nonce,16);CompatManifest m;CompatSources sources;
                compatGuest.ready=compatBuildManifest(compatGuest.map,m,sources,compatGuest.body,compatGuest.root);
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
        if(compatHost.status)compatHost=CompatHost();if(compatGuest.game)compatGuest=CompatGuest();
        lobbySession=LobbySession();return;
    }
    if(compatHost.status!=1)return;
    if(GetTickCount()-compatHost.lastSend<200)return;
    compatHost.lastSend=GetTickCount();
    if(!compatRosterValid()){compatHost.status=3;compatReport(UnicodeString(L"Compatibility check cancelled: lobby, map or re-sync setting changed."));return;}
    bool pending=false,failed=false;
    for(int i=1;i<MAX_SLOTS;++i){
        auto &p=compatHost.peers[i];if(!p.ip)continue;
        if(p.status<2){
            if(GetTickCount()-compatHost.started>(p.status==0?30000:90000)){p.status=4;compatSlotReport(i,"no verified response: enable re-sync, check patch and connection");failed=true;continue;}
            pending=true;CompatWire w={};memcpy(w.nonce,compatHost.nonce,16);
            if(p.status==0){
                if(!lobbySession.preset){
                    CompatWire c={};c.version=COMPAT_VERSION;c.kind=COMPAT_KEY_CHALLENGE;
                    memcpy(c.nonce,compatHost.nonce,16);
                    LANMessage out={};out.messageType=LANMessage::MSG_PRIVATE_COMPAT;
                    memcpy(out.GameOptions.options,&c,sizeof(c));send(out,p.ip);
                }
                w.kind=COMPAT_ROOT;
            }else{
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

static bool privateNewLobbyEpoch(unsigned &epoch);
// Fresh menu: never carry a previous match's active key into a new lobby.
bool privateLanLobbyBegin() {
    if(lobbyMatches())return lobbySession.enabled;
    char preset[33]={};
    const bool testPreset=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_COMPAT_LOBBY",nullptr,0) &&
        !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY",nullptr,0) &&
        GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",preset,33)==32 && validLobbyKey(preset);
    lobbySession=LobbySession();compatHost=CompatHost();compatGuest=CompatGuest();
    auto game=TheLAN?TheLAN->GetMyGame():nullptr;
    if(!game||game->isGameInProgress())return false;
    if(!applyPrivateLanSessionCode(nullptr))return false;
    lobbySession.game=game;lobbySession.name=game->getName();lobbySession.hostIP=game->getIP(0);
    lobbySession.localIP=TheLAN->GetLocalIP();
    if(testPreset){
        if(TheLAN->AmIHost() && !privateNewLobbyEpoch(lobbySession.hostRecoveryEpoch))return false;
        lobbySession.enabled=lobbySession.preset=true;memcpy(lobbySession.key,preset,33);
    }
    return lobbySession.enabled;
}
bool privateLanLobbyOptedIn(){return lobbyMatches()&&lobbySession.enabled;}
static constexpr unsigned PRIVATE_RECOVERY_CONSENT_MAGIC=0x52534341u;
static bool privateNewLobbyEpoch(unsigned &epoch){
    do {
        if(BCryptGenRandom(nullptr,reinterpret_cast<PUCHAR>(&epoch),sizeof(epoch),BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)return false;
    }while(!epoch);
    return true;
}
bool privateLanLobbyHostRequiresOptIn(){
    return lobbyMatches() && lobbySession.hostRecoveryEpoch!=0;
}
bool privateLanLobbyCanAccept(){
    return !privateLanLobbyHostRequiresOptIn() || privateLanLobbyOptedIn() || TheLAN->AmIHost();
}
static void privateLanLobbyWriteRequirement(LANMessage &msg){
    if(!TheLAN || !TheLAN->AmIHost())return;
    msg.GameOptions.privateRecoveryMagic=PRIVATE_RECOVERY_CONSENT_MAGIC;
    msg.GameOptions.privateRecoveryEpoch=privateLanLobbyOptedIn()?lobbySession.hostRecoveryEpoch:0;
}
static void privateLanLobbyReadRequirement(const LANMessage &msg,unsigned from){
    if(!TheLAN || TheLAN->AmIHost() || !TheLAN->GetMyGame() ||
       from!=TheLAN->GetMyGame()->getIP(0) || msg.GameOptions.privateRecoveryMagic!=PRIVATE_RECOVERY_CONSENT_MAGIC)return;
    privateLanLobbyBegin();
    if(!lobbyMatches())return;
    const unsigned epoch=msg.GameOptions.privateRecoveryEpoch;
    if(epoch==lobbySession.hostRecoveryEpoch)return;
    lobbySession.hostRecoveryEpoch=epoch;
    // Host reset acceptance when changing its requirement. A guest must be able
    // to change consent and accept again, even if the prior click was in flight.
    lobbySession.acceptedIntent=false;
    compatGuest=CompatGuest();
    if(epoch && !lobbySession.enabled)
        compatReport(UnicodeString(L"Host requires re-sync. Tick Re-sync on mismatch before Accept."));
}
static void privateLanLobbyWriteAccept(LANMessage &msg){
    if(privateLanLobbyOptedIn() && privateLanLobbyHostRequiresOptIn()){
        msg.Accept.privateRecoveryMagic=PRIVATE_RECOVERY_CONSENT_MAGIC;
        msg.Accept.privateRecoveryEpoch=lobbySession.hostRecoveryEpoch;
    }
}
bool privateLanLobbyVerifyGuestAccept(const LANMessage &msg,unsigned from){
    if(!TheLAN || !TheLAN->AmIHost() || !privateLanLobbyOptedIn() || from==TheLAN->GetLocalIP() || !msg.Accept.isAccepted)return true;
    return privateLanLobbyHostRequiresOptIn() &&
           msg.Accept.privateRecoveryMagic==PRIVATE_RECOVERY_CONSENT_MAGIC &&
           msg.Accept.privateRecoveryEpoch==lobbySession.hostRecoveryEpoch;
}
bool privateLanLobbySetOptIn(bool enabled) {
    privateLanLobbyBegin();
    // Once a guest sends Accept, its recovery consent must stay stable until
    // it leaves/rejoins. The local GameSlot accepted flag can lag the host.
    if(!lobbyMatches()||localGuestAccepted()||
       (!TheLAN->AmIHost()&&lobbySession.acceptedIntent))return false;
    if(enabled==lobbySession.enabled)return true;
    unsigned newEpoch=0;
    if(TheLAN->AmIHost() && enabled && !privateNewLobbyEpoch(newEpoch))return false;
    compatHost=CompatHost();compatGuest=CompatGuest();
    memset(lobbySession.key,0,33);memset(lobbySession.nonce,0,16);memset(lobbySession.challenge,0,16);
    lobbySession.acceptedIntent=false;
    lobbySession.requested=false;lobbySession.lastRequest=0;lobbySession.preset=false;
    lobbySession.enabled=false;
    if(enabled){
        if(!compatEndpoint(lobbySession.localIP)||!compatEndpoint(lobbySession.hostIP))return false;
        lobbySession.enabled=true;compatLog("AUTO_KEY_OPT_IN");
    }
    if(TheLAN->AmIHost())lobbySession.hostRecoveryEpoch=newEpoch;
    return true;
}

void privateLanLobbyRecordAccept(){
    if(lobbyMatches()&&!TheLAN->AmIHost()&&!lobbySession.acceptedIntent){
        lobbySession.acceptedIntent=true;
        if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY",nullptr,0))compatLog("AUTO_KEY_ACCEPT_INTENT");
    }
}

// First Start initiates verification; second Start begins the verified match.
bool privateLanLobbyStartCheck() {
    if(lobbySession.enabled && !lobbyMatches())return false;
    privateLanLobbyBegin();
    if(!privateLanLobbyOptedIn())return true;
    if(compatHost.status==2 && compatRosterValid() && GetTickCount()-compatHost.completed<60000)return true;
    if(compatHost.status==1 && compatRosterValid())return false;
    compatHost=CompatHost();
    if(!TheLAN||!TheLAN->AmIHost()||!TheLAN->GetMyGame())return false;
    // Rotate on every new preflight, including a roster/map change or retry.
    // A guest removed during preflight cannot retain the next attempt's key.
    if(!lobbySession.preset){
        memset(lobbySession.key,0,33);
        if(!generatePrivateLanSessionCode(lobbySession.key)){
            compatReport(UnicodeString(L"Compatibility check failed: could not generate re-sync key."));
            return false;
        }
        compatLog("AUTO_KEY_GENERATED");
    }
    char token[33]={};if(!compatToken(token))return false;
    compatHost.game=TheLAN->GetMyGame();compatHost.map=compatHost.game->getMap();compatHost.name=compatHost.game->getName();
    memcpy(compatHost.token,token,33);
    for(int i=1;i<MAX_SLOTS;++i){
        auto slot=compatHost.game->getSlot(i);if(!slot||!slot->isHuman())continue;
        unsigned ip=slot->getIP();if(!compatEndpoint(ip)||ip==TheLAN->GetLocalIP()||!slot->isAccepted()){
            compatSlotReport(i,"not ready or missing a unique IPv4 endpoint");compatHost.status=3;return false;
        }
        for(int j=1;j<i;++j)if(compatHost.peers[j].ip==ip){compatSlotReport(i,"duplicate LAN address");compatHost.status=3;return false;}
        compatHost.peers[i].ip=ip;
    }
    compatReport(UnicodeString(L"Checking executable, effective game rules, scripts and selected map..."));
    if(!compatBuildManifest(compatHost.map,compatHost.manifest,compatHost.sources,compatHost.body,compatHost.root) ||
       BCryptGenRandom(nullptr,compatHost.nonce,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0){
        compatHost.status=3;compatReport(UnicodeString(L"Compatibility check failed: host could not hash game files or map."));return false;
    }
    char line[128];snprintf(line,sizeof(line),"HOST_MANIFEST files=%u bytes=%u",(unsigned)compatHost.manifest.size(),(unsigned)compatHost.body.size());compatLog(line);
    compatHost.status=1;compatHost.started=GetTickCount();return false;
}
bool privateLanLobbyFinalCheck() {
    if(!lobbySession.enabled)return true;
    return privateLanLobbyOptedIn() && compatHost.status==2 && compatRosterValid() && GetTickCount()-compatHost.completed<60000;
}
// Only commit a key to the live recovery engine at the authenticated game start.
bool privateLanPrepareStartMessage(LANMessage &msg) {
    memset(msg.GameOptions.options,0,sizeof(msg.GameOptions.options));
    if(!lobbySession.enabled)return applyPrivateLanSessionCode(nullptr);
    char token[33]={};
    if(!privateLanLobbyFinalCheck()||!compatToken(token))return false;
    CompatWire w={};w.version=COMPAT_VERSION;w.kind=COMPAT_START;w.offset=COMPAT_START_MAGIC;
    memcpy(w.nonce,compatHost.nonce,16);
    if(!compatSign(w,token)||!applyPrivateLanSessionCode(token))return false;
    memcpy(msg.GameOptions.options,&w,sizeof(w));compatLog("AUTO_KEY_START_COMMITTED");return true;
}
bool privateLanAcceptStartMessage(const LANMessage &msg,unsigned from) {
    CompatWire w={};memcpy(&w,msg.GameOptions.options,sizeof(w));
    if(w.kind!=COMPAT_START||w.offset!=COMPAT_START_MAGIC)return applyPrivateLanSessionCode(nullptr);
    char token[33]={};
    if(w.version!=COMPAT_VERSION||!compatEndpoint(from)||(!lobbySession.preset&&!lobbySession.acceptedIntent)||
       !compatToken(token)||from!=lobbySession.hostIP||!compatGuest.ready||
       compatGuest.game!=lobbySession.game||compatGuest.hostIP!=from||
       compatGuest.map!=lobbySession.game->getMap()||memcmp(w.nonce,compatGuest.nonce,16)||
       !compatVerify(w,token)||!applyPrivateLanSessionCode(token)){
        compatLog("AUTO_KEY_START_REJECTED");
        TheLAN->OnChat(UnicodeString(L"SYSTEM"),TheLAN->GetLocalIP(),
            UnicodeString(L"Re-sync start rejected: lobby verification or session key missing."),LANAPIInterface::LANCHAT_SYSTEM);
        return false;
    }
    compatLog("AUTO_KEY_START_AUTHENTICATED");return true;
}
int privateLanLobbyCompatibilityStatus(){return compatHost.status;}
void privateLanLobbyCompatibilityReset(){compatHost=CompatHost();compatGuest=CompatGuest();lobbySession=LobbySession();}

void privateLanLogLobbyReport(const UnicodeString &message,UnsignedInt senderIP) {
    if(!TheLAN || TheLAN->AmIHost() || !TheLAN->GetMyGame() || senderIP!=TheLAN->GetMyGame()->getIP(0))return;
    AsciiString text;text.translate(message);const char *line=text.str();
    if(!strncmp(line,"Source:",7)||!strncmp(line,"Compatibility:",14)||!strncmp(line,"Compatibility failed",20)||
       !strncmp(line,"All players compatible",22)||!strncmp(line,"Checking executable",19)||
       !strncmp(line,"Compatibility check",19))compatLog(line);
}
