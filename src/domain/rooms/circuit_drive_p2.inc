/* P2 lever input. Only a release edge can mint a latch. The legacy pull
   entry point consumes it once, keeping rewards and exit ownership in Update. */
typedef struct {
    int grip,waitUp,latch;
    unsigned stage[4];float cooling[4];
    float pressure[4],heat,motor,hum[3],spark,gate,guard;
} P2Drive;
static P2Drive drive;
static void resetDrive(void){
    drive=(P2Drive){.grip=-1,.latch=-1,.gate=1.f};
}
int CircuitBuffered(void){return CircuitIsolated() && (grid257.panel[3].recess&FUSE_LINK)!=0;}
int CircuitStep7(int i){return currentLevel==2 && CircuitIsolated() && (unsigned)i<4 && !breakerOpen && CircuitPanelReady(i)?(int)drive.stage[i]:-1;}
float CircuitCool7(int i){return CircuitStep7(i)>=0?drive.cooling[i]:0.f;}
static float contact7(int i){
    /* A new deterministic contact on each winding, common across all input devices. */
    unsigned k=((unsigned)grid257.start+(unsigned)i*7u+drive.stage[i]*3u)%5u;
    return .29f+.128f*k;
}
float CircuitLow(int i){if(CircuitStep7(i)>=0)return contact7(i)-.095f;return i!=CIRCUIT_MASTER?.72f:CircuitBuffered()?.73f:.76f;}
float CircuitHigh(int i){if(CircuitStep7(i)>=0)return contact7(i)+(i==CIRCUIT_MASTER&&CircuitBuffered()?.12f:.095f);return i!=CIRCUIT_MASTER?.92f:CircuitBuffered()?.93f:.90f;}
float CircuitPressure(int i){return CircuitIsolated() && (unsigned)i<4?drive.pressure[i]:0;}
float CircuitWarmup(void){return drive.heat;}
float CircuitSurge(void){return CircuitIsolated()?drive.spark:0;}
float CircuitGateLift(void){return !CircuitIsolated()?1.f:!breakerOpen?0.f:drive.gate;}
float CircuitGuardTravel(void){
    float u=drive.guard;
    return u*u*(3.f-2.f*u);
}
int CircuitNeedsRelease(void){return CircuitIsolated() && drive.waitUp;}
void CircuitCancelInput(void){
    if(!CircuitIsolated())return;
    if(drive.grip>=0){
        drive.waitUp=1;
        /* Losing focus or crossing a modal is never a successful release. */
        int i=drive.grip;
        drive.pressure[i]=fminf(drive.pressure[i],CircuitLow(i)-.06f);
    }
    drive.grip=drive.latch=-1;
    drive.motor=drive.heat=0;
}
void CircuitTick(float dt){
    if(!CircuitIsolated() || dt<=0)return;
    if(CircuitMasterReady() || breakerOpen)drive.guard=fminf(1,drive.guard+dt/.48f);
    if(breakerOpen)drive.gate=fminf(1,drive.gate+dt/1.15f);
    drive.spark=fmaxf(0,drive.spark-dt*3.6f);
    for(int i=0;i<4;i++){
        drive.cooling[i]=fmaxf(0.f,drive.cooling[i]-dt);
        if(drive.grip!=i && !CircuitPanelDone(i))
            drive.pressure[i]=fmaxf(0,drive.pressure[i]-.18f*dt);
        if(i>=3 || CircuitPanelDone(i) || posts[i]<0)continue;
        drive.hum[i]-=dt;
        if(drive.hum[i]<=0){
            float x=posts[i]%MAP_WIDTH+.5f,y=posts[i]/MAP_WIDTH+.5f;
            if(Dist2(posX,posY,x,y)<16.f)AudioPlayWorld(SFX_HUM,x,y,.30f,4.f,0);
            drive.hum[i]=1.04f+.13f*i;
        }
    }
}
static void driveNote(const char *msg){
    pickupMsg=msg;pickupMsgTimer=1.75f;uiDirty=1;
}
static void trip(int i){
    Relay257 r=grid257.panel[i];
    drive.pressure[i]=0;drive.spark=1;
    CircuitCancelInput();
    SpawnParticles(r.x,r.y,0);
    AudioPlayWorld(SFX_IMPACT,r.x,r.y,.8f,18,3);
    MakeActionNoise(posX,posY,i==CIRCUIT_MASTER && CircuitBuffered()?10.8f:18.f,NOISE_CRANK);
    driveNote(Tr("OVERLOAD / RELEASE AND RETRY","过载跳闸 / 松开后重试"));
}
int CircuitDrive(int i,int down,int useFuse,float dt){
    if(!CircuitIsolated())return 0;
    drive.latch=-1;
    if(drive.grip>=0 && (drive.grip!=i || !CircuitPanelReady(i)))CircuitCancelInput();
    if(!down){
        int held=drive.grip;
        int warmed=held!=CIRCUIT_MASTER || drive.heat>=1.f;
        drive.waitUp=0;drive.grip=-1;drive.motor=drive.heat=0;
        if(held<0 || held!=i || !CircuitPanelReady(i))return 0;
        float value=drive.pressure[i];
        if(!warmed || value<CircuitLow(i)){
            driveNote(Tr("EARLY / PRESSURE FALLING","松开过早 / 压力回落"));
            return 0;
        }
        if(value>CircuitHigh(i)){trip(i);return 0;}
        if(CircuitStep7(i)>=0 && drive.stage[i]<3){
            drive.pressure[i]=0;
            unsigned step=++drive.stage[i];
            if(step==2){
                drive.cooling[i]=15.f;drive.spark=1.f;
                SpawnParticles(grid257.panel[i].x,grid257.panel[i].y,0);
                MakeActionNoise(posX,posY,12.f,NOISE_CRANK);
                driveNote(Tr("50% / Fuse cooling 15s","50% / 保险过载 15秒"));
            }else driveNote(step==1?Tr("25% / Contact 1","25% / 第一段接通"):Tr("75% / Final contact","75% / 最后一段"));
            AudioPlayWorld(step==2?SFX_IMPACT:SFX_CRANK,grid257.panel[i].x,grid257.panel[i].y,.58f,9,2);
            return 0;
        }
        drive.latch=i;return 1;
    }
    /* Carrying an interaction from a cabinet or another panel cannot
       silently install a fuse, even with the sprint modifier held. */
    if(CircuitCool7(i)>0.f){drive.waitUp=1;return 0;}
    if(!CircuitPanelReady(i)){drive.waitUp=1;return 0;}
    if(drive.waitUp || dt<=0)return 0;
    Relay257 r=grid257.panel[i];
    if(drive.grip<0){
        drive.grip=i;
        if(i==CIRCUIT_MASTER){
            if(useFuse && !CircuitBuffered() && fusesHeld>0){
                --fusesHeld;grid257.panel[3].recess|=FUSE_LINK;
                driveNote(Tr("FUSE -1 / DAMPED","保险丝 -1 / 总闸降噪"));
            }
            MakeActionNoise(posX,posY,CircuitBuffered()?8.4f:14.f,NOISE_CRANK);
            AudioPlayWorld(SFX_HUM,r.x,r.y,CircuitBuffered()?.45f:.78f,14,2);
        }
    }
    if(i==CIRCUIT_MASTER && drive.heat<1){
        float warm=SkillOwned(SK_FUSE_LESS)?.65f:.85f;
        float used=fminf(dt,(1-drive.heat)*warm);
        drive.heat=fminf(1,drive.heat+used/warm);
        dt-=used;
        if(drive.heat<.99999f)return 0;
        drive.heat=1;
    }
    /* Integrate the linear then quadratic ramp analytically, including
       re-gripping after a partial decay. No frame-count based increments. */
    float p=drive.pressure[i];
    float time=p<=.5f?p*2.f:sqrtf(1.f+4.f*(p-.5f));
    time+=dt/(i==CIRCUIT_MASTER?1.24f:1.10f);
    p=time<=1.f?.5f*time:.5f+.25f*(time*time-1.f);
    drive.pressure[i]=p;
    if(p>CircuitHigh(i)){trip(i);return 0;}
    drive.motor-=dt;
    if(drive.motor<=0){
        AudioPlayWorld(SFX_CRANK,r.x,r.y,.18f+.16f*p,5,1);
        AudioPlayWorld(SFX_RELAY_LOW+(int)(p*4),r.x,r.y,.23f,5,1);
        drive.motor=.30f-.16f*p;
    }
    return 0;
}
static int commitLatch(int i){
    if(drive.latch!=i || !CircuitPanelReady(i) || breakerOpen)return 0;
    drive.latch=-1;drive.stage[i]=0;drive.cooling[i]=0;
    Relay257 r=grid257.panel[i];
    drive.pressure[i]=0;
    SpawnParticles(r.x,r.y,0);
    AudioPlayWorld(SFX_CRANK,r.x,r.y,.7f,9,2);
    if(i==CIRCUIT_MASTER){
        drive.gate=0;
        driveNote(Tr("MAIN ONLINE / EXIT OPENING","总闸接通 / 出口开启中"));
        return 1;
    }
    grid257.panel[3].recess|=1<<i;
    ++grid257.done;
    FieldP4Relay(i);
    if(CircuitMasterReady()){
        drive.guard=0;
        AudioPlayWorld(SFX_HINGE,breaker.x,breaker.y,.64f,11.f,2);
        WristSelectMaster();
        PlaySfx(SFX_HUM,.82f);
        driveNote(Tr("3/3 / MAIN UNLOCKED / CHECK WRIST","3/3 总闸解锁 / 查看腕表"));
    }else driveNote(Tr("RELAY LATCHED","分闸已锁定"));
    return 1;
}
