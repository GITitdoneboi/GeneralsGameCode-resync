// Persistent per-profile checkpoint identity. Included by PrivateLanCompatibility.inc.
// Private keys are encrypted by Windows DPAPI; public fingerprints are pinned
// to a particular original match in local receipts (trust on first use).
static constexpr unsigned IDENTITY_PUBLIC_BYTES=72, IDENTITY_SIGNATURE_BYTES=64;
using IdentityPublic=std::array<unsigned char,IDENTITY_PUBLIC_BYTES>;
using IdentitySignature=std::array<unsigned char,IDENTITY_SIGNATURE_BYTES>;
using IdentityMatch=std::array<unsigned char,16>;
struct IdentityReceipt {
    unsigned version=1,slot=0,mask=0;
    IdentityMatch match={};
    CompatDigest rules={},setup={},roster={},host={};
    CompatDigest members[MAX_SLOTS]={};
};
static_assert(sizeof(IdentityReceipt)<1024,"identity receipt too large");
static std::string identityDirectory() {
    return std::string(TheGlobalData->getPath_UserData().str())+"PrivateResume";
}
static bool identityHexRead(const char *str,unsigned char *out,unsigned bytes) {
    auto decode=[](char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;};
    if(strlen(str)!=bytes*2)return false;
    for(unsigned i=0;i<bytes;++i){int a=decode(str[i*2]),b=decode(str[i*2+1]);if(a<0||b<0)return false;out[i]=(unsigned char)((a<<4)|b);}
    return true;
}
static std::string identityHex(const unsigned char *value,unsigned bytes) {
    static const char hex[]="0123456789abcdef";std::string out;out.reserve(bytes*2);
    for(unsigned i=0;i<bytes;++i){out+=hex[value[i]>>4];out+=hex[value[i]&15];}return out;
}
static bool identityRead(const std::string &path,void *data,unsigned size) {
    FILE *f=fopen(path.c_str(),"rb");if(!f)return false;
    const bool ok=fread(data,1,size,f)==size && fgetc(f)==EOF && !ferror(f);
    fclose(f);return ok;
}
static bool identityWriteNew(const std::string &path,const void *data,unsigned size) {
    std::string temp=path+".new-"+std::to_string(GetCurrentProcessId());
    HANDLE f=CreateFileA(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    DWORD n=0;const bool written=WriteFile(f,data,size,&n,nullptr) && n==size && FlushFileBuffers(f);
    CloseHandle(f);
    const bool ok=written && MoveFileExA(temp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH)!=0;
    if(!ok)DeleteFileA(temp.c_str());return ok;
}
static std::string identityReceiptPath(const IdentityMatch &match) {
    return identityDirectory()+"\\match-"+identityHex(match.data(),(unsigned)match.size())+".bin";
}
static bool identityReadReceipt(const IdentityMatch &match,IdentityReceipt &receipt) {
    return identityRead(identityReceiptPath(match),&receipt,sizeof(receipt)) && receipt.version==1 && receipt.match==match;
}
static bool identityStoreReceipt(const IdentityReceipt &receipt) {
    CreateDirectoryA(identityDirectory().c_str(),nullptr);
    const std::string path=identityReceiptPath(receipt.match);
    if(identityWriteNew(path,&receipt,sizeof(receipt)))return true;
    IdentityReceipt existing;
    return identityReadReceipt(receipt.match,existing) && !memcmp(&existing,&receipt,sizeof(receipt));
}
struct IdentityKey {
    BCRYPT_ALG_HANDLE alg=nullptr;
    BCRYPT_KEY_HANDLE key=nullptr;
    IdentityPublic pub={};
    CompatDigest digest={};
    ~IdentityKey(){if(key)BCryptDestroyKey(key);if(alg)BCryptCloseAlgorithmProvider(alg,0);}
    bool open() {
        if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_ECDSA_P256_ALGORITHM,nullptr,0)!=0)return false;
        const std::string dir=identityDirectory(),path=dir+"\\identity.dpapi";
        CreateDirectoryA(dir.c_str(),nullptr);
        DWORD attr=GetFileAttributesA(path.c_str());
        if(attr!=INVALID_FILE_ATTRIBUTES){
            FILE *f=fopen(path.c_str(),"rb");if(!f)return false;
            unsigned char encrypted[4096]={};size_t len=fread(encrypted,1,sizeof(encrypted),f);
            bool ok=len>0 && len<sizeof(encrypted) && feof(f) && !ferror(f);fclose(f);
            if(!ok)return false;
            DATA_BLOB input={(DWORD)len,encrypted},output={};
            if(!CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output))return false;
            ok=output.cbData==104 && BCryptImportKeyPair(alg,nullptr,BCRYPT_ECCPRIVATE_BLOB,&key,output.pbData,output.cbData,0)==0;
            SecureZeroMemory(output.pbData,output.cbData);LocalFree(output.pbData);if(!ok)return false;
        }else{
            if(GetLastError()!=ERROR_FILE_NOT_FOUND && GetLastError()!=ERROR_PATH_NOT_FOUND)return false;
            if(BCryptGenerateKeyPair(alg,&key,256,0)!=0 || BCryptFinalizeKeyPair(key,0)!=0)return false;
            unsigned char privateBlob[104]={};ULONG n=0;
            if(BCryptExportKey(key,nullptr,BCRYPT_ECCPRIVATE_BLOB,privateBlob,sizeof(privateBlob),&n,0)!=0 || n!=sizeof(privateBlob)){
                SecureZeroMemory(privateBlob,sizeof(privateBlob));return false;
            }
            DATA_BLOB input={n,privateBlob},output={};
            const bool protectedOK=CryptProtectData(&input,L"Private LAN checkpoint identity",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output)!=0;
            SecureZeroMemory(privateBlob,sizeof(privateBlob));
            if(!protectedOK)return false;
            const bool saved=output.cbData<=4096 && identityWriteNew(path,output.pbData,output.cbData);
            LocalFree(output.pbData);if(!saved)return false;
        }
        ULONG n=0;
        return BCryptExportKey(key,nullptr,BCRYPT_ECCPUBLIC_BLOB,pub.data(),(ULONG)pub.size(),&n,0)==0 &&
            n==pub.size() && compatDigest(pub.data(),(unsigned)pub.size(),digest);
    }
    bool sign(const CompatDigest &hash,IdentitySignature &sig) {
        ULONG n=0;
        return key && BCryptSignHash(key,nullptr,(PUCHAR)hash.data(),(ULONG)hash.size(),sig.data(),(ULONG)sig.size(),&n,0)==0 && n==sig.size();
    }
};
static bool identityVerify(const IdentityPublic &pub,const CompatDigest &hash,const IdentitySignature &sig,CompatDigest &fingerprint) {
    BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_KEY_HANDLE key=nullptr;
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_ECDSA_P256_ALGORITHM,nullptr,0)!=0)return false;
    const bool ok=BCryptImportKeyPair(alg,nullptr,BCRYPT_ECCPUBLIC_BLOB,&key,(PUCHAR)pub.data(),(ULONG)pub.size(),0)==0 &&
        BCryptVerifySignature(key,nullptr,(PUCHAR)hash.data(),(ULONG)hash.size(),(PUCHAR)sig.data(),(ULONG)sig.size(),0)==0 &&
        compatDigest(pub.data(),(unsigned)pub.size(),fingerprint);
    if(key)BCryptDestroyKey(key);BCryptCloseAlgorithmProvider(alg,0);return ok;
}
static bool identityChallengeHash(unsigned domain,unsigned slot,const unsigned char nonce[16],const void *payload,unsigned bytes,CompatDigest &hash) {
    CompatHash h;const unsigned fields[]={0x4944454eu,1u,domain,slot};
    return h.add(fields,sizeof(fields)) && h.add(nonce,16) && h.add(payload,bytes) && h.finish(hash);
}
static constexpr unsigned IDENTITY_PROOF_BYTES=32+IDENTITY_PUBLIC_BYTES+IDENTITY_SIGNATURE_BYTES;
static bool identityMakeProof(unsigned domain,unsigned slot,const unsigned char nonce[16],const CompatDigest &root,unsigned char *out,CompatDigest &fingerprint) {
    IdentityKey key;CompatDigest hash;IdentitySignature sig;
    if(!key.open() || !identityChallengeHash(domain,slot,nonce,root.data(),32,hash) || !key.sign(hash,sig))return false;
    memcpy(out,root.data(),32);memcpy(out+32,key.pub.data(),key.pub.size());memcpy(out+32+key.pub.size(),sig.data(),sig.size());
    fingerprint=key.digest;return true;
}
static bool identityCheckProof(unsigned domain,unsigned slot,const unsigned char nonce[16],const unsigned char *proof,IdentityPublic &pub,CompatDigest &fingerprint) {
    CompatDigest hash;IdentitySignature sig;
    memcpy(pub.data(),proof+32,pub.size());memcpy(sig.data(),proof+32+pub.size(),sig.size());
    return identityChallengeHash(domain,slot,nonce,proof,32,hash) && identityVerify(pub,hash,sig,fingerprint);
}
