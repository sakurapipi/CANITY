/* Real P6 checkpoint copies + checksummed synthetic parity extension faults.
 * This tests the pure cloud/local admission contract, not runtime simulation. */
#include "save.h"
#include "save_format.h"
#include "station_combat_p6.h"
#include "airlock_effects_p6.h"
#include <stdio.h>
static int n,failed;
#define CHECK(x) do{++n;if(!(x)){++failed;fprintf(stderr,"parity wire FAIL line %d %s\n",__LINE__,#x);}}while(0)
typedef struct {unsigned char *raw;int size;SaveBlob blob;AirStationWireP6 air;} Fixture;
static int load(const char *path,Fixture *f){
    FILE *file=fopen(path,"rb");if(!file)return 0;
    f->raw=malloc(SAVE_MAX_FILE_BYTES);if(!f->raw){fclose(file);return 0;}
    f->size=(int)fread(f->raw,1,SAVE_MAX_FILE_BYTES,file);fclose(file);
    if(SaveValidateStatus(f->raw,(size_t)f->size)!=1 || f->size<20)return 0;
    const void *body;int size;
    if(!SaveContainerFind(f->raw+sizeof(SaveEnvelope),f->size-(int)sizeof(SaveEnvelope),SC_LEGACY29,&body,&size)||size!=sizeof f->blob)return 0;
    memcpy(&f->blob,body,sizeof f->blob);
    if(!SaveContainerFind(f->raw+sizeof(SaveEnvelope),f->size-(int)sizeof(SaveEnvelope),SC_P6_STATION,&body,&size)||size!=sizeof f->air)return 0;
    memcpy(&f->air,body,sizeof f->air);return AirP6CompatibleSave(&f->air,&f->blob);
}
static int check(const Fixture *f,const AirP6FlightWire *flight,unsigned fsize,unsigned fschema,
                 const AirP6EffectWire *effect,unsigned esize,unsigned eschema,int omitStation){
    SaveChunkDesc desc[SAVE_MAX_CHUNKS];const void *bodies[SAVE_MAX_CHUNKS];
    const unsigned char *pay=f->raw+sizeof(SaveEnvelope);int len=f->size-(int)sizeof(SaveEnvelope);
    int count=SaveContainerCount(pay,len),num=0;
    if(count<1||count+2>SAVE_MAX_CHUNKS)return 99;
    for(int i=0;i<count;i++){
        SaveChunkDesc d;const void *b;if(!SaveContainerAt(pay,len,i,&d,&b))return 99;
        if(omitStation&&d.id==SC_P6_STATION)continue;
        if(d.id==SC_P6_FLIGHTS||d.id==SC_P6_STATION_EFFECTS)return 99;
        desc[num]=d;bodies[num++]=b;
    }
    if(flight){desc[num]=(SaveChunkDesc){SC_P6_FLIGHTS,(unsigned short)fschema,fsize};bodies[num++]=flight;}
    if(effect){desc[num]=(SaveChunkDesc){SC_P6_STATION_EFFECTS,(unsigned short)eschema,esize};bodies[num++]=effect;}
    size_t cap=(size_t)f->size+sizeof *flight+sizeof *effect+2*sizeof(SaveChunkDesc);
    unsigned char *out=malloc(cap);if(!out)return 99;
    SaveEnvelope h;memcpy(&h,f->raw,sizeof h);
    int packed=SaveContainerPack(desc,bodies,num,out+sizeof h,(int)(cap-sizeof h),NULL);
    if(packed<=0){free(out);return 99;}
    SaveEnvelopeSeal(&h,out+sizeof h,packed,h.stamp);memcpy(out,&h,sizeof h);
    int status=SaveValidateStatus(out,(size_t)packed+sizeof h);free(out);return status;
}
static AirP6FlightWire flight(const Fixture *f){
    AirP6FlightWire w={0};w.version=1;w.floor=(uint32_t)f->blob.level;w.roomSeed=f->blob.roomSeed;w.region=AIR_P6_EAST;
    w.flight[0]=(AirP6FlightRecord){1,1,0,2.5f,2.4f,.8f,3.f,0,0,1.f,.1f,.6f};return w;
}
static AirP6EffectWire effect(const Fixture *f){
    AirP6EffectWire w={0};w.version=1;w.floor=(uint32_t)f->blob.level;w.seed=(uint32_t)f->blob.roomSeed;w.region=AIR_P6_EAST;
    w.zones[0]=(AirP6EffectRecord){3,0,2.5f,2.4f,1.2f,2.f,0};
    w.zones[1]=(AirP6EffectRecord){6,5,2.4f,2.4f,3.f,1.f,.5f};
    w.zones[2]=(AirP6EffectRecord){16,25,3.0f,2.4f,1.f,.5f,0.f};
    if(f->blob.protocolRunSave.role==1||f->blob.protocolRunSave.role==2)
        w.role=(AirP6RoleRecord){.role=(uint32_t)f->blob.protocolRunSave.role,.x=3.f,.y=2.f,.dx=1.f,.dy=0,.ttl=1.f};
    w.phasePlaced=1;w.phaseX=4.f;w.phaseY=2.4f;w.phaseCast=.3f;w.contact[1]=.1f;return w;
}
#define VALID(f,w,e) check((f),(w),sizeof(AirP6FlightWire),1,(e),sizeof(AirP6EffectWire),1,0)
#define BAD SAVE_ERR_CANDIDATE
int main(int argc,char **argv){
    if(argc!=4)return 2;
    Fixture out={0},entry={0},ready={0};
    CHECK(load(argv[1],&out)&&out.blob.v49.phase==AIR_OUT&&out.air.region==AIR_P6_MAZE);
    CHECK(load(argv[2],&entry)&&entry.blob.v49.phase==AIR_ENTRY&&entry.air.region==AIR_P6_EAST);
    CHECK(load(argv[3],&ready)&&ready.blob.v49.phase==AIR_READY);
    if(failed)return 1;
    AirP6FlightWire f=flight(&out),f0=f;AirP6EffectWire e=effect(&out),e0=e;
    CHECK(VALID(&out,NULL,NULL)==1);CHECK(VALID(&out,&f,NULL)==1);CHECK(VALID(&out,NULL,&e)==1);CHECK(VALID(&out,&f,&e)==1);
    CHECK(check(&out,&f,sizeof f-1,1,NULL,0,0,0)==BAD);CHECK(check(&out,&f,sizeof f,2,NULL,0,0,0)==SAVE_ERR_SCHEMA);
    CHECK(check(&out,NULL,0,0,&e,sizeof e-1,1,0)==BAD);CHECK(check(&out,NULL,0,0,&e,sizeof e,2,0)==SAVE_ERR_SCHEMA);
    CHECK(check(&out,&f,sizeof f,1,&e,sizeof e,1,1)==BAD);
    f=f0;f.floor++;CHECK(VALID(&out,&f,NULL)==BAD);f=f0;f.roomSeed^=1;CHECK(VALID(&out,&f,NULL)==BAD);
    f=f0;f.region=AIR_P6_WEST;CHECK(VALID(&out,&f,NULL)==BAD);f=f0;f.flight[0].item=9;CHECK(VALID(&out,&f,NULL)==1);f=f0;f.flight[0].item=10;CHECK(VALID(&out,&f,NULL)==BAD);
    f=f0;f.flight[0].x=NAN;CHECK(VALID(&out,&f,NULL)==BAD);f=f0;f.flight[0].y=1.2f;CHECK(VALID(&out,&f,NULL)==BAD);f=f0;f.flight[0].z=2.f;CHECK(VALID(&out,&f,NULL)==BAD);
    f=f0;f.flight[0].age=INFINITY;CHECK(VALID(&out,&f,NULL)==BAD);f=f0;f.flight[0].hitMask=1024;CHECK(VALID(&out,&f,NULL)==BAD);
    f=f0;f.flight[0].life=0;CHECK(VALID(&out,&f,NULL)==BAD);f=f0;f.flight[1].x=1.f;CHECK(VALID(&out,&f,NULL)==BAD);
    f=f0;memset(f.flight,0,sizeof f.flight);CHECK(VALID(&out,&f,NULL)==BAD);
    e=e0;e.floor++;CHECK(VALID(&out,NULL,&e)==BAD);e=e0;e.seed^=1;CHECK(VALID(&out,NULL,&e)==BAD);
    e=e0;e.region=AIR_P6_MAZE;CHECK(VALID(&out,NULL,&e)==BAD);e=e0;e.zones[0].itemCode=99;CHECK(VALID(&out,NULL,&e)==BAD);
    e=e0;e.zones[0].y=INFINITY;CHECK(VALID(&out,NULL,&e)==BAD);e=e0;e.zones[0].x=1.f;CHECK(VALID(&out,NULL,&e)==BAD);e=e0;e.zones[0].y=1.2f;CHECK(VALID(&out,NULL,&e)==BAD);e=e0;e.zones[0].flags=1;CHECK(VALID(&out,NULL,&e)==BAD);
    e=e0;e.zones[1].flags=7;CHECK(VALID(&out,NULL,&e)==BAD);e=e0;e.zones[2].flags=UINT32_MAX;CHECK(VALID(&out,NULL,&e)==BAD);
    e=e0;e.role.role=3;CHECK(VALID(&out,NULL,&e)==BAD);
    AirP6EffectWire roleWire=e0;roleWire.role=(AirP6RoleRecord){.role=2,.x=3.f,.y=2.f,.dx=1.f,.ttl=0,.tail=.5f};
    CHECK(AirP6EffectValidate(&roleWire)); /* valid local Lumen tail only for a real Lumen traveler */
    CHECK(VALID(&out,NULL,&roleWire)==(out.blob.protocolRunSave.role==2?1:BAD));
    e=roleWire;e.role.dx=0;CHECK(!AirP6EffectValidate(&e));
    e=roleWire;e.role.redirected=1024;CHECK(!AirP6EffectValidate(&e));
    e=roleWire;e.role.tail=0;CHECK(!AirP6EffectValidate(&e));
    e=e0;e.contact[1]=NAN;CHECK(VALID(&out,NULL,&e)==BAD);e=e0;e.phaseCast=.81f;CHECK(VALID(&out,NULL,&e)==BAD);
    e=e0;e.phaseY=0;CHECK(VALID(&out,NULL,&e)==BAD);e=e0;e.phaseY=3.5f;CHECK(VALID(&out,NULL,&e)==BAD);e=e0;memset(e.zones,0,sizeof e.zones);memset(&e.role,0,sizeof e.role);e.phasePlaced=0;e.phaseX=e.phaseY=e.phaseCast=0;CHECK(VALID(&out,NULL,&e)==BAD);
    /* Heart rhythm repeats at F7 and F15; only phase placement is barred. */
    f=f0;f.floor=7;f.flight[0].item=6;CHECK(!AirP6FlightValidate(&f));
    f.floor=15;CHECK(!AirP6FlightValidate(&f));f.flight[0].item=1;CHECK(AirP6FlightValidate(&f));
    e=e0;e.floor=7;CHECK(!AirP6EffectValidate(&e));e.floor=15;CHECK(!AirP6EffectValidate(&e));
    e.phasePlaced=0;e.phaseX=e.phaseY=e.phaseCast=0;CHECK(AirP6EffectValidate(&e));
    f=flight(&entry);e=effect(&entry);CHECK(VALID(&entry,&f,&e)==1);
    f=flight(&ready);e=effect(&ready);CHECK(VALID(&ready,&f,NULL)==BAD);CHECK(VALID(&ready,NULL,&e)==BAD);CHECK(VALID(&ready,NULL,NULL)==1);
    free(out.raw);free(entry.raw);free(ready.raw);
    printf("P6 parity independent chunk pure admission: %d/%d\n",n-failed,n);return !!failed;
}
