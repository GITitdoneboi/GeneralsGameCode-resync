#include "PreRTS.h"
#include "Common/SalvageTrafficRecorder.h"
#include "Common/SalvageTelemetry.h"

#include <cstdio>
#include <cstring>
#include <cstddef>

namespace {
// TheSuperHackers @performance Copilot 12/12/2026 Publish samples without producer/worker lock contention.
// One ring slot stays empty; interlocked index publication protects the copied samples.
const unsigned QUEUE_SIZE=5, HISTORY_SIZE=151, MAX_INCIDENTS=4;
struct Recorder {
    HANDLE wake;
    SalvageTrafficSample queue[QUEUE_SIZE];
    volatile LONG read,write;
    volatile LONG dropped,failed,fileError,incidentState,incidentFrame,incidentObject,enqueuePeak;
    char directory[MAX_PATH];
};
static Recorder recorder={};
static volatile LONG state=0;
struct Decision { unsigned id,frame,leader,blocker,reason;float requested,limited;unsigned generation; };
static Decision decisions[2048]={};
struct Blockers {
    unsigned id,frame,count,truncated,ids[4];
    unsigned generation,recentCount,recentTruncated,recentIds[4],recentFrames[4];
};
static Blockers blockers[2048]={};
static unsigned sampleGeneration=1,blockerEventDrops=0,decisionEventOverwrites=0;
struct Entrance { unsigned id,frame,docker,source;float x,y,z; };
static Entrance entrances[1024]={};
struct PathEvent { unsigned id,frame,reasons;float x,y,z;unsigned generation; };
static PathEvent pathEvents[2048]={};
struct CommandEvent { unsigned id,frame;int type,source; };
static CommandEvent commandEvents[2048]={};
static unsigned blockerDrops=0,decisionDrops=0,entranceDrops=0,entranceOverwrites=0,pathEventDrops=0,pathEventOverwrites=0,commandEventDrops=0,commandEventOverwrites=0;

// TheSuperHackers @performance Copilot 12/12/2026 Avoid probing full event caches for IDs not present.
enum { EVENT_BUCKETS=8192 };
enum { EVENT_PATH, EVENT_COMMAND, EVENT_DECISION, EVENT_BLOCKER, EVENT_ENTRANCE, EVENT_KINDS };
static unsigned short eventPresence[EVENT_KINDS][EVENT_BUCKETS]={};

static void replaceEventId(unsigned kind,unsigned oldId,unsigned newId)
{
    if(oldId==newId)return;
    if(oldId)--eventPresence[kind][oldId%EVENT_BUCKETS];
    if(newId)++eventPresence[kind][newId%EVENT_BUCKETS];
}

static bool eventMayExist(unsigned kind,unsigned id)
{
    return id && eventPresence[kind][id%EVENT_BUCKETS]!=0;
}

struct FileHeader {
    char magic[8];
    unsigned version,recordSize,incidentFrame,incidentObject,preSamples,checkpointStatus;
};

static void report(const char *event,unsigned frame,unsigned code)
{
    char data[256];
    snprintf(data,sizeof(data),"{\"event\":\"%s\",\"code\":%u}",event,code);
    salvageTelemetryEmit("movement",frame,data);
}

static unsigned ioError()
{
    const unsigned error=GetLastError();
    const unsigned code=error ? error : ERROR_WRITE_FAULT;
    InterlockedExchange(&recorder.fileError,code);
    return code;
}

static size_t sampleBytes(unsigned count)
{
    return offsetof(SalvageTrafficSample,objects)+sizeof(SalvageTrafficObject)*count;
}

// TheSuperHackers @bugfix Copilot 12/12/2026 Avoid CRT file shutdown races in the background writer.
static bool writeBytes(HANDLE out,const void *data,DWORD size)
{
    const unsigned char *p=static_cast<const unsigned char *>(data);
    while(size){
        DWORD written=0;
        if(!WriteFile(out,p,size,&written,nullptr))return false;
        if(!written){SetLastError(ERROR_WRITE_FAULT);return false;}
        p+=written;size-=written;
    }
    return true;
}

// TheSuperHackers @performance Copilot 12/12/2026 Omit unused object slots from each asynchronous incident record.
static bool writeSample(HANDLE out,const SalvageTrafficSample &sample)
{
    if(sample.count>SALVAGE_TRAFFIC_MAX_OBJECTS){SetLastError(ERROR_INVALID_DATA);return false;}
    return writeBytes(out,&sample,(DWORD)offsetof(SalvageTrafficSample,objects)) &&
        writeBytes(out,sample.objects,(DWORD)(sizeof(sample.objects[0])*sample.count));
}

static DWORD WINAPI worker(void *)
{
    SalvageTrafficSample *history=static_cast<SalvageTrafficSample *>(
        VirtualAlloc(nullptr,sizeof(SalvageTrafficSample)*HISTORY_SIZE,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    SalvageTrafficSample *sample=static_cast<SalvageTrafficSample *>(
        VirtualAlloc(nullptr,sizeof(SalvageTrafficSample),MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    if(!history || !sample){
        if(history)VirtualFree(history,0,MEM_RELEASE);
        if(sample)VirtualFree(sample,0,MEM_RELEASE);
        InterlockedExchange(&recorder.failed,ERROR_NOT_ENOUGH_MEMORY);
        report("traffic_recorder_start_failed",0,ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }
    unsigned next=0,count=0,endFrame=0,incidents=0,lastFrame=0;
    HANDLE out=INVALID_HANDLE_VALUE;
    for(;;)
    {
        WaitForSingleObject(recorder.wake,50);
        for(;;)
        {
            const unsigned read=(unsigned)InterlockedCompareExchange(&recorder.read,0,0);
            const unsigned write=(unsigned)InterlockedCompareExchange(&recorder.write,0,0);
            if(read==write)break;
            // TheSuperHackers @performance Copilot 12/12/2026 Copy only populated slots in the bounded history.
            memcpy(sample,&recorder.queue[read],sampleBytes(recorder.queue[read].count));
            InterlockedExchange(&recorder.read,(LONG)((read+1)%QUEUE_SIZE));
            if(lastFrame && sample->frame<lastFrame){
                if(out!=INVALID_HANDLE_VALUE){
                    const bool error=!CloseHandle(out);out=INVALID_HANDLE_VALUE;
                    if(error){const unsigned code=ioError();InterlockedExchange(&recorder.incidentState,3);report("traffic_record_close_failed",sample->frame,code);}
                    else InterlockedExchange(&recorder.incidentState,4);
                    report("traffic_record_frame_reset",sample->frame,0);
                }else{
                    InterlockedExchange(&recorder.incidentState,0);
                    InterlockedExchange(&recorder.incidentFrame,0);
                    InterlockedExchange(&recorder.incidentObject,0);
                }
                next=count=endFrame=0;
            }
            lastFrame=sample->frame;
            memcpy(&history[next],sample,sampleBytes(sample->count));
            next=(next+1)%HISTORY_SIZE;
            if(count<HISTORY_SIZE)++count;
            if(out!=INVALID_HANDLE_VALUE && endFrame)
            {
                if(!writeSample(out,*sample)){
                    const unsigned code=ioError();
                    CloseHandle(out);out=INVALID_HANDLE_VALUE;endFrame=0;
                    InterlockedExchange(&recorder.incidentState,3);
                    report("traffic_record_write_failed",sample->frame,code);
                }else if(sample->frame>=endFrame){
                    const bool error=!CloseHandle(out);out=INVALID_HANDLE_VALUE;
                    const unsigned code=error?ioError():0;
                    endFrame=0;
                    InterlockedExchange(&recorder.incidentState,error?3:2);
                    report(error?"traffic_record_close_failed":"traffic_record_complete",sample->frame,code);
                }
            }
            if(out==INVALID_HANDLE_VALUE && !endFrame && sample->incidentObject && incidents<MAX_INCIDENTS)
            {
                char path[MAX_PATH];
                SYSTEMTIME now;GetSystemTime(&now);
                const int length=snprintf(path,sizeof(path),"%s\\traffic-incident-%04u%02u%02u-%02u%02u%02u-%03u-p%lu-%u.bin",
                    recorder.directory,now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond,
                    now.wMilliseconds,(unsigned long)GetCurrentProcessId(),incidents);
                ++incidents;
                InterlockedExchange(&recorder.incidentFrame,sample->frame);
                InterlockedExchange(&recorder.incidentObject,sample->incidentObject);
                if(length<=0 || length>=sizeof(path)){
                    InterlockedExchange(&recorder.fileError,ERROR_BUFFER_OVERFLOW);
                    InterlockedExchange(&recorder.incidentState,3);
                    report("traffic_record_path_too_long",sample->frame,ERROR_BUFFER_OVERFLOW);
                    continue;
                }
                out=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
                if(out==INVALID_HANDLE_VALUE){const unsigned code=ioError();InterlockedExchange(&recorder.incidentState,3);report("traffic_record_open_failed",sample->frame,code);continue;}
                FileHeader header={{'S','A','L','V','T','R','F','1'},14,sizeof(*sample),
                                   sample->frame,sample->incidentObject,count,0};
                bool ok=writeBytes(out,&header,(DWORD)sizeof(header));
                for(unsigned i=0;ok && i<count;++i)
                    ok=writeSample(out,history[(next+HISTORY_SIZE-count+i)%HISTORY_SIZE]);
                if(!ok){
                    const unsigned code=ioError();
                    CloseHandle(out);out=INVALID_HANDLE_VALUE;
                    InterlockedExchange(&recorder.incidentState,3);
                    report("traffic_record_write_failed",sample->frame,code);
                }else{
                    endFrame=sample->frame+30*30;
                    InterlockedExchange(&recorder.incidentState,1);
                    report("traffic_record_started",sample->frame,0);
                }
            }else if(out==INVALID_HANDLE_VALUE && sample->incidentObject && incidents>=MAX_INCIDENTS){
                InterlockedExchange(&recorder.incidentState,5);
                report("traffic_record_capacity_reached",sample->frame,MAX_INCIDENTS);
            }
        }
    }
}
}

bool salvageTrafficRecorderEnabled()
{
    static volatile LONG configured=0;
    LONG cached=InterlockedCompareExchange(&configured,0,0);
    if(cached)return cached==1 && salvageTelemetryEnabled();
    char enabled[8]={};
    const bool requested=GetEnvironmentVariableA("GENERALS_SALVAGE_TRAFFIC_RECORDER_PROTOTYPE",enabled,sizeof(enabled)) &&
        strcmp(enabled,"1")==0;
    InterlockedExchange(&configured,requested?1:-1);
    return requested && salvageTelemetryEnabled();
}

int salvageTrafficReserveObject(SalvageTrafficSample &sample,bool groundUnit,int &replaceIndex)
{
    if(groundUnit)++sample.groundUnitsSeen;
    if(sample.count<SALVAGE_TRAFFIC_MAX_OBJECTS)return sample.count++;
    sample.objectsTruncated=1;
    if(groundUnit){
        while(replaceIndex>=0 && (sample.objects[replaceIndex].flags&SALVAGE_TRAFFIC_GROUND_UNIT))--replaceIndex;
        if(replaceIndex>=0){++sample.environmentDropped;return replaceIndex--;}
        ++sample.groundUnitsDropped;
    }else ++sample.environmentDropped;
    return -1;
}

void salvageTrafficRecordPathEvent(unsigned id,unsigned frame,unsigned reasons,float x,float y,float z)
{
    PathEvent *entry=salvageTrafficFindSlot(pathEvents,id,frame,&PathEvent::frame);
    if(!entry){++pathEventDrops;return;}
    // TheSuperHackers @feature Copilot 12/12/2026 Report path observations replaced before sampling.
    if(entry->id==id && frame>=entry->frame && entry->generation==sampleGeneration)
        ++pathEventOverwrites;
    replaceEventId(EVENT_PATH,entry->id,id);
    *entry={id,frame,reasons,x,y,z,sampleGeneration};
}

bool salvageTrafficReadPathEvent(unsigned id,unsigned frame,SalvageTrafficObject &object)
{
    if(!eventMayExist(EVENT_PATH,id))return false;
    for(unsigned n=0;n<2048;++n){
        const PathEvent &entry=pathEvents[(id+n)%2048];
        if(entry.id==id && frame>=entry.frame && frame-entry.frame<=1800){
            object.pathEventFrame=entry.frame;object.pathEventReasons=entry.reasons;
            object.pathEventX=entry.x;object.pathEventY=entry.y;object.pathEventZ=entry.z;
            return true;
        }
        if(!entry.id)return false;
    }
    return false;
}

unsigned salvageTrafficPathEventDrops() { return pathEventDrops; }
unsigned salvageTrafficPathEventOverwrites() { return pathEventOverwrites; }

void salvageTrafficRecordCommandEvent(unsigned id,unsigned frame,int type,int source)
{
    CommandEvent *entry=salvageTrafficFindSlot(commandEvents,id,frame,&CommandEvent::frame);
    if(!entry){++commandEventDrops;return;}
    if(entry->id==id && frame>=entry->frame && frame-entry->frame<=1800)++commandEventOverwrites;
    replaceEventId(EVENT_COMMAND,entry->id,id);
    *entry={id,frame,type,source};
}

bool salvageTrafficReadCommandEvent(unsigned id,unsigned frame,SalvageTrafficObject &object)
{
    if(!eventMayExist(EVENT_COMMAND,id))return false;
    for(unsigned n=0;n<2048;++n){
        const CommandEvent &entry=commandEvents[(id+n)%2048];
        if(entry.id==id && frame>=entry.frame && frame-entry.frame<=1800){
            object.commandEventFrame=entry.frame;object.commandEventType=entry.type;
            object.commandEventSource=entry.source;
            return true;
        }
        if(!entry.id)return false;
    }
    return false;
}

unsigned salvageTrafficCommandEventDrops() { return commandEventDrops; }
unsigned salvageTrafficCommandEventOverwrites() { return commandEventOverwrites; }

void salvageTrafficRecordDecision(unsigned id,unsigned frame,unsigned leader,unsigned blocker,
                                  unsigned reason,float requestedSpeed,float limitedSpeed)
{
    Decision *entry=salvageTrafficFindSlot(decisions,id,frame,&Decision::frame);
    if(!entry){++decisionDrops;return;}
    if(entry->id==id && frame>=entry->frame && entry->generation==sampleGeneration)
        ++decisionEventOverwrites;
    replaceEventId(EVENT_DECISION,entry->id,id);
    *entry={id,frame,leader,blocker,reason,requestedSpeed,limitedSpeed,sampleGeneration};
}

// TheSuperHackers @feature Copilot 12/12/2026 Preserve the frame of patrol decisions between samples.
bool salvageTrafficReadDecision(unsigned id,unsigned frame,SalvageTrafficObject &object,bool *recentAvailable)
{
    if(recentAvailable)*recentAvailable=false;
    if(!eventMayExist(EVENT_DECISION,id))return false;
    for(unsigned n=0;n<2048;++n){
        const Decision &entry=decisions[(id+n)%2048];
        if(entry.id==id){
            if(recentAvailable && entry.generation==sampleGeneration &&
               frame>=entry.frame && frame-entry.frame<6){
                object.recentDecisionFrame=entry.frame;object.recentLeader=entry.leader;
                object.recentDecisionBlocker=entry.blocker;object.recentDecisionReason=entry.reason;
                object.recentRequestedSpeed=entry.requested;object.recentLimitedSpeed=entry.limited;
                *recentAvailable=true;
            }
            if(entry.frame==frame){
                object.decisionFrame=entry.frame;object.leader=entry.leader;object.blocker=entry.blocker;
                object.decisionReason=entry.reason;object.requestedSpeed=entry.requested;object.limitedSpeed=entry.limited;
                return true;
            }
            return false;
        }
        if(!entry.id)return false;
    }
    return false;
}

void salvageTrafficResetDecisions()
{
    memset(decisions,0,sizeof(decisions));
    memset(blockers,0,sizeof(blockers));
    memset(entrances,0,sizeof(entrances));
    memset(pathEvents,0,sizeof(pathEvents));
    memset(commandEvents,0,sizeof(commandEvents));
    memset(eventPresence,0,sizeof(eventPresence));
    blockerDrops=0;
    sampleGeneration=1;
    blockerEventDrops=0;
    decisionEventOverwrites=0;
    decisionDrops=0;
    entranceDrops=entranceOverwrites=0;
    pathEventDrops=pathEventOverwrites=0;
    commandEventDrops=0;
    commandEventOverwrites=0;
}

void salvageTrafficRecordBlocker(unsigned id,unsigned frame,unsigned blocker)
{
    Blockers *slot=salvageTrafficFindSlot(blockers,id,frame,&Blockers::frame);
    if(!slot){++blockerDrops;return;}
    Blockers &entry=*slot;
    if(entry.id!=id || frame<entry.frame){
        replaceEventId(EVENT_BLOCKER,entry.id,id);
        memset(&entry,0,sizeof(entry));entry.id=id;
    }
    if(entry.frame!=frame){entry.frame=frame;entry.count=entry.truncated=0;}
    if(entry.generation!=sampleGeneration){
        entry.generation=sampleGeneration;entry.recentCount=entry.recentTruncated=0;
    }
    unsigned i=0;
    for(;i<entry.recentCount && entry.recentIds[i]!=blocker;++i){}
    if(i<entry.recentCount)entry.recentFrames[i]=frame;
    else if(entry.recentCount<4){
        entry.recentIds[i]=blocker;entry.recentFrames[i]=frame;++entry.recentCount;
    }else{entry.recentTruncated=1;++blockerEventDrops;}
    for(unsigned i=0;i<entry.count;++i)if(entry.ids[i]==blocker)return;
    if(entry.count<4)entry.ids[entry.count++]=blocker;
    else entry.truncated=1;
}

// TheSuperHackers @feature Copilot 12/12/2026 Preserve the frame of blocker observations between samples.
bool salvageTrafficReadBlockers(unsigned id,unsigned frame,SalvageTrafficObject &object,bool *recentAvailable)
{
    if(recentAvailable){*recentAvailable=false;object.recentBlockerCount=object.recentBlockerTruncated=0;}
    if(!eventMayExist(EVENT_BLOCKER,id))return false;
    for(unsigned n=0;n<2048;++n){
        const Blockers &entry=blockers[(id+n)%2048];
        if(entry.id==id){
            if(recentAvailable && entry.generation==sampleGeneration){
                for(unsigned i=0;i<entry.recentCount;++i){
                    if(frame>=entry.recentFrames[i] && frame-entry.recentFrames[i]<6){
                        const unsigned index=object.recentBlockerCount++;
                        object.recentBlockers[index]=entry.recentIds[i];
                        object.recentBlockerFrames[index]=entry.recentFrames[i];
                    }
                }
                object.recentBlockerTruncated=entry.recentTruncated;
                *recentAvailable=object.recentBlockerCount!=0 || entry.recentTruncated!=0;
            }
            if(entry.frame==frame){
                object.aiBlockerCount=entry.count;object.aiBlockerTruncated=entry.truncated;
                memcpy(object.aiBlockers,entry.ids,sizeof(entry.ids));
                return true;
            }
            return false;
        }
        if(!entry.id)return false;
    }
    return false;
}

void salvageTrafficNoteSample()
{
    if(++sampleGeneration==0){
        memset(blockers,0,sizeof(blockers));memset(decisions,0,sizeof(decisions));
        memset(eventPresence[EVENT_BLOCKER],0,sizeof(eventPresence[EVENT_BLOCKER]));
        memset(eventPresence[EVENT_DECISION],0,sizeof(eventPresence[EVENT_DECISION]));sampleGeneration=1;
    }
}
unsigned salvageTrafficBlockerDrops() { return blockerDrops; }
unsigned salvageTrafficBlockerEventDrops() { return blockerEventDrops; }
unsigned salvageTrafficDecisionDrops() { return decisionDrops; }
unsigned salvageTrafficDecisionEventOverwrites() { return decisionEventOverwrites; }

void salvageTrafficRecordEntrance(unsigned id,unsigned frame,unsigned docker,unsigned source,float x,float y,float z)
{
    Entrance *entry=salvageTrafficFindSlot(entrances,id,frame,&Entrance::frame);
    if(!entry){++entranceDrops;return;}
    if(entry->id==id && entry->frame==frame)++entranceOverwrites;
    replaceEventId(EVENT_ENTRANCE,entry->id,id);
    *entry={id,frame,docker,source,x,y,z};
}

bool salvageTrafficReadEntrance(unsigned id,unsigned frame,SalvageTrafficObject &object)
{
    if(!eventMayExist(EVENT_ENTRANCE,id))return false;
    for(unsigned n=0;n<1024;++n){
        const Entrance &entry=entrances[(id+n)%1024];
        if(entry.id==id && entry.frame==frame){
            object.entranceDocker=entry.docker;object.entranceSource=entry.source;
            object.entranceX=entry.x;object.entranceY=entry.y;object.entranceZ=entry.z;
            return true;
        }
        if(!entry.id)return false;
    }
    return false;
}

unsigned salvageTrafficEntranceDrops() { return entranceDrops; }
unsigned salvageTrafficEntranceOverwrites() { return entranceOverwrites; }

unsigned salvageTrafficRecorderFailure()
{
    return (unsigned)InterlockedCompareExchange(&recorder.failed,0,0);
}

unsigned salvageTrafficRecorderFileError()
{
    return (unsigned)InterlockedCompareExchange(&recorder.fileError,0,0);
}

unsigned salvageTrafficRecorderDrops()
{
    return (unsigned)InterlockedCompareExchange(&recorder.dropped,0,0);
}

unsigned salvageTrafficRecorderIncidentState() {return (unsigned)InterlockedCompareExchange(&recorder.incidentState,0,0);}
unsigned salvageTrafficRecorderIncidentFrame() {return (unsigned)InterlockedCompareExchange(&recorder.incidentFrame,0,0);}
unsigned salvageTrafficRecorderIncidentObject() {return (unsigned)InterlockedCompareExchange(&recorder.incidentObject,0,0);}
void salvageTrafficRecorderNoteEnqueue(unsigned micros)
{
    LONG previous=InterlockedCompareExchange(&recorder.enqueuePeak,0,0);
    while(micros>(unsigned)previous){
        const LONG observed=InterlockedCompareExchange(&recorder.enqueuePeak,(LONG)micros,previous);
        if(observed==previous)break;
        previous=observed;
    }
}
unsigned salvageTrafficRecorderEnqueuePeak() {return (unsigned)InterlockedCompareExchange(&recorder.enqueuePeak,0,0);}

bool salvageTrafficRecorderSubmit(const SalvageTrafficSample &sample,const char *userDataPath)
{
    if(InterlockedCompareExchange(&recorder.failed,0,0))return false;
    if(sample.count>SALVAGE_TRAFFIC_MAX_OBJECTS){
        InterlockedExchange(&recorder.failed,ERROR_INVALID_DATA);
        return false;
    }
    LONG s=InterlockedCompareExchange(&state,1,0);
    if(s==0)
    {
        if(!userDataPath || strlen(userDataPath)>=sizeof(recorder.directory)){
            InterlockedExchange(&recorder.failed,ERROR_BUFFER_OVERFLOW);InterlockedExchange(&state,-1);return false;
        }
        memcpy(recorder.directory,userDataPath,strlen(userDataPath)+1);
        recorder.wake=CreateEventA(nullptr,FALSE,FALSE,nullptr);
        if(!recorder.wake){InterlockedExchange(&recorder.failed,GetLastError());InterlockedExchange(&state,-1);return false;}
        HANDLE thread=CreateThread(nullptr,0,worker,nullptr,0,nullptr);
        if(!thread){InterlockedExchange(&recorder.failed,GetLastError());CloseHandle(recorder.wake);InterlockedExchange(&state,-1);return false;}
        CloseHandle(thread);InterlockedExchange(&state,2);
    }else if(s!=2)return false;
    if(recorder.failed)return false;
    const unsigned write=(unsigned)InterlockedCompareExchange(&recorder.write,0,0);
    const unsigned next=(write+1)%QUEUE_SIZE;
    const unsigned read=(unsigned)InterlockedCompareExchange(&recorder.read,0,0);
    if(next==read){InterlockedIncrement(&recorder.dropped);return false;}
    SalvageTrafficSample &dest=recorder.queue[write];
    memcpy(&dest,&sample,sampleBytes(sample.count));
    dest.queueDrops=(unsigned)InterlockedCompareExchange(&recorder.dropped,0,0);
    InterlockedExchange(&recorder.write,(LONG)next);
    SetEvent(recorder.wake);
    return true;
}
