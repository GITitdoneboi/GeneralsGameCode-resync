#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstddef>
#include "Common/SalvageTrafficRecorder.h"

bool salvageTelemetryEnabled() { return true; }
bool salvageTelemetryEmit(const char *, unsigned, const char *) { return true; }

struct Header {
    char magic[8];
    unsigned version,recordSize,incidentFrame,incidentObject,preSamples,checkpointStatus;
};

static bool waitState(unsigned state)
{
    for(unsigned i=0;i<5000;++i){
        if(salvageTrafficRecorderIncidentState()==state)return true;
        if(salvageTrafficRecorderFailure())return false;
        Sleep(1);
    }
    return false;
}

static bool submit(SalvageTrafficSample &sample,const char *directory)
{
    for(unsigned i=0;i<5000;++i){
        if(salvageTrafficRecorderSubmit(sample,directory))return true;
        if(salvageTrafficRecorderFailure())return false;
        Sleep(1);
    }
    return false;
}

static int ordering(const char *directory)
{
    static SalvageTrafficSample sample={};
    unsigned rejected=0;
    const unsigned counts[]={0,1,32,SALVAGE_TRAFFIC_MAX_OBJECTS};
    for(unsigned i=1;i<=2000;++i){
        sample.frame=i*6;sample.count=sample.scanned=counts[i%4];sample.incidentObject=i==300?42:0;
        sample.pathEventOverwrites=i;
        for(unsigned j=0;j<sample.count;++j){
            sample.objects[j].id=sample.frame+j;
            sample.objects[j].goalObject=sample.frame^j;
        }
        if(i==300){
            if(!submit(sample,directory))return 1;
        }else if(!salvageTrafficRecorderSubmit(sample,directory))++rejected;
        Sleep(1);
    }
    if(!waitState(2) || salvageTrafficRecorderFailure())return 2;
    // The trigger retry can itself encounter a full queue.
    if(salvageTrafficRecorderDrops()<rejected)return 3;
    char pattern[MAX_PATH];
    snprintf(pattern,sizeof(pattern),"%s\\traffic-incident-*.bin",directory);
    WIN32_FIND_DATAA data={};
    HANDLE find=FindFirstFileA(pattern,&data);
    if(find==INVALID_HANDLE_VALUE)return 4;
    FindClose(find);
    char path[MAX_PATH];
    snprintf(path,sizeof(path),"%s\\%s",directory,data.cFileName);
    FILE *f=fopen(path,"rb");
    Header header={};
    if(!f || fread(&header,sizeof(header),1,f)!=1 || header.version!=14 ||
       header.preSamples!=151 || header.incidentFrame!=1800)return 5;
    unsigned records=0,last=0,lastDrops=0;
    for(;;){
        const size_t prefixSize=offsetof(SalvageTrafficSample,objects);
        const size_t bytes=fread(&sample,1,prefixSize,f);
        if(!bytes && feof(f))break;
        if(bytes!=prefixSize)return 6;
        if(sample.frame<=last || sample.frame%6 || sample.count!=counts[(sample.frame/6)%4] ||
           sample.pathEventOverwrites!=sample.frame/6 ||
           fread(sample.objects,sizeof(sample.objects[0]),sample.count,f)!=sample.count)return 6;
        if(records && (sample.queueDrops<lastDrops ||
           sample.queueDrops-lastDrops<(sample.frame-last)/6-1))return 9;
        for(unsigned j=0;j<sample.count;++j)
            if(sample.objects[j].id!=sample.frame+j ||
               sample.objects[j].goalObject!=(sample.frame^j))return 7;
        last=sample.frame;lastDrops=sample.queueDrops;++records;
    }
    fclose(f);
    printf("ordered records=%u dropped=%u\n",records,salvageTrafficRecorderDrops());
    return records?0:8;
}

static int invalid(const char *directory)
{
    static SalvageTrafficSample sample={};
    sample.count=SALVAGE_TRAFFIC_MAX_OBJECTS+1;
    if(salvageTrafficRecorderSubmit(sample,directory) ||
       salvageTrafficRecorderFailure()!=ERROR_INVALID_DATA)return 1;
    sample.count=0;
    if(salvageTrafficRecorderSubmit(sample,directory) ||
       salvageTrafficRecorderFailure()!=ERROR_INVALID_DATA)return 2;
    return 0;
}

static int lifecycle(const char *directory,bool exitUnderLoad)
{
    static SalvageTrafficSample sample={};
    sample.count=sample.scanned=32;sample.frame=6;sample.incidentObject=42;
    if(!submit(sample,directory) || !waitState(1))return 1;
    sample.incidentObject=0;sample.frame=12;
    unsigned accepted=0,rejected=0;
    for(unsigned i=0;i<10000;++i){
        if(salvageTrafficRecorderSubmit(sample,directory))++accepted;
        else ++rejected;
    }
    if(salvageTrafficRecorderDrops()!=rejected)return 2;
    if(exitUnderLoad){
        printf("shutdown under load: accepted=%u dropped=%u\n",accepted,rejected);
        return 0;
    }
    sample.frame=6;
    if(!submit(sample,directory) || !waitState(4))return 3;
    sample.frame=12;sample.incidentObject=43;
    if(!submit(sample,directory) || !waitState(1) ||
       salvageTrafficRecorderIncidentObject()!=43)return 4;
    sample.incidentObject=0;
    for(unsigned frame=18;frame<=912;frame+=6){
        sample.frame=frame;
        if(!submit(sample,directory))return 5;
        Sleep(2);
    }
    if(!waitState(2))return 6;
    printf("reset under load: accepted=%u dropped=%u\n",accepted,rejected);
    return 0;
}

static int fileError(const char *directory)
{
    char missing[MAX_PATH];
    const int length=snprintf(missing,sizeof(missing),"%s\\missing-subdirectory\\child",directory);
    if(length<0 || (size_t)length>=sizeof(missing))return 1;
    static SalvageTrafficSample sample={};
    sample.frame=6;sample.incidentObject=42;
    if(!submit(sample,missing) || !waitState(3) ||
       salvageTrafficRecorderFileError()!=ERROR_PATH_NOT_FOUND)return 2;
    sample.frame=12;sample.incidentObject=0;
    if(!submit(sample,missing) || salvageTrafficRecorderFailure())return 3;
    printf("file error: Windows code %u, collection continues\n",salvageTrafficRecorderFileError());
    return 0;
}

int main(int argc,char **argv)
{
    if(argc!=3)return 1;
    if(strcmp(argv[2],"order")==0)return ordering(argv[1]);
    if(strcmp(argv[2],"reset")==0)return lifecycle(argv[1],false);
    if(strcmp(argv[2],"exit")==0)return lifecycle(argv[1],true);
    if(strcmp(argv[2],"error")==0)return fileError(argv[1]);
    if(strcmp(argv[2],"invalid")==0)return invalid(argv[1]);
    return 1;
}
