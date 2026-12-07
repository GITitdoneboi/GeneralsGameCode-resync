"""Exercise the actual private recovery authority selector, without game assets."""
import argparse
from pathlib import Path
import subprocess
import tempfile

parser=argparse.ArgumentParser()
parser.add_argument("--compiler", default="g++")
args=parser.parse_args()
root=Path(__file__).resolve().parent.parent
source=(root/"GeneralsMD/Code/GameEngine/Source/Common/GameEngine.cpp").read_text(encoding="utf-8")
start=source.index("static constexpr int PRIVATE_VOTE_WORDS=")
end=source.index("static bool privateVoteWire(",start)
selection=source[start:end]
start=source.index("static bool privateValidateDecision(")
end=source.index("static bool privateDecisionWire(",start)
validation=source[start:end]
start=source.index("static bool privateResolveDecisionAuthority(")
end=source.index("static bool privateCheckRoster(",start)
validation+=source[start:end]
start=source.index("static constexpr int PRIVATE_HISTORY_ENTRY_WORDS=")
end=source.index("static UnsignedInt privateCheckpointMetadata",start)
validation+=source[start:end]
start=source.index("static UnsignedInt *privateHistoryRow(")
end=source.index("static bool privateHistoryDigest(",start)
validation+=source[start:end]
start=source.index("static bool privateValidateHistory(")
end=source.index("static bool privateReplayLiveCheckpoint(",start)
validation+=source[start:end]
program=r"""
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using UnsignedInt=std::uint32_t;
static constexpr int MAX_SLOTS=8,RECOVERY_MAGIC=42,RECOVERY_PROTOCOL=10;
enum PrivateRecoveryChoice { PRIVATE_RETRY, PRIVATE_KICK, PRIVATE_ABORT, PRIVATE_ROLLBACK };
struct PrivateLanRecoveryConfig {
    int humanCount=0,coordinatorSlot=0,localSlot=0;
    UnsignedInt peerIPs[8]={};
};
static UnsignedInt privateRosterMask(const PrivateLanRecoveryConfig &cfg){
    UnsignedInt mask=0;
    for(int i=0;i<8;i++)if(cfg.peerIPs[i])mask|=1u<<i;
    return mask;
}
"""+selection+validation+r"""
int main()
{
    // Candidate order preserves an elected primary, majority alternatives,
    // excludes kicked or unavailable slots, and has a deterministic tie-break.
    {
        UnsignedInt table[PRIVATE_VOTE_WORDS]={0,0,0,7};
        for(int i=0;i<3;++i){auto v=privateVote(table,i);v[0]=i==0?99:11;v[1]=7;v[2]=5;}
        int donors[MAX_SLOTS]={};
        if(privateCandidateOrder(table,7,7,1,donors)!=3 || donors[0]!=1 || donors[1]!=2 || donors[2]!=0)return 2;
        if(privateCandidateOrder(table,7,5,1,donors)!=2 || donors[0]!=2 || donors[1]!=0)return 3;
        if(privateCandidateOrder(table,6,7,1,donors)!=2 || donors[0]!=1 || donors[1]!=2)return 4;
        if(privateCandidateOrder(table,3,3,0,donors)!=2 || donors[0]!=0 || donors[1]!=1)return 5;
        if(privateCandidateOrder(table,7,0,1,donors)!=0)return 6;
        std::puts("FALLBACK_CANDIDATE_ORDER_PASS");
    }
    unsigned cases=0,manualCases=0,decisionCases=0;
    for(unsigned roster=1;roster<256;++roster){
        int slots[8]={}, n=0;
        for(int i=0;i<8;i++)if(roster&(1u<<i))slots[n++]=i;
        if(n<2)continue;
        int combinations=1;
        for(int i=0;i<n;i++)combinations*=3;
        for(int code=0;code<combinations;code++){
            int group[8]={}, counts[3]={}, candidate=code;
            UnsignedInt table[PRIVATE_VOTE_WORDS]={0,0,0,roster};
            for(int i=0;i<n;i++){
                int label=candidate%3;candidate/=3;group[i]=label;++counts[label];
                auto vote=privateVote(table,slots[i]);
                vote[0]=51;vote[1]=71+(label==1);vote[2]=100+(label==2);
            }
            int expected=-1,agreeing=0,outlier=-1;
            bool fallback=false;
            for(int k=0;k<3;k++)if(counts[k]*2>n){
                agreeing=counts[k];
                for(int i=0;i<n;i++)if(group[i]==k){expected=slots[i];break;}
                if(n-agreeing==1)for(int i=0;i<n;i++)if(group[i]!=k)outlier=slots[i];
            }
            if(expected<0&&n==2){expected=slots[0];agreeing=1;fallback=true;}
            auto actual=privateSelectAuthority(table,n);
            if(actual.donor!=expected||actual.agreeing!=agreeing||actual.outlier!=outlier||actual.twoPlayerFallback!=fallback){
                std::fprintf(stderr,"Mismatch roster=%u assignment=%d\n",roster,code);return 1;
            }
            PrivateLanRecoveryConfig cfg;
            cfg.coordinatorSlot=slots[0];cfg.humanCount=n;
            for(int i=0;i<n;++i)cfg.peerIPs[slots[i]]=i+1;
            UnsignedInt abortChoice[8]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,81,PRIVATE_ABORT,MAX_SLOTS,roster,roster,MAX_SLOTS};
            auto aborted=actual;
            if(!privateValidateDecision(cfg,81,abortChoice)||!privateResolveDecisionAuthority(table,aborted,abortChoice))return 2;
            abortChoice[7]=slots[0];if(privateValidateDecision(cfg,81,abortChoice))return 3;
            decisionCases+=2;
            UnsignedInt rollbackChoice[8]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,81,PRIVATE_ROLLBACK,MAX_SLOTS,roster,roster,MAX_SLOTS};
            auto rolled=actual;
            bool canRollback=privateValidateDecision(cfg,81,rollbackChoice)&&privateResolveDecisionAuthority(table,rolled,rollbackChoice);
            if(canRollback!=(n>=3 && expected<0))return 7;
            rollbackChoice[7]=slots[0];if(privateValidateDecision(cfg,81,rollbackChoice))return 8;
            decisionCases+=2;
            for(int donor=-1;donor<=8;++donor){
                int index=-1,groupCount=0;
                for(int i=0;i<n;++i)if(slots[i]==donor){index=i;break;}
                bool representative=index>=0;
                if(index>=0){
                    groupCount=counts[group[index]];
                    for(int i=0;i<index;++i)if(group[i]==group[index])representative=false;
                }
                auto manual=privateManualAuthority(table,donor);
                if(manual.donor!=(representative?donor:-1) || manual.agreeing!=(representative?groupCount:0) || manual.outlier!=-1 || manual.twoPlayerFallback)return 4;
                ++manualCases;
                UnsignedInt choice[8]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,81,PRIVATE_RETRY,MAX_SLOTS,roster,roster,(UnsignedInt)donor};
                auto chosen=actual;
                bool valid=privateValidateDecision(cfg,81,choice)&&privateResolveDecisionAuthority(table,chosen,choice);
                bool expectedValid=expected>=0?donor==expected:representative;
                if(valid!=expectedValid || (valid && chosen.donor!=donor))return 5;
                ++decisionCases;
                if(expected<0 && representative){
                    for(int kick=0;kick<8;++kick){
                        if(!(roster&(1u<<kick)))continue;
                        choice[3]=PRIVATE_KICK;choice[4]=kick;choice[6]=roster&~(1u<<kick);
                        chosen=actual;
                        if(privateValidateDecision(cfg,81,choice)&&privateResolveDecisionAuthority(table,chosen,choice))return 6;
                        ++decisionCases;
                    }
                }
            }
            ++cases;
        }
    }
    unsigned historyCases=0;
    for(unsigned mask=1;mask<256;++mask){
        PrivateLanRecoveryConfig cfg;
        cfg.localSlot=-1;
        int last=-1;
        for(int i=0;i<8;++i)if(mask&(1u<<i)){
            if(cfg.localSlot<0)cfg.localSlot=i;
            cfg.peerIPs[i]=i+1;++cfg.humanCount;last=i;
        }
        if(cfg.humanCount<2)continue;
        UnsignedInt history[PRIVATE_HISTORY_TABLE_WORDS]={RECOVERY_MAGIC,RECOVERY_PROTOCOL,200,mask};
        UnsignedInt row[PRIVATE_HISTORY_WORDS]={100,123,456,7,mask,1,2,3,4,5,6,7,8};
        for(int i=0;i<8;++i)if(mask&(1u<<i))memcpy(privateHistoryRow(history,i),row,sizeof(row));
        if(!privateHistoryUnanimous(history) || !privateValidateHistory(cfg,200,history,row))return 9;
        ++historyCases;
        for(int k=0;k<PRIVATE_HISTORY_ENTRY_WORDS;++k){
            auto victim=privateHistoryRow(history,last);
            victim[k]^=1;
            if(privateHistoryUnanimous(history))return 10;
            victim[k]^=1;
            ++historyCases;
        }
        memset(privateHistoryRow(history,last),0,sizeof(row));
        if(privateHistoryUnanimous(history)||!privateValidateHistory(cfg,200,history,row))return 11;
        ++historyCases;
        memcpy(privateHistoryRow(history,last),row,sizeof(row));
        privateHistoryRow(history,last)[0]=200;
        if(privateValidateHistory(cfg,200,history,row))return 12;
        ++historyCases;
        memcpy(privateHistoryRow(history,last),row,sizeof(row));
        auto local=privateHistoryRow(history,cfg.localSlot);
        local[5]^=1;
        if(privateValidateHistory(cfg,200,history,row))return 13;
        ++historyCases;
        // Two complete candidates: newest wins. Every changed field of the
        // newer candidate must select the older exact candidate, not abort.
        UnsignedInt both[PRIVATE_HISTORY_WORDS]={100,123,456,7,mask,1,2,3,4,5,6,7,8,
                                                150,222,444,8,mask,9,10,11,12,13,14,15,16};
        for(int i=0;i<8;++i)if(mask&(1u<<i))memcpy(privateHistoryRow(history,i),both,sizeof(both));
        if(privateHistorySelection(history)!=1 || !privateValidateHistory(cfg,200,history,both))return 14;
        ++historyCases;
        for(int k=0;k<PRIVATE_HISTORY_ENTRY_WORDS;++k){
            auto entry=privateHistoryEntry(privateHistoryRow(history,last),1);
            entry[k]^=1;
            if(privateHistorySelection(history)!=0)return 15;
            entry[k]^=1;
            ++historyCases;
        }
        auto victim=privateHistoryRow(history,last);
        memset(privateHistoryEntry(victim,1),0,PRIVATE_HISTORY_ENTRY_WORDS*sizeof(UnsignedInt));
        if(privateHistorySelection(history)!=0)return 16;
        ++historyCases;
        memset(victim,0,sizeof(both));
        if(privateHistorySelection(history)!=-1)return 17;
        ++historyCases;
        for(int i=0;i<8;++i)if(mask&(1u<<i))memcpy(privateHistoryRow(history,i),both,sizeof(both));
        // Duplicate frame in both slots must be rejected even when signed.
        privateHistoryEntry(privateHistoryRow(history,last),1)[0]=100;
        if(privateValidateHistory(cfg,200,history,both))return 18;
        ++historyCases;
    }
    std::printf("PRIVATE_HISTORY_VALIDATION_PASS cases=%u\n",historyCases);
    std::printf("MAJORITY_SELECTION_EXHAUSTIVE_PASS cases=%u\n",cases);
    std::printf("MANUAL_AUTHORITY_EXHAUSTIVE_PASS groups=%u decisions=%u\n",manualCases,decisionCases);
    return 0;
}
"""
with tempfile.TemporaryDirectory(prefix="private-lan-consensus-") as temp:
    path=Path(temp)
    cpp=path/"consensus.cpp";cpp.write_text(program,encoding="utf-8")
    exe=path/"consensus.exe"
    subprocess.run([args.compiler,"-std=c++17","-O2",str(cpp),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
