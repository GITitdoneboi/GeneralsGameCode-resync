"""Compile the real payload-creation guard against minimal engine doubles."""
import itertools
import os
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parents[1]
path=root/"GeneralsMD/Code/GameEngine/Source/GameLogic/Object/Contain/OverlordContain.cpp"
source=path.read_text(encoding="utf-8")
begin=source.index("void OverlordContain::onObjectCreated()")
end=source.index("\n}",begin)+2
fn=source[begin:end]
preamble=r"""
#include <cstdlib>
#include <cstdio>
struct GameState { bool loading; bool isInLoadGame() const { return loading; } };
GameState *TheGameState=nullptr;
bool privateXfer=false;
unsigned GetEnvironmentVariableA(const char *, void *, unsigned) { return privateXfer; }
struct OverlordContain {
  unsigned creations=0;
  void createPayload() { ++creations; }
  void onObjectCreated();
};
"""
program=preamble+fn+r"""
int main() {
  unsigned cases=0;
  for(int state=0;state<2;++state)
    for(int loading=0;loading<2;++loading)
      for(int recovery=0;recovery<2;++recovery) {
        GameState gs{loading!=0};
        TheGameState=state?&gs:nullptr; privateXfer=recovery!=0;
        OverlordContain contain;
        contain.onObjectCreated();
        unsigned expected=state&&loading&&recovery?0:1;
        if(contain.creations!=expected) return 1;
        ++cases;
      }
  std::printf("PAYLOAD_CREATION_GUARD_PASS cases=%u\n",cases);
  return 0;
}
"""
with tempfile.TemporaryDirectory() as folder:
    cpp=Path(folder)/"guard.cpp";exe=Path(folder)/"guard.exe"
    cpp.write_text(program,encoding="utf-8")
    compiler=os.environ.get("CXX",r"C:\msys64\mingw32\bin\g++.exe")
    env=dict(os.environ)
    env["PATH"]=str(Path(compiler).parent)+os.pathsep+env.get("PATH","")
    subprocess.run([compiler,"-std=c++17","-Wall","-Wextra",str(cpp),"-o",str(exe)],env=env,check=True)
    subprocess.run([str(exe)],env=env,check=True)
