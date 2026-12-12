#include <cstdio>
#include "Common/SalvageTrafficRecorder.h"

bool salvageTelemetryEnabled() { return true; }
bool salvageTelemetryEmit(const char *, unsigned, const char *) { return true; }

int main()
{
    struct Track { unsigned id,lastSeen; };
    Track tracks[4]={};
    *salvageTrafficFindSlot(tracks,1,1,&Track::lastSeen)={1,1};
    *salvageTrafficFindSlot(tracks,5,2,&Track::lastSeen)={5,2};
    Track *track=salvageTrafficFindSlot(tracks,5,1802,&Track::lastSeen);
    if(track!=&tracks[2] || track->lastSeen!=2)return 6;
    *salvageTrafficFindSlot(tracks,9,1802,&Track::lastSeen)={9,1802};
    if(salvageTrafficFindSlot(tracks,5,1802,&Track::lastSeen)!=&tracks[2])return 7;
    *salvageTrafficFindSlot(tracks,13,1802,&Track::lastSeen)={13,1802};
    *salvageTrafficFindSlot(tracks,17,1802,&Track::lastSeen)={17,1802};
    if(salvageTrafficFindSlot(tracks,21,1802,&Track::lastSeen))return 8;
    if(!salvageTrafficFindSlot(tracks,21,3603,&Track::lastSeen))return 9;

    SalvageTrafficObject object={};
    bool recent=false;
    salvageTrafficResetDecisions();

    // Each pair hashes to the same slot; only the first entry expires.
    salvageTrafficRecordPathEvent(1,1,1,0,0,0);
    salvageTrafficRecordPathEvent(2049,2,2,0,0,0);
    salvageTrafficRecordPathEvent(2049,1802,4,0,0,0);
    salvageTrafficRecordPathEvent(2049,1803,8,0,0,0);
    if(!salvageTrafficReadPathEvent(2049,1803,object) ||
       object.pathEventFrame!=1803 || object.pathEventReasons!=8)return 1;

    salvageTrafficRecordCommandEvent(1,1,1,0);
    salvageTrafficRecordCommandEvent(2049,2,2,0);
    salvageTrafficRecordCommandEvent(2049,1802,3,0);
    if(salvageTrafficCommandEventOverwrites()!=1 ||
       !salvageTrafficReadCommandEvent(2049,1802,object) ||
       object.commandEventType!=3)return 2;

    salvageTrafficRecordDecision(1,1,0,0,0,0,0);
    salvageTrafficRecordDecision(2049,2,0,0,0,0,0);
    salvageTrafficRecordDecision(2049,1802,77,0,0,0,0);
    if(salvageTrafficDecisionEventOverwrites()!=1 ||
       !salvageTrafficReadDecision(2049,1802,object,&recent) ||
       !recent || object.leader!=77)return 3;

    salvageTrafficRecordBlocker(1,1,10);
    salvageTrafficRecordBlocker(2049,1801,20);
    salvageTrafficRecordBlocker(2049,1802,30);
    salvageTrafficReadBlockers(2049,1802,object,&recent);
    if(!recent || object.recentBlockerCount!=2 ||
       object.recentBlockers[0]!=20 || object.recentBlockers[1]!=30)return 4;

    salvageTrafficRecordEntrance(1,1,1,1,0,0,0);
    salvageTrafficRecordEntrance(1025,2,2,1,0,0,0);
    salvageTrafficRecordEntrance(1025,1802,3,1,0,0,0);
    salvageTrafficRecordEntrance(1025,1802,4,1,0,0,0);
    if(salvageTrafficEntranceOverwrites()!=1 ||
       !salvageTrafficReadEntrance(1025,1802,object) ||
       object.entranceDocker!=4)return 5;

    salvageTrafficResetDecisions();
    salvageTrafficRecordCommandEvent(1,1,1,0);
    salvageTrafficRecordCommandEvent(8193,1801,2,0);
    salvageTrafficRecordCommandEvent(16385,1802,3,0);
    if(!salvageTrafficReadCommandEvent(8193,1802,object) || object.commandEventType!=2 ||
       !salvageTrafficReadCommandEvent(16385,1802,object) || object.commandEventType!=3 ||
       salvageTrafficReadCommandEvent(1,1802,object))return 10;

    salvageTrafficRecordPathEvent(1,1,1,0,0,0);
    salvageTrafficRecordPathEvent(8193,1801,2,0,0,0);
    salvageTrafficRecordPathEvent(16385,1802,3,0,0,0);
    if(!salvageTrafficReadPathEvent(8193,1802,object) || object.pathEventReasons!=2 ||
       !salvageTrafficReadPathEvent(16385,1802,object) || object.pathEventReasons!=3)return 12;

    salvageTrafficRecordDecision(1,1,1,0,0,0,0);
    salvageTrafficRecordDecision(8193,1801,2,0,0,0,0);
    salvageTrafficRecordDecision(16385,1802,3,0,0,0,0);
    salvageTrafficReadDecision(8193,1802,object,&recent);
    if(!recent || object.recentLeader!=2 ||
       !salvageTrafficReadDecision(16385,1802,object) || object.leader!=3)return 13;

    salvageTrafficRecordBlocker(1,1,1);
    salvageTrafficRecordBlocker(8193,1801,2);
    salvageTrafficRecordBlocker(16385,1802,3);
    salvageTrafficReadBlockers(8193,1802,object,&recent);
    if(!recent || object.recentBlockerCount!=1 || object.recentBlockers[0]!=2 ||
       !salvageTrafficReadBlockers(16385,1802,object) || object.aiBlockers[0]!=3)return 14;

    salvageTrafficRecordEntrance(1,1,1,1,0,0,0);
    salvageTrafficRecordEntrance(8193,1801,2,1,0,0,0);
    salvageTrafficRecordEntrance(16385,1802,3,1,0,0,0);
    if(!salvageTrafficReadEntrance(8193,1801,object) || object.entranceDocker!=2 ||
       !salvageTrafficReadEntrance(16385,1802,object) || object.entranceDocker!=3)return 15;

    salvageTrafficResetDecisions();
    if(salvageTrafficReadCommandEvent(8193,1802,object))return 11;

    salvageTrafficRecordPathEvent(42,1,1,0,0,0);
    salvageTrafficRecordPathEvent(42,2,2,0,0,0);
    salvageTrafficRecordPathEvent(42,3,4,0,0,0);
    if(salvageTrafficPathEventOverwrites()!=2)return 16;
    salvageTrafficNoteSample();
    salvageTrafficRecordPathEvent(42,7,8,0,0,0);
    if(salvageTrafficPathEventOverwrites()!=2 ||
       !salvageTrafficReadPathEvent(42,7,object) ||
       object.pathEventReasons!=8)return 17;
    salvageTrafficResetDecisions();
    if(salvageTrafficPathEventOverwrites()!=0)return 18;

    puts("event caches retain colliding live entries after expiration");
    return 0;
}
