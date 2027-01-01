/* Reuse the native isolated-profile setup + real function/edge helpers from
 * the earlier certificate, not its old P4 loot/rattle expectations. */
#define main world_p4_test_main
#include "test_facilities260_native.c"
#include "environment_effects_p1.h"
#include "hatch.h"
#include "room_archetype.h"
#include "field_p4.h"
#undef main
static int errors,checks5;
#define G(c) do{checks5++;if(!(c)){if(errors<24)fprintf(stderr,"P5 FAIL seed=%d floor=%d line=%d %s\n",roomSeedUsed,currentLevel,__LINE__,#c);errors++;}}while(0)
static void claims(int *counts){
    int total=0,glass=0;
    for(int i=0;i<Env256WorldObjectCount();i++){const EnvWorldObject *o=Env256WorldObjectAt(i);
        counts[o->kind]++;G(o->p1.flags&P5_EPOCH);
        if(o->p1.flags&P5_STOCK){
            total++;glass+=o->kind==ENV_OBJ_BROKEN_GLASS;
            G((o->p1.flags&P5_STOCK)!=P5_STOCK);
            G(o->p1.auxTime==((o->p1.flags&P5_BATTERY)?8.f:1.f));G(!o->p1.containerRef);
        }
        if(o->kind==ENV_OBJ_MOVABLE_SHELF)G(o->p1.reward!=SHELF_PLATE);
        if(o->kind==ENV_OBJ_EMERGENCY_LOCKER)G(o->p1.flags&P5_STOCK);
        if(o->kind==ENV_OBJ_ACCESS_DOOR&&o->p1.variant==1)G(o->p1.flags&P5_STOCK);
        if(o->kind==ENV_OBJ_MINE_CART)G(o->cart.mode&&o->cart.length>=2.f);
    }
    G(total<=2&&glass<=1);
}
static unsigned long counts5[8][24][6];
static int delayedChains,delayedClocks;
static int normal[2][8],available[2][8],expectedRewards[2][8],cabinetDrawers[2][8],fullBattery[2][8],rocks[2][8],fuses[2][8];
static void ledger(int version,int floor){
    normal[version][floor]+=containerCount;
    for(int i=0;i<containerCount;i++){const Container *c=containers+i;
        if(!c->active||c->searched)continue;
        available[version][floor]++;cabinetDrawers[version][floor]+=c->lockCode==CABINET_UPPER_ONLY;
        if(c->content==1)fuses[version][floor]++;
        if(c->content==2)fullBattery[version][floor]++;
        if(c->content==4||c->content==5)rocks[version][floor]++;
    }
    for(int i=0;i<Env256WorldObjectCount();i++){
        const EnvWorldObject*o=Env256WorldObjectAt(i);
        if(version)expectedRewards[version][floor]+=!!(o->p1.flags&P5_STOCK);
        else if(o->kind==ENV_OBJ_EMERGENCY_LOCKER||
                (o->kind==ENV_OBJ_ACCESS_DOOR&&o->p1.variant==1)||
                (o->kind==ENV_OBJ_MOVABLE_SHELF&&(o->p1.reward==SHELF_CACHE||o->p1.reward==SHELF_SUPPLY)))
            expectedRewards[version][floor]++;
    }
}
static int cartOps,gateOps,f8Ops[4],legacyOps,actions,chainOps,cashOps,saveOps,waterOps,shelfOps;
static unsigned long comparedKeys[6],blockedKeys[6],closedKeys[6],forcedPairs;
static void navPoint(int group,const unsigned char *raw,const unsigned char *live,const unsigned char *closed,float x,float y){
    if(!approach(raw,x,y))return;
    comparedKeys[group]++;
    if(!approach(live,x,y)){
        if(blockedKeys[group]<4)fprintf(stderr,"P5 route diagnostic seed=%d floor=%d group=%d at %.1f %.1f layout closed from spawn %.1f %.1f\n",roomSeedUsed,currentLevel,group,x,y,startX,startY);
        blockedKeys[group]++;
    }
    if(!approach(closed,x,y))closedKeys[group]++;
}
static void routeMatrix(void){
    unsigned char raw[FH_N],live[FH_N],closed[FH_N];int flags[ENV_WORLD_OBJ_MAX],states[ENV_WORLD_OBJ_MAX],n=Env256WorldObjectCount();
    float timers[ENV_WORLD_OBJ_MAX];accessibility(live);
    for(int i=0;i<n;i++){EnvWorldObject *o=EnvP1WorldObjectMutable(i);flags[i]=o->active;states[i]=o->state;timers[i]=o->timer;o->active=0;}
    accessibility(raw);
    int a=0,b=0;
    for(int i=0;i<n;i++){EnvWorldObject *o=EnvP1WorldObjectMutable(i);o->active=flags[i];
        if(o->kind==ENV_OBJ_ROLL_SHUTTER){o->state=1;o->timer=8;a=1;}
        if(o->kind==ENV_OBJ_HANGING_CARGO){o->state=2;o->timer=5;b=1;}
    }
    accessibility(closed);forcedPairs+=a&&b;
    for(int i=0;i<n;i++){EnvWorldObject *o=EnvP1WorldObjectMutable(i);o->state=states[i];o->timer=timers[i];}
    navPoint(0,raw,live,closed,exitX,exitY);
    if(breaker.active)navPoint(0,raw,live,closed,breaker.x,breaker.y);
    for(int i=0;i<containerCount;i++)if(containers[i].active&&containers[i].content==1)navPoint(1,raw,live,closed,containers[i].x,containers[i].y);
    for(int i=0;i<hideSpotCount;i++)if(hideSpots[i].active)navPoint(2,raw,live,closed,hideSpots[i].x,hideSpots[i].y);
    for(int i=0;i<2;i++){AirDoor d;if(AirGetDoor(i,&d))navPoint(3,raw,live,closed,d.x,d.y);}
    for(int i=0;i<roomPropCount;i++)if(roomProps[i].active&&RoomPropIsControl(roomProps[i].kind))navPoint(4,raw,live,closed,roomProps[i].x,roomProps[i].y);
    for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)if(VerticalStair(x,y))navPoint(5,raw,live,closed,x+.5f,y+.5f);
}
static void roomOps(void){
    char why[150];int idx=0;
    if(currentLevel==5&&!gateOps){const EnvSpatialGate *g=Env256SpatialGateState();
        if(!g->active||!hatchCount)return;
        float sx=posX,sy=posY,st=stamina;
        int oldhidden=hiddenIn;hiddenIn=-1;Monster old[MON_HUNTER_MAX];memcpy(old,monHunters,sizeof old);
        memset(monHunters,0,sizeof old);posX=g->ax;posY=g->ay;stamina=80;
        int left=g->usesLeft;
        G(!EnvP5GateReady(posX,posY,why,sizeof why)&&strstr(why,"0/2")!=NULL);
        for(int side=0;side<2;side++){
            int prop=-1;
            for(int u=0;u<roomPropCount;u++)if(roomProps[u].active&&roomProps[u].kind==ROOMPROP_CONTROL_FIRST+HATCH_BRICK*2+side)prop=u;
            G(prop>=0);
            if(prop>=0){
                RoomProp *p=roomProps+prop;int accessible=0;
                for(int d=0;d<8&&!accessible;d++){
                    float yaw=d*.78539816f,px=p->x-cosf(yaw)*.82f,py=p->y-sinf(yaw)*.82f;
                    if(!Blocked(px,py)&&reachFromSpawn(px,py)&&HasLOS(px,py,p->x,p->y)){
                        accessible=1;dirX=cosf(yaw);dirY=sinf(yaw);
                    }
                }
                G(accessible&&RoomThemeInteractFixture(prop));G(roomTheme.prepared==(unsigned)((1<<(side+1))-1));
                if(!side)G(strstr(EnvP5GateStatus(),"1/2")!=NULL);
            }
        }
        posX=g->ax;posY=g->ay;
        monHunters[0]=(Monster){.active=1,.x=g->bx,.y=g->by};
        G(!EnvP5GateReady(posX,posY,why,sizeof why)&&why[0]);
        G(!Env256SpatialGateTrigger(posX,posY,why,sizeof why)&&EnvP5GateBlockedPulse()>0&&EnvP5BlockedGateEnd()==2);
        G(g->usesLeft==left&&!g->cooldown&&stamina==80);
        monHunters[0].active=0;
        if(EnvP5GateReady(posX,posY,why,sizeof why)){
            G(Env256SpatialGateTrigger(posX,posY,why,sizeof why));monHunters[0].active=1;
            tick(1.3f);G(g->usesLeft==left&&!g->cooldown&&!g->unlocked&&stamina==80);
            monHunters[0].active=0;G(Env256SpatialGateTrigger(posX,posY,why,sizeof why));tick(1.3f);
            G(g->usesLeft==left-1&&g->cooldown>11.8f&&g->unlocked&&stamina==55&&Dist2(posX,posY,g->bx,g->by)<.01f);gateOps++;
        }
        memcpy(monHunters,old,sizeof old);posX=sx;posY=sy;stamina=st;hiddenIn=oldhidden;
    }
    if(currentLevel==8&&hatchCount){
        for(int k=1;k<=3;k++)if(!f8Ops[k]){
            float x,y;G(EnvP5F8ControlPoint(k,&x,&y));int got=0;
            for(int j=0;j<24&&!got;j++){float yaw=.26179939f*j,px=x-1.15f*cosf(yaw),py=y-1.15f*sinf(yaw);
                if(Blocked(px,py)||!reachFromSpawn(px,py))continue;
                dirX=cosf(yaw);dirY=sinf(yaw);
                if(EnvP5F8Focused()!=k||!RoomThemeCanActivate(idx,why,sizeof why))continue;
                HatchSetState(idx,HATCH_OPENING);if(!RoomThemeActivate(idx)){HatchSetState(idx,HATCH_SEALED);continue;}
                G(Env256F8UsedController()==(EnvF8ControlKind)k);
                G(Env256F8Remaining()==(k==1?30.f:k==2?25.f:12.f));
                G(!RoomThemeCanActivate(idx,why,sizeof why));f8Ops[k]=1;got=1;
            }break;
        }
    }
}
/* Observe the genuine seeded inspection target rather than make a fake order.
 * A wind-up does not earn credit, including after a save/restore halfway through. */
