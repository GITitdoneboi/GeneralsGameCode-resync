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
#include <wincrypt.h>
#pragma comment(lib,"crypt32.lib")
#include "GameNetwork/PrivateLanAddress.h"
#include <array>
#include <map>
#include <string>
#include <vector>
#include <memory>
#include <atomic>
#include <thread>

extern bool generatePrivateLanSessionCode(char code[33]);
extern bool applyPrivateLanSessionCode(const char *code);

namespace {
using CompatDigest=std::array<unsigned char,32>;
using CompatManifest=std::map<std::string,CompatDigest>;
struct CompatSource { std::string label, local; };
using CompatSources=std::map<std::string,CompatSource>;
constexpr unsigned COMPAT_VERSION=7, COMPAT_LIMIT=1024*1024, COMPAT_WINDOW=4;
constexpr unsigned COMPAT_ROOT=1, COMPAT_ROOT_REPLY=2, COMPAT_CHUNKS=3, COMPAT_CHUNK_REPLY=4, COMPAT_ERROR=5;
constexpr unsigned COMPAT_KEY_REQUEST=6, COMPAT_KEY_RESPONSE=7, COMPAT_START=8, COMPAT_KEY_CHALLENGE=9, COMPAT_CHECKPOINT_OFFER=10, COMPAT_START_MAGIC=0x4c414e32u;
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
#include "PrivateLanIdentity.inc"
static_assert(IDENTITY_PROOF_BYTES<=COMPAT_CHUNK,"identity proof too large");
struct CompatMatchBinding {
    CompatDigest rules={},setup={};
    unsigned roster=0;
    int seed=0;
    bool valid=false,resume=false,resumeStart=false;
    std::string resumePath;
    unsigned resumeState[6]={};
    CompatDigest resumeSave={},resumeMeta={};
    IdentityReceipt identity;bool identityBound=false;
};
#include "PrivateLanCheckpointTransfer.inc"
static bool compatSetupDigest(const LANGameInfo *game,CompatDigest &out,unsigned &roster);
static bool compatBuildRulesManifest(const AsciiString &map,CompatManifest &m,CompatSources &sources,CompatDigest &rules);
#include "PrivateLanReconnect.inc"
static CompatMatchBinding activeMatchBinding;static unsigned privateResumeGeneration=0;
static std::string compatDigestHex(const CompatDigest &digest) {
    static const char hex[]="0123456789abcdef";
    std::string result;result.reserve(64);
    for(unsigned char c:digest){result+=hex[c>>4];result+=hex[c&15];}
    return result;
}
// IPs, transient acceptance state, title and new seed are deliberately not
// included. The checkpoint itself carries the authoritative RNG state.
static bool compatSetupDigest(const LANGameInfo *game,CompatDigest &out,unsigned &roster) {
    if(!game)return false;
    CompatHash h;
    // Setup v2 hashes gameplay choices, not display names. In full LAN rooms
    // legacy options packets truncate UTF-8 names; the host retains the full
    // names. Human membership is separately authenticated by slot identities.
    const unsigned options[]={3u,(unsigned)game->getStartingCash().countMoney(),
        (unsigned)game->getSuperweaponRestriction(),(unsigned)game->getCameraHeight(),
        (unsigned)game->oldFactionsOnly(),(unsigned)game->getSalvageFogOfWar()};
    if(!h.add(options,sizeof(options)))return false;
    if(game->getSalvageSoloMode()){
        const unsigned soloMode=1u;
        if(!h.add(&soloMode,sizeof(soloMode)))return false;
    }
    roster=0;
    for(int i=0;i<MAX_SLOTS;++i){
        const auto slot=game->getConstSlot(i);
        if(!slot)return false;
        const bool occupied=slot->isOccupied();
        const unsigned fields[]={(unsigned)i,occupied?(unsigned)slot->getState():0xffffffffu,
            occupied?(unsigned)slot->getPlayerTemplate():0u,occupied?(unsigned)slot->getTeamNumber():0u,
            occupied?(unsigned)slot->getColor():0u,occupied?(unsigned)slot->getStartPos():0u};
        if(slot->isHuman())roster|=1u<<i;
        if(!h.add(fields,sizeof(fields)))return false;
    }
    return roster && h.finish(out);
}
static bool compatResumeFileHash(const std::string &path,CompatDigest &digest,unsigned &bytes) {
    FILE *f=fopen(path.c_str(),"rb");if(!f)return false;
    CompatHash h;unsigned char buf[32768];size_t n;bytes=0;bool ok=true;
    while((n=fread(buf,1,sizeof(buf),f))!=0){
        if(n>64u*1024u*1024u-bytes || !h.add(buf,(unsigned)n)){ok=false;break;}
        bytes+=(unsigned)n;
    }
    ok=ok && bytes>=16 && !ferror(f);fclose(f);
    return ok && h.finish(digest);
}
static void compatLog(const char *line);
static bool compatResumeReject(const char *reason) {
    std::string line="RESUME_PREFLIGHT_REJECTED ";line+=reason;compatLog(line.c_str());return false;
}
// Isolated real-lobby regression only: production selection and per-player
// identity proofs are not yet implemented. Never load a save from preflight.
static bool compatAddResumeSelection(CompatManifest &m,CompatSources &sources,CompatMatchBinding &binding) {
    char path[32768]={};
    const std::string selected=!checkpointSelectedPath.empty()?checkpointSelectedPath:checkpointReceivedPath;
    const DWORD length=selected.empty()?GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LOBBY_RESUME_FILE",path,sizeof(path)):(DWORD)selected.size();
    if(!selected.empty() && length<sizeof(path))memcpy(path,selected.c_str(),length+1);
    if(!length)return true;
    binding.resume=true;
    if(length>=sizeof(path) || (selected.empty() && (!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_COMPAT_LOBBY",nullptr,0) ||
        !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0))))
        return compatResumeReject("invalid isolated test selection");
    const std::string metaPath=std::string(path)+".txt";
    FILE *file=fopen(metaPath.c_str(),"rb");
    if(!file)return compatResumeReject("checkpoint sidecar missing");
    char raw[2048]={};
    const size_t n=fread(raw,1,sizeof(raw),file);
    const bool readOK=n>0 && n<sizeof(raw) && feof(file) && !ferror(file);
    fclose(file);
    if(!readOK || memchr(raw,0,n))return compatResumeReject("checkpoint sidecar invalid");
    std::string parsed;parsed.reserve(n);
    for(size_t i=0;i<n;++i)if(raw[i]!='\r')parsed+=raw[i];
    unsigned frame=0,crc=0,rng=0,counter=0,roster=0,bytes=0;
    char digestHex[65]={},rulesHex[65]={},setupHex[65]={},matchHex[33]={},rosterHex[65]={};
    int consumed=0,seed=0;
    const int fields=sscanf(parsed.c_str(),
        "type=LOCAL_PEER_CHECKPOINT_ONLY\nframe=%u\ncrc=%x\nrng=%x\nobject_counter=%u\nroster_mask=%x\nbytes=%u\nsha256=%64[0-9a-f]\nrules_sha256=%64[0-9a-f]\nsetup_sha256=%64[0-9a-f]\nseed=%d\nmatch_id=%32[0-9a-f]\nidentity_roster_sha256=%64[0-9a-f]\n%n",
        &frame,&crc,&rng,&counter,&roster,&bytes,digestHex,rulesHex,setupHex,&seed,matchHex,rosterHex,&consumed);
    if(fields!=12 || consumed!=(int)parsed.size() || frame<=1 || frame>=0x7fff0000u ||
        !counter || !bytes || bytes>64u*1024u*1024u || strlen(digestHex)!=64 ||
        strlen(rulesHex)!=64 || strlen(setupHex)!=64)
        return compatResumeReject("checkpoint metadata incomplete or invalid");
    if(compatDigestHex(binding.rules)!=rulesHex)return compatResumeReject("original executable, game rules or map differ");
    if(binding.roster!=roster || compatDigestHex(binding.setup)!=setupHex)
        return compatResumeReject("original player slots or gameplay options differ");
    CompatDigest save={},meta={};unsigned actualBytes=0;
    if(!compatResumeFileHash(path,save,actualBytes) || actualBytes!=bytes || compatDigestHex(save)!=digestHex)
        return compatResumeReject("checkpoint size or SHA-256 differs");
    if(!compatDigest(raw,(unsigned)n,meta))return compatResumeReject("checkpoint sidecar hash failed");
    IdentityMatch original={};CompatDigest rosterDigest={};
    IdentityKey localKey;
    if(!identityHexRead(matchHex,original.data(),(unsigned)original.size()) ||
        !identityHexRead(rosterHex,rosterDigest.data(),32) ||
        !identityReadReceipt(original,binding.identity) || !localKey.open())
        return compatResumeReject("original match identity receipt/key missing");
    const int localSlot=TheLAN->GetMyGame()->getLocalSlotNum();
    const auto &receipt=binding.identity;
    if(localSlot<0 || localSlot>=MAX_SLOTS || receipt.slot!=(unsigned)localSlot ||
        receipt.mask!=roster || receipt.rules!=binding.rules || receipt.setup!=binding.setup ||
        receipt.roster!=rosterDigest || receipt.members[localSlot]!=localKey.digest ||
        (localSlot==0 && receipt.host!=localKey.digest))
        return compatResumeReject("original player identity or match receipt differs");
    if(localSlot==0){
        CompatDigest check={};
        if(!compatDigest(receipt.members,sizeof(receipt.members),check) || check!=receipt.roster)
            return compatResumeReject("original host identity roster invalid");
    }
    binding.identityBound=true;
    binding.resumeStart=!selected.empty() || (GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LOBBY_RESUME_START",nullptr,0) &&
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_GUI_PLAY",nullptr,0));
    binding.resumePath=compatFullPath(path);binding.seed=seed;
    const unsigned state[6]={frame,crc,rng,counter,roster,bytes};
    memcpy(binding.resumeState,state,sizeof(state));binding.resumeSave=save;binding.resumeMeta=meta;
    const unsigned loadMode=binding.resumeStart?1u:0u;
    if(!compatDigest(&loadMode,sizeof(loadMode),m["@resume-mode"]))return false;
    sources["@resume-mode"].label="checkpoint resume test mode";
    m["@resume-checkpoint"]=save;m["@resume-metadata"]=meta;
    sources["@resume-checkpoint"]={"local checkpoint",compatFullPath(path)};
    sources["@resume-metadata"]={"local checkpoint metadata",compatFullPath(metaPath.c_str())};
    compatLog("RESUME_PREFLIGHT_LOCAL_PASS");
    return true;
}
static bool compatBuildRulesManifest(const AsciiString &map,CompatManifest &m,CompatSources &sources,CompatDigest &rules) {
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
    const std::string rulesCanonical=compatCanonicalManifest(m);
    return compatDigest(rulesCanonical.data(),(unsigned)rulesCanonical.size(),rules);
}
static bool compatBuildManifest(const AsciiString &map,CompatManifest &m,CompatSources &sources,std::string &bytes,CompatDigest &root,CompatMatchBinding &binding) {
    if(!compatBuildRulesManifest(map,m,sources,binding.rules) ||
        !compatSetupDigest(TheLAN?TheLAN->GetMyGame():nullptr,binding.setup,binding.roster))return false;
    m["@lobby-setup"]=binding.setup;sources["@lobby-setup"].label="occupied slots and gameplay options";
    // Record gameplay fields and diagnostic display names for isolated lobby regressions.
    if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0)){
        const auto game=TheLAN->GetMyGame();
        const std::string path=std::string(TheGlobalData->getPath_UserData().str())+"compat-lobby-setup.txt";
        if(FILE *f=fopen(path.c_str(),"w")){
            fprintf(f,"setup=%s cash=%u superweapons=%u camera=%u oldfactions=%u roster=%X fog=%u\n",
                compatDigestHex(binding.setup).c_str(),(unsigned)game->getStartingCash().countMoney(),
                (unsigned)game->getSuperweaponRestriction(),(unsigned)game->getCameraHeight(),(unsigned)game->oldFactionsOnly(),binding.roster,(unsigned)game->getSalvageFogOfWar());
            for(int i=0;i<MAX_SLOTS;++i){
                const auto slot=game->getConstSlot(i);
                if(slot && slot->isOccupied())fprintf(f,"slot=%d state=%u faction=%d team=%d color=%d start=%d name=%ls\n",i,
                    (unsigned)slot->getState(),(int)slot->getPlayerTemplate(),(int)slot->getTeamNumber(),(int)slot->getColor(),
                    (int)slot->getStartPos(),slot->isHuman()?slot->getName().str():L"");
                else fprintf(f,"slot=%d unoccupied\n",i);
            }
            fclose(f);
        }
    }
    binding.seed=TheLAN->GetMyGame()->getSeed();
    if(!compatAddResumeSelection(m,sources,binding))return false;
    binding.valid=true;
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
    CompatDigest root={},identity={};std::string body;std::vector<unsigned char> chunks;
};
struct CompatHost {
    LANGameInfo *game=nullptr;AsciiString map;UnicodeString name;
    char token[33]={};unsigned char nonce[16]={};
    CompatManifest manifest;CompatSources sources;std::string body;CompatDigest root={};CompatMatchBinding binding;
    unsigned char identityProof[IDENTITY_PROOF_BYTES]={};CompatDigest hostIdentity={};CompatPeer peers[MAX_SLOTS];DWORD started=0,completed=0,lastSend=0;
    int status=0; // 0 idle, 1 checking, 2 pass, 3 fail
};
struct CompatGuest {
    LANGameInfo *game=nullptr;unsigned hostIP=0;AsciiString map;unsigned char nonce[16]={};
    std::string body;CompatDigest root={};CompatMatchBinding binding;bool ready=false;IdentityPublic hostPub={};CompatDigest hostIdentity={},localIdentity={};unsigned char identityProof[IDENTITY_PROOF_BYTES]={};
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
    CompatDigest setup={};unsigned roster=0;
    if(!compatHost.binding.valid || !compatSetupDigest(game,setup,roster) || setup!=compatHost.binding.setup || roster!=compatHost.binding.roster)return false;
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
            checkpointCancelTransfer();memcpy(lobbySession.challenge,w.nonce,16);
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
    if(w.kind==COMPAT_CHECKPOINT_OFFER){
        if(TheLAN->AmIHost() || from!=lobbySession.hostIP || !lobbySession.acceptedIntent ||
            w.count!=CHECKPOINT_OFFER_BYTES || (!lobbySession.preset && memcmp(w.nonce,lobbySession.challenge,16)))return;
        const int localSlot=game->getLocalSlotNum();
        if(localSlot<=0 || !checkpointStartGuestTransfer(w.data,w.nonce,(unsigned)localSlot,lobbySession.localIP,from)){
            CompatWire reply={};reply.kind=COMPAT_ERROR;memcpy(reply.nonce,w.nonce,16);compatSend(reply,from,token,send);
            compatLog("RESUME_TRANSFER_REJECTED original receipt, key or host proof invalid");
        }
        return;
    }
    if(TheLAN->AmIHost()){
        if(compatHost.status!=1||!compatRosterValid()||memcmp(w.nonce,compatHost.nonce,16))return;
        for(int i=1;i<MAX_SLOTS;++i){
            auto &p=compatHost.peers[i];if(!p.ip||p.ip!=from)continue;
            if(w.kind==COMPAT_ERROR && p.status<2){p.status=4;compatSlotReport(i,"could not hash local game files");return;}
            if(w.kind==COMPAT_ROOT_REPLY && p.status==0){
                if(!w.total||w.total>COMPAT_LIMIT || w.count!=IDENTITY_PROOF_BYTES)return;
                IdentityPublic pub={};
                if(!identityCheckProof(COMPAT_ROOT_REPLY,i,w.nonce,w.data,pub,p.identity) ||
                    (compatHost.binding.resume && (!compatHost.binding.identityBound || p.identity!=compatHost.binding.identity.members[i]))){
                    p.status=4;compatSlotReport(i,"original player identity proof rejected");return;
                }
                if(p.identity==compatHost.hostIdentity){p.status=4;compatSlotReport(i,"duplicate player identity");return;}
                for(int j=1;j<MAX_SLOTS;++j)if(j!=i && compatHost.peers[j].status==2 && compatHost.peers[j].identity==p.identity){
                    p.status=4;compatSlotReport(i,"duplicate player identity");return;
                }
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
            if(w.offset==1){
                if(!checkpointGuestTransfer || memcmp(checkpointGuestTransfer->attempt.data(),w.nonce,16))return;
                const int status=checkpointGuestTransfer->status.load();
                if(status<0){
                    CompatWire reply={};reply.kind=COMPAT_ERROR;memcpy(reply.nonce,w.nonce,16);compatSend(reply,from,token,send);
                    compatLog("RESUME_TRANSFER_REJECTED file transfer or digest failed");return;
                }
                if(!status)return;
                if(checkpointReceivedPath.empty()){
                    checkpointReceivedPath=checkpointGuestTransfer->path;
                    compatLog("RESUME_TRANSFER_RECEIVED");
                }
            }else if(w.offset || !checkpointReceivedPath.empty())return;
            IdentityPublic hostPub={};CompatDigest hostIdentity={};
            if(w.count!=IDENTITY_PROOF_BYTES || !identityCheckProof(COMPAT_ROOT,0,w.nonce,w.data,hostPub,hostIdentity))return;
            if(compatGuest.game!=game||compatGuest.hostIP!=from||compatGuest.map!=game->getMap()||memcmp(w.nonce,compatGuest.nonce,16)){
                compatGuest=CompatGuest();compatGuest.game=game;compatGuest.hostIP=from;compatGuest.map=game->getMap();
                memcpy(compatGuest.nonce,w.nonce,16);CompatManifest m;CompatSources sources;
                compatGuest.ready=compatBuildManifest(compatGuest.map,m,sources,compatGuest.body,compatGuest.root,compatGuest.binding);
                compatGuest.hostPub=hostPub;compatGuest.hostIdentity=hostIdentity;
                if(compatGuest.ready && compatGuest.binding.resume &&
                    (!compatGuest.binding.identityBound || compatGuest.binding.identity.host!=hostIdentity)){
                    compatGuest.ready=false;compatResumeReject("original host identity proof rejected");
                }
                const int localSlot=game->getLocalSlotNum();
                if(compatGuest.ready && (localSlot<=0 || localSlot>=MAX_SLOTS ||
                    !identityMakeProof(COMPAT_ROOT_REPLY,localSlot,w.nonce,compatGuest.root,compatGuest.identityProof,compatGuest.localIdentity)))
                    compatGuest.ready=false;
            }
            CompatWire r={};memcpy(r.nonce,w.nonce,16);
            r.kind=compatGuest.ready?COMPAT_ROOT_REPLY:COMPAT_ERROR;
            r.total=(unsigned)compatGuest.body.size();r.count=IDENTITY_PROOF_BYTES;memcpy(r.data,compatGuest.identityProof,IDENTITY_PROOF_BYTES);compatSend(r,from,token,send);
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
        if(compatHost.status)compatHost=CompatHost();if(compatGuest.game)compatGuest=CompatGuest();checkpointResetSelection();
        lobbySession=LobbySession();return;
    }
    if(compatHost.status!=1)return;
    if(GetTickCount()-compatHost.lastSend<200)return;
    compatHost.lastSend=GetTickCount();
    if(!compatRosterValid()){checkpointCancelTransfer();compatHost.status=3;compatReport(UnicodeString(L"Compatibility check cancelled: lobby, map or re-sync setting changed."));return;}
    bool pending=false,failed=false;
    for(int i=1;i<MAX_SLOTS;++i){
        auto &p=compatHost.peers[i];if(!p.ip)continue;
        if(p.status<2){
            if(GetTickCount()-compatHost.started>(checkpointHostTransfer?180000u:(p.status==0?30000u:90000u))){p.status=4;compatSlotReport(i,"no verified response: enable re-sync, check patch and connection");failed=true;continue;}
            pending=true;CompatWire w={};memcpy(w.nonce,compatHost.nonce,16);
            if(p.status==0){
                if(!lobbySession.preset){
                    CompatWire c={};c.version=COMPAT_VERSION;c.kind=COMPAT_KEY_CHALLENGE;
                    memcpy(c.nonce,compatHost.nonce,16);
                    LANMessage out={};out.messageType=LANMessage::MSG_PRIVATE_COMPAT;
                    memcpy(out.GameOptions.options,&c,sizeof(c));send(out,p.ip);
                }
                if(checkpointHostTransfer){
                    CompatWire offer={};offer.kind=COMPAT_CHECKPOINT_OFFER;offer.count=CHECKPOINT_OFFER_BYTES;
                    memcpy(offer.nonce,compatHost.nonce,16);memcpy(offer.data,checkpointHostTransfer->wire,CHECKPOINT_OFFER_BYTES);
                    compatSend(offer,p.ip,compatHost.token,send);w.offset=1;
                }
                w.kind=COMPAT_ROOT;w.count=IDENTITY_PROOF_BYTES;memcpy(w.data,compatHost.identityProof,IDENTITY_PROOF_BYTES);
            }else{
                w.kind=COMPAT_CHUNKS;w.offset=(unsigned)(std::find(p.chunks.begin(),p.chunks.end(),0)-p.chunks.begin());
                w.count=min(COMPAT_WINDOW,(unsigned)p.chunks.size()-w.offset);
            }
            compatSend(w,p.ip,compatHost.token,send);
        }else if(p.status!=2)failed=true;
    }
    if(!pending){
        compatHost.status=failed?3:2;compatHost.completed=GetTickCount();if(checkpointHostTransfer){checkpointHostTransfer->cancelled=true;checkpointHostTransfer.reset();}
        compatReport(UnicodeString(failed?L"Compatibility failed. Resolve the reported differences and try Start again.":L"All players compatible. Press Start again to begin."));
    }
}

// Results-screen rematch: require the original roster, authenticated match
// receipt and a new epoch. Only a host can prepare/commit a rematch.
enum : unsigned { SCORE_PREPARE=11,SCORE_READY=12,SCORE_GO=13,SCORE_ACK=14 };
struct SalvageScoreRestart {
    unsigned phase=0,roster=0,ready=0,epoch=0;
    DWORD since=0,last=0;
    unsigned char nonce[16]={};
};
static SalvageScoreRestart scoreRestart;
static unsigned scoreEpoch=0;
static bool scoreStarting=false;
static IdentityMatch scoreMatch={};
static bool scoreHasMatch=false;
static LANGameInfo *scoreGame(char token[33],unsigned &roster)
{
    if(!TheLAN || !TheShell || !TheShell->top() ||
       !TheShell->top()->getFilename().endsWithNoCase("ScoreScreen.wnd") ||
       !GetEnvironmentVariableA("GENERALS_SALVAGE_LAN_PREVIEW",nullptr,0) ||
       TheNetwork || TheGameLogic->isInGame())return nullptr;
    auto game=TheLAN->GetMyGame();
    if(!game||!game->isGameInProgress()||!findSalvageBattlefield(game->getMap()))return nullptr;
    roster=0;
    for(int i=0;i<MAX_SLOTS;++i)
    {
        const auto *s=game->getConstSlot(i);
        if(s&&s->isHuman())
        {
            if(s->disconnected() || !s->getIP())return nullptr;
            roster|=1u<<i;
        }
    }
    if(!roster || !(roster&1u))return nullptr;
    if(roster!=1)
    {
        if(!activeMatchBinding.valid||!activeMatchBinding.identityBound||
           activeMatchBinding.roster!=roster||
           GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",token,33)!=32||!validLobbyKey(token))return nullptr;
        if(!scoreHasMatch||scoreMatch!=activeMatchBinding.identity.match)
        {
            scoreHasMatch=true;scoreMatch=activeMatchBinding.identity.match;scoreEpoch=0;scoreRestart=SalvageScoreRestart();
        }
    }
    return game;
}
template<class Send> static void scorePacket(unsigned kind,unsigned ip,const char *token,Send send)
{
    CompatWire w={};w.kind=kind;w.offset=scoreRestart.epoch;w.total=scoreRestart.roster;
    w.count=16;memcpy(w.nonce,scoreRestart.nonce,16);memcpy(w.data,scoreMatch.data(),16);
    compatSend(w,ip,token,send);
}
template<class Send> static bool salvageScoreReceive(const LANMessage &msg,unsigned from,Send send)
{
    CompatWire w={};memcpy(&w,msg.GameOptions.options,sizeof(w));
    if(w.kind<SCORE_PREPARE||w.kind>SCORE_ACK)return false;
    unsigned roster=0;char token[33]={};auto game=scoreGame(token,roster);
    if(!game||roster==1||w.version!=COMPAT_VERSION||w.offset!=scoreEpoch+1||
       w.total!=roster||w.count!=16||memcmp(w.data,scoreMatch.data(),16)||!compatVerify(w,token))return true;
    if(TheLAN->AmIHost())
    {
        if((w.kind!=SCORE_READY&&w.kind!=SCORE_ACK)||memcmp(w.nonce,scoreRestart.nonce,16))return true;
        for(int i=1;i<MAX_SLOTS;++i)
            if((roster&(1u<<i))&&game->getIP(i)==from)
            {
                if(w.kind==SCORE_READY&&scoreRestart.phase==1)scoreRestart.ready|=1u<<i;
                if(w.kind==SCORE_ACK&&scoreRestart.phase==2)scoreRestart.ready|=1u<<i;
            }
    }
    else if(from==game->getIP(0))
    {
        if(w.kind==SCORE_PREPARE && scoreRestart.phase!=4)
        {
            const bool fresh=scoreRestart.phase!=3||memcmp(w.nonce,scoreRestart.nonce,16);
            if(fresh){scoreRestart=SalvageScoreRestart();scoreRestart.phase=3;scoreRestart.roster=roster;
                scoreRestart.epoch=w.offset;memcpy(scoreRestart.nonce,w.nonce,16);}
            scoreRestart.since=GetTickCount();
            scorePacket(SCORE_READY,from,token,send);
        }
        else if(w.kind==SCORE_GO&&(scoreRestart.phase==3||scoreRestart.phase==4)&&!memcmp(w.nonce,scoreRestart.nonce,16))
        {
            if(scoreRestart.phase==3){scoreRestart.phase=4;scoreRestart.since=GetTickCount();}
            scorePacket(SCORE_ACK,from,token,send);
        }
    }
    return true;
}
template<class Send> static void salvageScoreTick(Send send)
{
    if(!scoreRestart.phase)return;
    unsigned roster=0;char token[33]={};auto game=scoreGame(token,roster);
    if(!game||roster!=scoreRestart.roster){scoreRestart=SalvageScoreRestart();return;}
    const DWORD now=GetTickCount();
    if(scoreRestart.phase==1)
    {
        if(scoreRestart.ready==roster)
        {scoreRestart.phase=2;scoreRestart.since=now;scoreRestart.last=0;scoreRestart.ready=1;}
        else if(now-scoreRestart.since>12000)
        {
            scoreRestart=SalvageScoreRestart();
            TheLAN->OnChat(UnicodeString(L"SYSTEM"),TheLAN->GetLocalIP(),
              UnicodeString(L"Restart cancelled: not all players are at the results screen."),LANAPIInterface::LANCHAT_SYSTEM);
            return;
        }
    }
    if(scoreRestart.phase==3 && now-scoreRestart.since>15000){scoreRestart=SalvageScoreRestart();return;}
    if(roster==1 || (scoreRestart.phase!=1&&scoreRestart.phase!=2) || now-scoreRestart.last<200)return;
    scoreRestart.last=now;
    for(int i=1;i<MAX_SLOTS;++i)
        if(roster&(1u<<i))scorePacket(scoreRestart.phase==1?SCORE_PREPARE:SCORE_GO,game->getIP(i),token,send);
}
} // namespace

bool privateSalvageScoreStarting(){return scoreStarting;}
UnsignedShort privateSalvageScorePort(){return scoreStarting?(UnsignedShort)(8100+(scoreEpoch%1000)):8088;}
bool privateSalvageScoreCanRestart()
{
    unsigned roster=0;char token[33]={};
    return scoreGame(token,roster)&&TheLAN->AmIHost()&&!scoreRestart.phase;
}
bool privateSalvageScorePending(){return scoreRestart.phase!=0;}
bool privateRequestSalvageScoreRestart()
{
    unsigned roster=0;char token[33]={};auto game=scoreGame(token,roster);
    if(!game||!TheLAN->AmIHost()||scoreRestart.phase)return false;
    scoreRestart=SalvageScoreRestart();
    if(BCryptGenRandom(nullptr,scoreRestart.nonce,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)return false;
    scoreRestart.roster=roster;scoreRestart.ready=1;scoreRestart.phase=roster==1?2:1;
    scoreRestart.epoch=scoreEpoch+1;scoreRestart.since=GetTickCount();return true;
}
bool privatePollSalvageScoreRestart()
{
    unsigned roster=0;char token[33]={};auto game=scoreGame(token,roster);
    if(!game||(scoreRestart.phase!=2&&scoreRestart.phase!=4)||GetTickCount()-scoreRestart.since<2000)return false;
    if(scoreRestart.phase==2 && scoreRestart.ready!=roster && GetTickCount()-scoreRestart.since<8000)return false;
    scoreEpoch=scoreRestart.epoch;scoreRestart=SalvageScoreRestart();
    scoreStarting=true;
    TheShell->popImmediate();
    game->setInGame();game->setGameInProgress(FALSE);
    for(int i=0;i<MAX_SLOTS;++i)
        if(auto slot=game->getSlot(i))
            if(slot->isHuman()){slot->setPort(privateSalvageScorePort());slot->setLastFrameInGame(0);}
    extern void privateResetSalvageScoreHistory();
    privateResetSalvageScoreHistory();
    TheLAN->OnGameStart();
    scoreStarting=false;
    return true;
}

static bool privateNewLobbyEpoch(unsigned &epoch);
// Fresh menu: never carry a previous match's active key into a new lobby.
bool privateLanLobbyBegin() {
    if(lobbyMatches())return lobbySession.enabled;
    char preset[33]={};
    const bool testPreset=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_COMPAT_LOBBY",nullptr,0) &&
        !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY",nullptr,0) &&
        GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_TOKEN",preset,33)==32 && validLobbyKey(preset);
    lobbySession=LobbySession();compatHost=CompatHost();compatGuest=CompatGuest();checkpointResetSelection();
    auto game=TheLAN?TheLAN->GetMyGame():nullptr;
    if(!game||game->isGameInProgress())return false;
    activeMatchBinding=CompatMatchBinding();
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
    if(epoch==lobbySession.hostRecoveryEpoch)return;checkpointCancelTransfer();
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
    lobbySession.enabled=false;checkpointCancelTransfer();
    if(enabled){
        if(!compatEndpoint(lobbySession.localIP)||!compatEndpoint(lobbySession.hostIP))return false;
        lobbySession.enabled=true;compatLog("AUTO_KEY_OPT_IN");
    }
    if(TheLAN->AmIHost()){lobbySession.hostRecoveryEpoch=newEpoch;if(!enabled)checkpointResetSelection();}
    return true;
}

void privateLanLobbyRecordAccept(){
    if(lobbyMatches()&&!TheLAN->AmIHost()&&!lobbySession.acceptedIntent){
        lobbySession.acceptedIntent=true;
        if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_AUTO_LOBBY_KEY",nullptr,0))compatLog("AUTO_KEY_ACCEPT_INTENT");
    }
}

bool privateLanLobbyCheckpointSelected(){return !checkpointSelectedPath.empty();}
bool privateLanLobbySelectCheckpoint(const char *path){
    if(!lobbyMatches() || !TheLAN->AmIHost() || !lobbySession.enabled)return false;
    std::string selection;
    if(path && *path){
        selection=compatFullPath(path);
        if(selection.size()<4 || selection.size()>=32760 || _stricmp(selection.c_str()+selection.size()-4,".sav"))return false;
        DWORD save=GetFileAttributesA(selection.c_str()),meta=GetFileAttributesA((selection+".txt").c_str());
        if(save==INVALID_FILE_ATTRIBUTES || meta==INVALID_FILE_ATTRIBUTES || (save&FILE_ATTRIBUTE_DIRECTORY) || (meta&FILE_ATTRIBUTE_DIRECTORY))return false;
    }
    unsigned epoch=0;
    if(!privateNewLobbyEpoch(epoch))return false;
    checkpointCancelTransfer();checkpointSelectedPath=selection;compatHost=CompatHost();compatGuest=CompatGuest();
    lobbySession.hostRecoveryEpoch=epoch;memset(lobbySession.key,0,sizeof(lobbySession.key));
    compatReport(UnicodeString(selection.empty()?L"Checkpoint selection cleared. Accept again.":L"Host selected a checkpoint. Set the original map, roster and settings; Accept again."));
    compatLog(selection.empty()?"RESUME_PICKER_CLEARED":"RESUME_PICKER_SELECTED");
    return true;
}
// First Start initiates verification; second Start begins the verified match.
bool privateLanLobbyStartCheck() {
    if(lobbySession.enabled && !lobbyMatches())return false;
    privateLanLobbyBegin();
    if(!privateLanLobbyOptedIn()){
        if(GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LOBBY_RESUME_FILE",nullptr,0)){compatReport(UnicodeString(L"Checkpoint selection requires re-sync."));return false;}
        return true;
    }
    if(compatHost.status==2 && compatRosterValid() && GetTickCount()-compatHost.completed<60000){
        if(compatHost.binding.resume && !compatHost.binding.resumeStart){compatReport(UnicodeString(L"Checkpoint verified; resume start is not enabled in this test build."));return false;}
        return true;
    }
    if(compatHost.status==1 && compatRosterValid())return false;checkpointCancelTransfer();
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
    if(!compatBuildManifest(compatHost.map,compatHost.manifest,compatHost.sources,compatHost.body,compatHost.root,compatHost.binding) ||
       BCryptGenRandom(nullptr,compatHost.nonce,16,BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0 ||
       !identityMakeProof(COMPAT_ROOT,0,compatHost.nonce,compatHost.root,compatHost.identityProof,compatHost.hostIdentity) ||
       (compatHost.binding.resume && (!compatHost.binding.identityBound || compatHost.binding.identity.host!=compatHost.hostIdentity))){
        compatHost.status=3;compatReport(UnicodeString(L"Compatibility check failed: host could not hash game files or map."));return false;
    }
    const bool transfer=compatHost.binding.resume && (!checkpointSelectedPath.empty() || (GetEnvironmentVariableA("GENERALS_RESYNC_TEST_TRANSFER_CHECKPOINT",nullptr,0) &&
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0)));
    if(transfer){
        unsigned ips[MAX_SLOTS]={};for(int i=1;i<MAX_SLOTS;++i)ips[i]=compatHost.peers[i].ip;
        if(!checkpointStartHostTransfer(compatHost.binding,compatHost.nonce,lobbySession.localIP,ips)){
            compatHost.status=3;compatReport(UnicodeString(L"Checkpoint transfer could not start."));return false;
        }
        compatLog("RESUME_TRANSFER_OFFERED");
    }
    char line[128];snprintf(line,sizeof(line),"HOST_MANIFEST files=%u bytes=%u",(unsigned)compatHost.manifest.size(),(unsigned)compatHost.body.size());compatLog(line);
    compatHost.status=1;compatHost.started=GetTickCount();return false;
}
bool privateLanLobbyFinalCheck() {
    if(!lobbySession.enabled)return true;
    return privateLanLobbyOptedIn() && compatHost.status==2 && compatRosterValid() && GetTickCount()-compatHost.completed<60000;
}
// Signed original-match receipt; a shared lobby HMAC is not a player identity.
static constexpr unsigned IDENTITY_START_PAYLOAD=32+16+32,IDENTITY_START_BYTES=IDENTITY_START_PAYLOAD+64;
static_assert(IDENTITY_START_BYTES<=COMPAT_CHUNK,"identity start packet too large");
static bool identityCommitHost(CompatWire &w,CompatMatchBinding &binding) {
    IdentityKey local;CompatDigest hash={};IdentitySignature sig={};
    if(!local.open() || local.digest!=compatHost.hostIdentity)return false;
    if(!binding.resume){
        auto &receipt=binding.identity;
        receipt.slot=0;receipt.mask=binding.roster;receipt.rules=binding.rules;receipt.setup=binding.setup;
        memcpy(receipt.match.data(),w.nonce,16);receipt.host=local.digest;receipt.members[0]=local.digest;
        for(int i=1;i<MAX_SLOTS;++i)if(binding.roster&(1u<<i)){
            if(compatHost.peers[i].status!=2 || compatHost.peers[i].identity==CompatDigest{})return false;
            receipt.members[i]=compatHost.peers[i].identity;
        }
        if(!compatDigest(receipt.members,sizeof(receipt.members),receipt.roster) || !identityStoreReceipt(receipt))return false;
        binding.identityBound=true;
    }
    if(!binding.identityBound || binding.identity.host!=local.digest)return false;
    w.count=IDENTITY_START_BYTES;
    memcpy(w.data+32,binding.identity.match.data(),16);memcpy(w.data+48,binding.identity.roster.data(),32);
    if(!identityChallengeHash(COMPAT_START,0,w.nonce,w.data,IDENTITY_START_PAYLOAD,hash) || !local.sign(hash,sig))return false;
    memcpy(w.data+IDENTITY_START_PAYLOAD,sig.data(),sig.size());
    return true;
}
static bool identityCommitGuest(const CompatWire &w,CompatMatchBinding &binding) {
    if(w.count!=IDENTITY_START_BYTES)return false;
    IdentitySignature sig;CompatDigest hash={},fingerprint={},roster={};IdentityMatch match={};
    memcpy(sig.data(),w.data+IDENTITY_START_PAYLOAD,sig.size());memcpy(match.data(),w.data+32,16);memcpy(roster.data(),w.data+48,32);
    if(!identityChallengeHash(COMPAT_START,0,w.nonce,w.data,IDENTITY_START_PAYLOAD,hash) ||
       !identityVerify(compatGuest.hostPub,hash,sig,fingerprint) || fingerprint!=compatGuest.hostIdentity)return false;
    if(binding.resume)return binding.identityBound && binding.identity.match==match && binding.identity.roster==roster &&
        binding.identity.host==fingerprint;
    const int localSlot=compatGuest.game->getLocalSlotNum();
    if(localSlot<=0 || localSlot>=MAX_SLOTS || memcmp(match.data(),w.nonce,16) || roster==CompatDigest{})return false;
    IdentityKey local;
    if(!local.open() || local.digest!=compatGuest.localIdentity)return false;
    auto &receipt=binding.identity;
    receipt.slot=(unsigned)localSlot;receipt.mask=binding.roster;receipt.rules=binding.rules;receipt.setup=binding.setup;
    receipt.match=match;receipt.roster=roster;receipt.host=fingerprint;receipt.members[localSlot]=local.digest;
    if(!identityStoreReceipt(receipt))return false;
    binding.identityBound=true;return true;
}
// Only commit a key to the live recovery engine at the authenticated game start.
bool privateLanPrepareStartMessage(LANMessage &msg) {
    memset(msg.GameOptions.options,0,sizeof(msg.GameOptions.options));
    activeMatchBinding=CompatMatchBinding();
    if(!lobbySession.enabled)return !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LOBBY_RESUME_FILE",nullptr,0) && applyPrivateLanSessionCode(nullptr);
    char token[33]={};
    if(!privateLanLobbyFinalCheck()||!compatToken(token)||(compatHost.binding.resume && !compatHost.binding.resumeStart))return false;
    CompatWire w={};w.version=COMPAT_VERSION;w.kind=COMPAT_START;w.offset=COMPAT_START_MAGIC;
    memcpy(w.nonce,compatHost.nonce,16);w.count=32;memcpy(w.data,compatHost.root.data(),32);
    if(!identityCommitHost(w,compatHost.binding)||!compatSign(w,token)||!applyPrivateLanSessionCode(token))return false;
    activeMatchBinding=compatHost.binding;if(activeMatchBinding.resumeStart && ++privateResumeGeneration==0)++privateResumeGeneration;
    if(activeMatchBinding.resume)compatHost.game->setSeed(activeMatchBinding.seed);
    else activeMatchBinding.seed=compatHost.game->getSeed();
    rejoinRecordStart(activeMatchBinding,compatHost.game);memcpy(msg.GameOptions.options,&w,sizeof(w));compatLog("AUTO_KEY_START_COMMITTED");return true;
}
bool privateLanAcceptStartMessage(const LANMessage &msg,unsigned from) {
    CompatWire w={};memcpy(&w,msg.GameOptions.options,sizeof(w));
    activeMatchBinding=CompatMatchBinding();
    if(w.kind!=COMPAT_START||w.offset!=COMPAT_START_MAGIC)return !privateLanLobbyHostRequiresOptIn() && checkpointReceivedPath.empty() && !GetEnvironmentVariableA("GENERALS_RESYNC_TEST_LOBBY_RESUME_FILE",nullptr,0) && applyPrivateLanSessionCode(nullptr);
    CompatDigest setup={};unsigned roster=0;
    char token[33]={};
    if(w.version!=COMPAT_VERSION||!compatEndpoint(from)||(!lobbySession.preset&&!lobbySession.acceptedIntent)||
       !compatToken(token)||from!=lobbySession.hostIP||!compatGuest.ready||
       compatGuest.game!=lobbySession.game||compatGuest.hostIP!=from||
       compatGuest.map!=lobbySession.game->getMap()||memcmp(w.nonce,compatGuest.nonce,16)||
       !compatGuest.binding.valid||(compatGuest.binding.resume && !compatGuest.binding.resumeStart)||w.count!=IDENTITY_START_BYTES||memcmp(w.data,compatGuest.root.data(),32)||
       !compatSetupDigest(lobbySession.game,setup,roster)||setup!=compatGuest.binding.setup||roster!=compatGuest.binding.roster||
       !compatVerify(w,token)||!identityCommitGuest(w,compatGuest.binding)||!applyPrivateLanSessionCode(token)){
        compatLog("AUTO_KEY_START_REJECTED");
        TheLAN->OnChat(UnicodeString(L"SYSTEM"),TheLAN->GetLocalIP(),
            UnicodeString(L"Re-sync start rejected: lobby verification or session key missing."),LANAPIInterface::LANCHAT_SYSTEM);
        return false;
    }
    activeMatchBinding=compatGuest.binding;if(activeMatchBinding.resumeStart && ++privateResumeGeneration==0)++privateResumeGeneration;
    if(activeMatchBinding.resume)compatGuest.game->setSeed(activeMatchBinding.seed);
    else activeMatchBinding.seed=compatGuest.game->getSeed();
    rejoinRecordStart(activeMatchBinding,compatGuest.game);compatLog("AUTO_KEY_START_AUTHENTICATED");return true;
}
bool privateLanGetCheckpointBinding(unsigned roster,char rules[65],char setup[65],int &seed,char match[33],char identity[65]) {
    if(!activeMatchBinding.valid || !activeMatchBinding.identityBound || activeMatchBinding.roster!=roster)return false;
    memcpy(rules,compatDigestHex(activeMatchBinding.rules).c_str(),65);
    memcpy(setup,compatDigestHex(activeMatchBinding.setup).c_str(),65);seed=activeMatchBinding.seed;
    memcpy(match,identityHex(activeMatchBinding.identity.match.data(),16).c_str(),33);
    memcpy(identity,compatDigestHex(activeMatchBinding.identity.roster).c_str(),65);return true;
}
unsigned privateLanResumeGeneration(){
    return activeMatchBinding.valid && activeMatchBinding.resume && activeMatchBinding.resumeStart && activeMatchBinding.identityBound ? privateResumeGeneration : 0;
}
bool privateLanGetResumeSelection(std::string &path,unsigned state[6],unsigned digest[8],unsigned sidecar[8]) {
    if(!activeMatchBinding.valid || !activeMatchBinding.resume || !activeMatchBinding.resumeStart)return false;
    path=activeMatchBinding.resumePath;memcpy(state,activeMatchBinding.resumeState,24);
    memcpy(digest,activeMatchBinding.resumeSave.data(),32);memcpy(sidecar,activeMatchBinding.resumeMeta.data(),32);return true;
}
int privateLanLobbyCompatibilityStatus(){return compatHost.status;}
void privateLanLobbyCompatibilityReset(){rejoinCancelProbe();checkpointResetSelection();compatHost=CompatHost();compatGuest=CompatGuest();lobbySession=LobbySession();activeMatchBinding=CompatMatchBinding();}

void privateLanLogLobbyReport(const UnicodeString &message,UnsignedInt senderIP) {
    if(!TheLAN || TheLAN->AmIHost() || !TheLAN->GetMyGame() || senderIP!=TheLAN->GetMyGame()->getIP(0))return;
    AsciiString text;text.translate(message);const char *line=text.str();
    if(!strncmp(line,"Source:",7)||!strncmp(line,"Compatibility:",14)||!strncmp(line,"Compatibility failed",20)||
       !strncmp(line,"All players compatible",22)||!strncmp(line,"Checking executable",19)||
       !strncmp(line,"Compatibility check",19))compatLog(line);
}

bool privateLanTestReconnectProof(){
    char matchText[33]={};
    if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_USERDATA",nullptr,0) ||
        GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_MATCH",matchText,sizeof(matchText))!=32)return false;
    static bool tested=false;if(tested)return true;tested=true;
    IdentityMatch match;RejoinTicket ticket;
    const bool valid=identityHexRead(matchText,match.data(),16) && rejoinReadTicket(match,ticket);
    const bool setupOK=valid && rejoinCheckSetupAndRules(ticket);
    const std::string setupLog=std::string(TheGlobalData->getPath_UserData().str())+"private-rejoin.txt";
    if(valid)rejoinLog(setupLog,setupOK?"REJOIN_SETUP_RULES_VERIFIED":"REJOIN_SETUP_RULES_REJECTED",ticket.receipt.slot);
    std::string receivedPath;RejoinSnapshot snap;
    const bool wrong=GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_WRONG_PROOF",nullptr,0)!=0;
    const bool authenticated=setupOK && (autoRejoinEnabled()?autoRejoinGuest(ticket,wrong,receivedPath,snap):
        rejoinGuestProbe(ticket,wrong,receivedPath,snap));
    const std::string path=std::string(TheGlobalData->getPath_UserData().str())+"private-rejoin-probe.txt";
    rejoinLog(path,authenticated?"REJOIN_SNAPSHOT_RECEIVED_NOT_JOINED":setupOK?"REJOIN_PROOF_REJECTED":valid?"REJOIN_SETUP_RULES_REJECTED":"REJOIN_TICKET_REJECTED",ticket.receipt.slot);
    if(authenticated && GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_LOAD",nullptr,0)){
        extern bool privateLanBeginReconnectBootstrap(const char *,unsigned,unsigned,unsigned,int,const std::string &,const unsigned[6],const unsigned char[32],bool);
        const unsigned state[6]={snap.frame,snap.crc,snap.rng,snap.counter,ticket.receipt.mask,snap.bytes};
        if(ticket.port>=65535u || !privateLanBeginReconnectBootstrap(ticket.options,ticket.localIP,ticket.port+1,ticket.receipt.slot,ticket.seed,receivedPath,state,snap.sha.data(),false)){
            const std::string loadLog=std::string(TheGlobalData->getPath_UserData().str())+"private-rejoin-load.txt";
            rejoinLog(loadLog,"REJOIN_LOAD_BOOTSTRAP_FAILED",ticket.receipt.slot);
        }
    }
    return true;
}
// Only invoked on the engine thread. The worker never accesses game objects.
unsigned privateLanTakeReconnectSnapshotRequest(bool stalled){
    if(autoRejoinJob && !autoRejoinJob->ticket.receipt.slot && !autoRejoinJob->cancelled.load() &&
        autoRejoinJob->status.load()==0)return stalled?autoRejoinJob->snapshotRequest.exchange(0):0;
    return rejoinHostProbe && !rejoinHostProbe->cancelled.load() ? rejoinHostProbe->snapshotRequest.exchange(0) : 0;
}
void privateLanPublishReconnectSnapshot(std::vector<unsigned char> &bytes,unsigned frame,unsigned crc,unsigned rng,unsigned counter,bool ok){
    auto automatic=autoRejoinJob;
    if(automatic && !automatic->ticket.receipt.slot && !automatic->cancelled.load() && automatic->status.load()==0){
        if(automatic->snapshotState.load()!=0)return;
        if(!ok || bytes.size()<16 || bytes.size()>CHECKPOINT_TRANSFER_LIMIT){automatic->snapshotState=-1;return;}
        automatic->snapshot.frame=frame;automatic->snapshot.crc=crc;automatic->snapshot.rng=rng;automatic->snapshot.counter=counter;
        automatic->snapshot.bytes=(unsigned)bytes.size();automatic->payload.swap(bytes);automatic->snapshotState=1;return;
    }
    auto job=rejoinHostProbe;if(!job || job->cancelled.load() || job->snapshotState.load()!=0)return;
    if(!ok || bytes.size()<16 || bytes.size()>CHECKPOINT_TRANSFER_LIMIT){job->snapshotState=-1;return;}
    job->snapshot.frame=frame;job->snapshot.crc=crc;job->snapshot.rng=rng;job->snapshot.counter=counter;
    job->snapshot.bytes=(unsigned)bytes.size();job->payload.swap(bytes);job->snapshotState=1;
}
bool privateLanGetAutoRejoinEpoch(unsigned state[6],unsigned digest[8],unsigned epochDigest[8],char key[33],unsigned &missing,unsigned &generation){
    return autoRejoinGetEpoch(state,digest,epochDigest,key,missing,generation);
}
bool privateLanAutoRejoinHold(){return autoRejoinHold();}
bool privateLanAutoRejoinPrepareNext(){return autoRejoinPrepareNext();}
void privateLanAutoRejoinComplete(){autoRejoinComplete(TheLAN?TheLAN->GetMyGame():nullptr);}
void privateLanCancelAutoRejoin(){autoRejoinCancel();}
bool privateLanReconnectPreviewEnabled(){return autoRejoinEnabled();}
bool privateLanMenuReconnectAvailable(){
    if(autoRejoinMenuStatus()>0 && autoRejoinMenuStatus()<6)return false;
    autoRejoinMenuRequest.reset();return autoRejoinMenuDiscover();
}
bool privateLanMenuReconnectStart(){return autoRejoinMenuStart();}
int privateLanMenuReconnectStatus(){return autoRejoinMenuStatus();}
void privateLanMenuReconnectUi(int phase){autoRejoinMenuLogPhase(autoRejoinMenuLog(),"REJOIN_MENU_UI",phase);}
bool privateLanMenuReconnectFixtureClick(){
    char mode[16]={};if(!GetEnvironmentVariableA("GENERALS_RESYNC_TEST_REJOIN_MENU_CLICK",mode,sizeof(mode)))return false;
    static int clicks=0;const int status=autoRejoinMenuStatus();
    if((clicks==0 && status==0) || (clicks==1 && !strcmp(mode,"retry") && status<0)){++clicks;return true;}
    return false;
}
void privateLanMenuReconnectPoll(){
    auto request=autoRejoinMenuRequest;if(!request)return;
    const int phase=request->phase.load();
    if(phase!=request->lastLogged){
        request->lastLogged=phase;
        if(phase>0)autoRejoinMenuLogPhase(request->log,"REJOIN_MENU_PHASE",phase);
    }
    if(phase!=5)return;
    const auto &ticket=request->ticket;const auto &snap=request->snapshot;
    extern bool privateLanBeginReconnectBootstrap(const char *,unsigned,unsigned,unsigned,int,const std::string &,const unsigned[6],const unsigned char[32],bool);
    const unsigned state[6]={snap.frame,snap.crc,snap.rng,snap.counter,ticket.receipt.mask,snap.bytes};
    char base[16]={};snprintf(base,sizeof(base),"%u",ticket.port-1-4*ticket.generation);
    char oldBase[32]={};GetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_PORT",oldBase,sizeof(oldBase));
    SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_PORT",base);
    autoRejoinPublishGuest(ticket,request->plan);
    rejoinLog(std::string(TheGlobalData->getPath_UserData().str())+"private-rejoin-probe.txt","REJOIN_SNAPSHOT_RECEIVED_NOT_JOINED",ticket.receipt.slot);
    if(!privateLanBeginReconnectBootstrap(ticket.options,ticket.localIP,ticket.port+1,ticket.receipt.slot,ticket.seed,request->path,state,snap.sha.data(),true)){
        autoRejoinCancel();SetEnvironmentVariableA("GENERALS_RESYNC_PRIVATE_PORT",oldBase[0]?oldBase:nullptr);
        autoRejoinMenuLogPhase(request->log,"REJOIN_MENU_FAILED",-6);request->phase=-6;return;
    }
    request->phase=6;rejoinLog(request->log,"REJOIN_MENU_BOOTSTRAP_QUEUED",ticket.receipt.slot);
}