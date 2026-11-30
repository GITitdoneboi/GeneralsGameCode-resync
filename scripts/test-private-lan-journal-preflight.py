"""Compile the actual dry-run historical journal decoder, with live engine effects trapped."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser=argparse.ArgumentParser()
parser.add_argument("--compiler",default="g++")
args=parser.parse_args()
root=Path(__file__).resolve().parent.parent
source=(root/"GeneralsMD/Code/GameEngine/Source/Common/GameEngine.cpp").read_text(encoding="utf-8")
a=source.index("static Real privateReplayReal(")
b=source.index("// The regression-only live fixture",a)
decoder=source[a:b]
a=source.index("static bool privateValidateJournalStream(")
b=source.index("static bool privateValidateJournalFile(",a)
decoder+=source[a:b]
stub=r"""
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <vector>
using UnsignedInt=uint32_t;
using Int=int32_t;
using Real=float;
using ObjectID=uint32_t;
using DrawableID=uint32_t;
using WideChar=uint16_t;
struct Coord3D{Real x,y,z;};
struct ICoord2D{Int x,y;};
struct IRegion2D{ICoord2D lo,hi;};
enum {ARGUMENTDATATYPE_INTEGER=1,ARGUMENTDATATYPE_REAL,ARGUMENTDATATYPE_BOOLEAN,
ARGUMENTDATATYPE_OBJECTID,ARGUMENTDATATYPE_DRAWABLEID,ARGUMENTDATATYPE_TEAMID,
ARGUMENTDATATYPE_LOCATION,ARGUMENTDATATYPE_PIXEL,ARGUMENTDATATYPE_PIXELREGION,
ARGUMENTDATATYPE_TIMESTAMP,ARGUMENTDATATYPE_WIDECHAR};
class GameMessage{
public:
    enum Type{MSG_BEGIN_NETWORK_MESSAGES=10,MSG_LOGIC_CRC=12,MSG_SET_REPLAY_CAMERA=13,MSG_END_NETWORK_MESSAGES=100};
    explicit GameMessage(Type){std::abort();}
    void friend_setPlayerIndex(Int){std::abort();}
    template<class T>void appendIntegerArgument(T){std::abort();}
    template<class T>void appendRealArgument(T){std::abort();}
    template<class T>void appendBooleanArgument(T){std::abort();}
    template<class T>void appendObjectIDArgument(T){std::abort();}
    template<class T>void appendDrawableIDArgument(T){std::abort();}
    template<class T>void appendTeamIDArgument(T){std::abort();}
    template<class T>void appendLocationArgument(T){std::abort();}
    template<class T>void appendPixelArgument(T){std::abort();}
    template<class T>void appendPixelRegionArgument(T){std::abort();}
    template<class T>void appendTimestampArgument(T){std::abort();}
    template<class T>void appendWideCharArgument(T){std::abort();}
};
#define newInstance(T) new T
#define deleteInstance(x) delete x
struct CommandList{
    void reset(){std::abort();}
    void appendMessage(GameMessage*){std::abort();}
};
static CommandList *TheCommandList=nullptr;
"""
tests=r"""
static unsigned cases=0;
static bool check(const std::vector<UnsignedInt> &words,bool expected,
                  UnsignedInt first=120,UnsignedInt target=122,size_t bytes=0,bool extra=false)
{
    FILE *f=tmpfile();if(!f)std::abort();
    size_t size=bytes?bytes:words.size()*4;
    if(fwrite(words.data(),1,size,f)!=size)std::abort();
    if(extra && fputc(7,f)==EOF)std::abort();
    bool valid=privateValidateJournalStream(f,first,target);
    if(valid && ftell(f)!=16)std::abort();
    fclose(f);
    ++cases;
    if(valid!=expected){
        fprintf(stderr,"journal case %u expected=%d actual=%d\n",cases,expected,valid);
        return false;
    }
    return true;
}
int main(){
    const std::vector<UnsignedInt> body={11,1,11,
        ARGUMENTDATATYPE_INTEGER,0xffffffffu,
        ARGUMENTDATATYPE_REAL,0x3f800000,
        ARGUMENTDATATYPE_BOOLEAN,1,
        ARGUMENTDATATYPE_OBJECTID,15,
        ARGUMENTDATATYPE_DRAWABLEID,20,
        ARGUMENTDATATYPE_TEAMID,2,
        ARGUMENTDATATYPE_LOCATION,0,0x3f800000,0x40000000,
        ARGUMENTDATATYPE_PIXEL,10,20,
        ARGUMENTDATATYPE_PIXELREGION,1,2,3,4,
        ARGUMENTDATATYPE_TIMESTAMP,1000,
        ARGUMENTDATATYPE_WIDECHAR,65};
    std::vector<UnsignedInt> valid={0x4a524e31,1,120,122,120,1,(UnsignedInt)body.size()};
    valid.insert(valid.end(),body.begin(),body.end());
    valid.insert(valid.end(),{121,0,0});
    if(!check(valid,true))return 1;
    if(!check({0x4a524e31,1,120,122,120,0,0,121,0,0},true))return 2;
    if(!check({0x4a524e31,1,120,122,120,1,3,11,1,0,121,0,0},true))return 3;
    // All byte truncations, including unaligned endings, must be rejected.
    for(size_t n=1;n<valid.size()*4;n++)
        if(!check(valid,false,120,122,n))return 4;
    if(!check(valid,false,120,122,0,true))return 5;
    auto changed=valid;
    for(size_t i=0;i<7;i++){
        changed=valid;changed[i]=0xffffffffu;
        if(!check(changed,false))return 6;
    }
    for(UnsignedInt type:{0u,10u,12u,13u,100u,0xffffffffu}){
        changed=valid;changed[7]=type;
        if(!check(changed,false))return 7;
    }
    changed=valid;changed[8]=32;if(!check(changed,false))return 8;
    changed=valid;changed[9]=256;if(!check(changed,false))return 9;
    changed=valid;changed[10]=0xffffffffu;if(!check(changed,false))return 10;
    changed=valid;changed[15]=2;if(!check(changed,false))return 11;
    changed=valid;changed.back()=1;if(!check(changed,false))return 12;
    if(!check(valid,false,0,122)||!check(valid,false,120,120)||
       !check(valid,false,120,10121)||!check(valid,false,119,122))return 13;
    // Simulate exceeding the cumulative recording bound without huge files.
    FILE *f=tmpfile();if(!f)std::abort();
    UnsignedInt empty[3]={120,0,0};
    fwrite(empty,sizeof(UnsignedInt),3,f);rewind(f);
    UnsignedInt budget=1048575,commands=0;
    if(privateReplayAppendFrame(f,120,budget,commands,false)){fclose(f);return 14;}
    fclose(f);++cases;
    printf("PRIVATE_JOURNAL_PREFLIGHT_PASS cases=%u engine_mutations=0\n",cases);
    return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    cpp=Path(tmp)/"preflight.cpp"
    exe=Path(tmp)/"preflight.exe"
    cpp.write_text(stub+decoder+tests,encoding="utf-8")
    subprocess.run([args.compiler,"-std=c++17","-O2",str(cpp),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
