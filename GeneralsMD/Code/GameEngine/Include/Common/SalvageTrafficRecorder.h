#pragma once

#include <cstddef>

// TheSuperHackers @feature Copilot 12/12/2026 Buffer opt-in, read-only incident samples without waiting for disk.
enum { SALVAGE_TRAFFIC_MAX_OBJECTS = 1024 };
enum { SALVAGE_TRAFFIC_GROUND_UNIT = 1048576 };

// TheSuperHackers @bugfix Copilot 12/12/2026 Preserve live entries behind expired hash collisions.
template <typename Entry, std::size_t N>
Entry *salvageTrafficFindSlot(Entry (&entries)[N],unsigned id,unsigned frame,unsigned Entry::*lastSeen)
{
    Entry *reusable=nullptr;
    for(std::size_t n=0;n<N;++n){
        Entry &entry=entries[(id+n)%N];
        if(entry.id==id)return &entry;
        if(!entry.id)return reusable?reusable:&entry;
        const unsigned seen=entry.*lastSeen;
        if(!reusable && (frame<seen || frame-seen>1800))reusable=&entry;
    }
    return reusable;
}

struct SalvageTrafficObject
{
    unsigned id;
    int owner, aiState, pathIndex, route, routeNext, routeDirection;
    unsigned flags, lastProgress, trafficWait;
    float x, y, z, heading, vx, vy, goalX, goalY;
    float majorRadius, minorRadius, height, boundingRadius;
    int geometry;
    unsigned decisionFrame, leader, blocker, decisionReason;
    float requestedSpeed, limitedSpeed;
    char type[64];
    int layer, blockedFrames, lastCommandSource, pathCellX, pathCellY, goalCellX, goalCellY;
    float desiredSpeed, maxLocomotorSpeed, vz, pathX, pathY, pathZ;
    unsigned aiBlockerCount, aiBlockerTruncated, aiBlockers[4], lastCollidee;
    float blockedSpeedLimit, bumpSpeedLimit;
    unsigned entranceDocker, entranceSource;
    float entranceX, entranceY, entranceZ;
    int temporaryState;
    unsigned goalObject;
    unsigned pathEventFrame, pathEventReasons;
    float pathEventX, pathEventY, pathEventZ;
    int currentCellType, goalGroundCellType;
    unsigned currentCellFlags, currentCellSurfaces, currentCellObstacle, currentCellOccupant, currentCellGoal;
    unsigned goalGroundCellFlags, goalGroundCellSurfaces, goalGroundCellObstacle, goalGroundCellOccupant, goalGroundCellGoal;
    unsigned locomotorSurfaces;
    unsigned commandEventFrame;
    int commandEventType, commandEventSource;
    unsigned recentBlockerCount, recentBlockerTruncated, recentBlockers[4], recentBlockerFrames[4];
    unsigned recentDecisionFrame, recentLeader, recentDecisionBlocker, recentDecisionReason;
    float recentRequestedSpeed, recentLimitedSpeed;
};

struct SalvageTrafficSample
{
    unsigned frame, count, scanned, scanTruncated, objectsTruncated, trackingDrops;
    unsigned incidentObject, queueDrops, utcLow, utcHigh, captureMicros, blockerDrops, decisionDrops, entranceDrops, entranceOverwrites;
    unsigned groundUnitsSeen, groundUnitsDropped, environmentDropped;
    unsigned pathEventDrops;
    unsigned commandEventDrops, commandEventOverwrites;
    unsigned blockerEventDrops;
    unsigned decisionEventOverwrites;
    unsigned pathEventOverwrites;
    SalvageTrafficObject objects[SALVAGE_TRAFFIC_MAX_OBJECTS];
};

bool salvageTrafficRecorderEnabled();
int salvageTrafficReserveObject(SalvageTrafficSample &sample, bool groundUnit, int &replaceIndex);
void salvageTrafficRecordPathEvent(unsigned id, unsigned frame, unsigned reasons, float x, float y, float z);
bool salvageTrafficReadPathEvent(unsigned id, unsigned frame, SalvageTrafficObject &object);
unsigned salvageTrafficPathEventDrops();
unsigned salvageTrafficPathEventOverwrites();
void salvageTrafficRecordCommandEvent(unsigned id, unsigned frame, int type, int source);
bool salvageTrafficReadCommandEvent(unsigned id, unsigned frame, SalvageTrafficObject &object);
unsigned salvageTrafficCommandEventDrops();
unsigned salvageTrafficCommandEventOverwrites();
// The simulation thread is the sole producer; the worker is the sole consumer.
bool salvageTrafficRecorderSubmit(const SalvageTrafficSample &sample, const char *userDataPath);
unsigned salvageTrafficRecorderFailure();
unsigned salvageTrafficRecorderFileError();
unsigned salvageTrafficRecorderDrops();
unsigned salvageTrafficRecorderIncidentState();
unsigned salvageTrafficRecorderIncidentFrame();
unsigned salvageTrafficRecorderIncidentObject();
void salvageTrafficRecorderNoteEnqueue(unsigned micros);
unsigned salvageTrafficRecorderEnqueuePeak();
void salvageTrafficRecordDecision(unsigned id, unsigned frame, unsigned leader, unsigned blocker,
                                  unsigned reason, float requestedSpeed, float limitedSpeed);
bool salvageTrafficReadDecision(unsigned id, unsigned frame, SalvageTrafficObject &object, bool *recentAvailable = nullptr);
unsigned salvageTrafficDecisionEventOverwrites();
void salvageTrafficResetDecisions();
void salvageTrafficRecordBlocker(unsigned id, unsigned frame, unsigned blocker);
bool salvageTrafficReadBlockers(unsigned id, unsigned frame, SalvageTrafficObject &object, bool *recentAvailable = nullptr);
void salvageTrafficNoteSample();
unsigned salvageTrafficBlockerDrops();
unsigned salvageTrafficBlockerEventDrops();
unsigned salvageTrafficDecisionDrops();
void salvageTrafficRecordEntrance(unsigned id, unsigned frame, unsigned docker,
                                  unsigned source, float x, float y, float z);
bool salvageTrafficReadEntrance(unsigned id, unsigned frame, SalvageTrafficObject &object);
unsigned salvageTrafficEntranceDrops();
unsigned salvageTrafficEntranceOverwrites();
void salvageTrafficSample();