static void testOrder(void){
    for(int i=0;i<Env256WorldObjectCount();i++){
        EnvWorldObject *o=EnvP1WorldObjectMutable(i);int chain=o->kind==ENV_OBJ_IRON_CHAIN,clock=o->kind==ENV_OBJ_MECH_CLOCK;
        if((!chain&&!clock)||(chain?delayedChains:delayedClocks)||!FieldP4Target(i)||o->state)continue;
        float sx=posX,sy=posY,fx=dirX,fy=dirY;
        if(face(o,i)){
            unsigned char fieldBytes[FIELD_P4_BYTES],*data=malloc(P1_ENV_MAX);
            int valid=EnvP1CaptureInstances(data,P1_ENV_MAX),fh=FieldP4Save(fieldBytes),used=fieldBytes[44];
            G(valid>0&&fh&&!used);
            G(use(i)&&o->state==1&&FieldP4Target(i));
            /* Historical P5 source has the exact two-second witness.
               This source executes P6 new actions on either retained or
               compact geometry: chain 3.5 seconds; clock unchanged. */
            if(chain)G(fabsf(o->timer-3.5f)<.001f);
            tick(3.4f);G(o->state==1&&FieldP4Target(i));
            tick(.65f);G(o->state==0&&!FieldP4Target(i));
            unsigned char after[FIELD_P4_BYTES];G(FieldP4Save(after)&&P1Get(after+44)==1&&P1Get(after+80+i*48+8)==1);
            tick(.45f);G(FieldP4Save(after)&&P1Get(after+80+i*48+8)==1);
            if(valid>0){G(EnvP1RestoreInstances(data,valid));FieldP4Load(fieldBytes,sizeof fieldBytes);}
            free(data);if(chain)delayedChains++;else delayedClocks++;
        }
        posX=sx;posY=sy;dirX=fx;dirY=fy;
    }
}
static void stepSamples(int t,int j){
    unsigned candidates=EnvP5CandidateMask(),legal=EnvP5LegalMask();
    for(int k=0;k<24;k++)counts5[j][k][5]+=!!(EnvP5AttemptMask()&(1u<<k));
    for(int k=0;k<24;k++){counts5[j][k][0]+=!!(candidates&(1u<<k));counts5[j][k][1]+=!!(legal&(1u<<k));}
    for(int idx=0;idx<Env256WorldObjectCount();idx++){
        EnvWorldObject *o=EnvP1WorldObjectMutable(idx);int k=o->kind;counts5[j][k][2]++;
        if(t%10!=0)continue; /* representative tenth sample, identical interval on each floor */
        int ok=0;
        if(k==ENV_OBJ_PUDDLE){/* passive: walk onto tile */
            if(!reachFromSpawn(o->x,o->y))continue;
            counts5[j][k][3]++;ok=1;
        }else if(k==ENV_OBJ_MINE_CART){
            if(!reachFromSpawn(o->x-o->dirX,o->y-o->dirY))continue;
            dirX=o->dirX;dirY=o->dirY;stamina=85;char msg[128];
            if(Env256FindNearestObject(posX,posY,1.8f)!=idx)continue;
            counts5[j][k][3]++;
            if(Env256InteractObject(idx,posX,posY,msg,sizeof msg)){
                tick(1.55f);ok=o->cart.trip&&o->cart.mode==CART260_PARKED;if(ok)cartOps++;
            }
        }else{
            if(!face(o,idx))continue;
            counts5[j][k][3]++;hiddenIn=-1;lockActive=0;stamina=85;battery=20;sanity=55;
            float elapsed=0;int before=o->state;
            if(k==ENV_OBJ_MOVABLE_SHELF||Tact256FixtureSpec(idx)){
                ok=hold(idx,&elapsed);
                if(k==ENV_OBJ_MOVABLE_SHELF)ok=ok&&o->state==1;
            }else if(k==ENV_OBJ_DISTRIBUTION_BOX){
                ok=use(idx);tick(.17f);EnvP1FacilityChoice(idx,1);ok=ok&&use(idx)&&o->state==3;
            }else if(k==ENV_OBJ_EMERGENCY_LOCKER){
                bottles=0;ok=use(idx)&&use(idx)&&o->state==2;
            }else{
                ok=use(idx);
                if(k==ENV_OBJ_IRON_CHAIN||k==ENV_OBJ_MECH_CLOCK||k==ENV_OBJ_BROADCAST){tick(4.05f);ok=ok&&(k==ENV_OBJ_BROADCAST?o->state==2:!o->state);}
                if(k==ENV_OBJ_VENT_FAN){tick(.56f);ok=ok&&o->state==2;}
                if(k==ENV_OBJ_ISO_CURTAIN)ok=ok&&o->state!=before;
            }
        }
        counts5[j][k][4]+=!!ok;
        posX=startX;posY=startY;
    }
}
static void walkthrough(void){
    int n=Env256WorldObjectCount();char msg[160];unsigned char *bytes=malloc(P1_ENV_MAX);
    for(int i=0;i<n;i++){EnvWorldObject *o=EnvP1WorldObjectMutable(i);
        if(o->kind==ENV_OBJ_IRON_CHAIN&&!chainOps){
            float x=o->x,y=o->y;
            G(EnvP5MagneticTrigger(i,0));G(!o->state&&!o->timer);
            G(Env256InteractObject(i,x,y,msg,sizeof msg));G(o->state==1&&fabsf(o->timer-3.5f)<.001f);
            G(!EnvP5MagneticTrigger(i,0));tick(1.f);G(o->state==1);
            int b=EnvP1CaptureInstances(bytes,P1_ENV_MAX);G(b>0&&EnvP1RestoreInstances(bytes,b));
            tick(2.4f);G(o->state==1);tick(.2f);G(o->state==0&&o->cooldown>11.f);tick(12.1f);
            G(EnvP5MagneticTrigger(i,1));G(EnvP1HitFixture(i,x,y));G(o->state==0&&o->timer==0);
            chainOps++;saveOps++;
        }
        if(o->kind==ENV_OBJ_EMERGENCY_LOCKER&&!cashOps){
            G(Env256InteractObject(i,o->x,o->y,msg,sizeof msg)&&o->state==1);
            if(o->p1.flags&P5_BATTERY){
                float old=battery;battery=BatteryMax();G(!Env256InteractObject(i,o->x,o->y,msg,sizeof msg)&&o->p1.auxTime==8);
                battery-=3;G(Env256InteractObject(i,o->x,o->y,msg,sizeof msg)&&o->p1.auxTime==5&&o->state==1);
                int b=EnvP1CaptureInstances(bytes,P1_ENV_MAX);G(b>0&&EnvP1RestoreInstances(bytes,b)&&o->p1.auxTime==5);
                if(b>0){int word=P1_ENV_HEAD+i*P1_ENV_STRIDE+21*4;
                    unsigned orig=P1Get(bytes+word);P1Put(bytes+word,Cart260FloatBits(9.f));
                    P1Put(bytes+40,SaveFnv1a(bytes+P1_ENV_HEADER_BASE,b-P1_ENV_HEADER_BASE));
                    G(!EnvP1RestoreInstances(bytes,b)&&o->p1.auxTime==5);
                    P1Put(bytes+word,orig);
                }
                battery-=8;G(Env256InteractObject(i,o->x,o->y,msg,sizeof msg)&&o->state==2&&o->p1.auxTime==0);
                G(!Env256InteractObject(i,o->x,o->y,msg,sizeof msg));battery=old;cashOps++;
            }
        }
        if(o->kind==ENV_OBJ_MOVABLE_SHELF&&!shelfOps){
            float ox=posX,oy=posY;
            for(int k=0;k<4;k++){float x=o->x+(k==0)-(k==2),y=o->y+(k==1)-(k==3),tx,ty;const char *why;
                if(Blocked(x,y)||!reachFromSpawn(x,y)||!EnvP1ShelfPreview(i,x,y,&tx,&ty,&why))continue;
                posX=x;posY=y;float st=stamina;
                if(EnvP1ShelfCommit(i,x,y,tx,ty,msg,sizeof msg)){G(o->state&&stamina<st&&o->x==tx&&o->y==ty);shelfOps++;break;}
            }posX=ox;posY=oy;
        }
        if(o->kind==ENV_OBJ_PUDDLE&&!waterOps){
            float ox=posX,oy=posY;Monster keep=monHunters[0];posX=o->x;posY=o->y;
            EnvP1EffectsReset();monHunters[0].active=1;
            monHunters[0].x=o->x+.76f;monHunters[0].y=o->y;EnvP1EffectsTick(.016f);
            monHunters[0].x=o->x+.56f;EnvP1EffectsTick(.016f);
            float dx,dy,a;
            if(EnvP5PuddleRipple(i,&dx,&dy,&a)){G(dx<-.9f&&fabsf(dy)<.01f&&a>.98f);EnvP1EffectsTick(1.51f);G(!EnvP5PuddleRipple(i,0,0,0));waterOps++;}
            monHunters[0]=keep;posX=ox;posY=oy;
        }
    }free(bytes);actions++;
}
int main(void){
    if(!getenv("CANITY_DATA_DIR"))return 2;
    ResetRunModeFlags();trainingMode=dailyMode=campaignMode=isEndlessRun=0;protocolRun.story=0;currentState=STATE_PLAYING;
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    int dist[8][24]={{0}},energyMaps=0,cart=0,shutter=0,door=0;
    int seeds=getenv("CANITY_P5_SAMPLE")?atoi(getenv("CANITY_P5_SAMPLE")):100;
    const int p6=getenv("CANITY_P6_RECHECK")!=NULL;
    for(int t=0;t<seeds;t++){
        Env256ResetRun();AirNewRun(1);VerticalNewRun(1);Config256ResetRun((unsigned)t+1,55);g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;
        for(int j=0;j<8;j++){
            currentLevel=j+1;if(!p6)VerticalRestoreOnFloor((StorySave258){3,1,0,0},currentLevel);Config256SetSeedOverride(1,6000+t*31+j);GenerateLevel();
            startX=posX;startY=posY;
            G(EnvP5Generation());int count[24]={0};claims(count);
            G(Env256WorldObjectCount()<=12);
            for(int k=0;k<24;k++)dist[j][k]+=count[k];
            if(j>=2){
                energyMaps+=!!(count[ENV_OBJ_EMERGENCY_LOCKER]+count[ENV_OBJ_SERVICE_CAB]+count[ENV_OBJ_DISTRIBUTION_BOX]);
                cart+=count[ENV_OBJ_MINE_CART];shutter+=count[ENV_OBJ_ROLL_SHUTTER];door+=count[ENV_OBJ_ACCESS_DOOR];
            }
            ledger(1,j);routeMatrix();
            if(t<10)roomOps();
            testOrder();
            if(t<3)walkthrough();
            if(t%10==1){for(int idx=0;idx<Env256WorldObjectCount();idx++){
                EnvWorldObject *o=EnvP1WorldObjectMutable(idx);compareRoutes(idx,o);
            }}
            stepSamples(t,j);
        }
    }
    for(int t=0;t<seeds;t++){
        Env256ResetRun();AirNewRun(1);VerticalNewRun(1);Config256ResetRun((unsigned)t+1,55);EnvP5RestoreOldGeneration();g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;
        for(int j=0;j<8;j++){
            currentLevel=j+1;if(!p6)VerticalRestoreOnFloor((StorySave258){3,1,0,0},currentLevel);Config256SetSeedOverride(1,6000+t*31+j);GenerateLevel();G(!EnvP5Generation());ledger(0,j);
            if(t==0&&j==1){
                unsigned char *wire=malloc(P1_ENV_MAX);int bytes=EnvP1CaptureInstances(wire,P1_ENV_MAX);
                G(bytes>0);for(int z=0;z<3;z++){G(EnvP1RestoreInstances(wire,bytes)&&!EnvP5Generation());legacyOps++;}
                free(wire);
            }
        }
    }
    const char *rootDir=getenv("CANITY_DATA_DIR");char csv[2048];snprintf(csv,sizeof csv,"%s/world-layers.csv",rootDir);
    FILE *out=fopen(csv,"w");G(out!=NULL);
    if(out){
        fputs("floor,kind,candidate_maps,placement_attempt_maps,legal_proven_maps,placed_maps,stance_in_tenth_sample,action_success_in_tenth_sample\n",out);
        for(int j=0;j<8;j++)for(int k=0;k<24;k++)fprintf(out,"%d,%d,%lu,%lu,%lu,%lu,%lu,%lu\n",j+1,k,counts5[j][k][0],counts5[j][k][5],counts5[j][k][1],counts5[j][k][2],counts5[j][k][3],counts5[j][k][4]);
        fclose(out);
    }
    for(int j=0;j<8;j++){printf("paired F%d P4/P5: ordinary_slots %d/%d, unopened %d/%d, battery boxes %d/%d, sling boxes %d/%d, fuse %d/%d, fixture stock %d/%d\n",
        j+1,normal[0][j],normal[1][j],available[0][j],available[1][j],fullBattery[0][j],fullBattery[1][j],rocks[0][j],rocks[1][j],fuses[0][j],fuses[1][j],expectedRewards[0][j],expectedRewards[1][j]);
        G(fuses[0][j]==fuses[1][j]);G(normal[0][j]==normal[1][j]);
    }
    printf("F5 live transaction %d; F8 live 30/25/12s selection %d/%d/%d; returned P4 wire %d; cart walks %d, dynamic checks %d\n",gateOps,f8Ops[1],f8Ops[2],f8Ops[3],legacyOps,cartOps,objectiveComparisons);
    for(int g=0;g<6;g++){printf("routeGroup %d: baselineReachable=%lu placementLoss=%lu combinedClosureLoss=%lu\n",g,comparedKeys[g],blockedKeys[g],closedKeys[g]);G(!blockedKeys[g]&&!closedKeys[g]);}
    printf("combined shutter/cargo simultaneous maps %lu\n",forcedPairs);
    printf("Natural delayed inspection orders: chain=%d clock=%d\n",delayedChains,delayedClocks);
    if(seeds>=100)G(delayedChains&&delayedClocks);
    if(seeds>=10)G(gateOps&&f8Ops[1]&&f8Ops[2]&&f8Ops[3]&&cartOps&&objectiveComparisons&&!failed);
    printf("P5 world %d seeds x 8 floors: %d checks %d failures; chain/stock/save/water/shelf %d/%d/%d/%d/%d\n",
        seeds,checks5,errors,chainOps,cashOps,saveOps,waterOps,shelfOps);
    for(int j=0;j<8;j++){printf("floor %d generated:",j+1);for(int k=0;k<24;k++)printf(" %d",dist[j][k]);puts("");}
    printf("F3-F8 samples %d carts %d shutters %d access %d power coverage %d\n",seeds*6,cart,shutter,door,energyMaps);
    G(chainOps&&saveOps&&waterOps&&shelfOps);if(seeds>=100)G(cashOps);
    return errors!=0;
}
