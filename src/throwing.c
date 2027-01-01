#include "throwing.h"
#include "station7.h"
#include "phase.h"
#include "config_256.h"
#include "airlock.h"
#include "station_combat_p6.h"
#include "environment_effects_p1.h"
#include "training_drills_256.h"
#include "loop_api.h"
#include "lang.h"
#include "throwing_runtime.h"
#include "tactical_tools.h"
#include "hints.h"
#include "audio.h"
#include "player_api.h"
#include "state.h"
#include "world_api.h"
#include "present_api.h"

#include "vertical258.h"
#include "render.h"
/* Cosmetic only. No inventory or receipt changes at impact. */
static int launched7=-1,pouchItem7[MAX_SHOTS],pouchKept7[MAX_SHOTS];
static int hintItem7,hintKept7,hintFloor7;
static double hintUntil7;
void StationPouchReset7(void){
    for(int i=0;i<MAX_SHOTS;i++)pouchItem7[i]=0;
    launched7=-1;hintItem7=0;
}
void StationPouchSpent7(int item,int returned){
    if(launched7<0 || StationPart7(P7_BELT)!=2)return;
    pouchItem7[launched7]=item;pouchKept7[launched7]=returned;
    launched7=-1;
}
int StationPouchHint7(int *returned){
    if(!hintItem7 || currentLevel!=hintFloor7 || g_timeSec>=hintUntil7 || StationPart7(P7_BELT)!=2)return 0;
    *returned=hintKept7;return hintItem7;
}
extern int g_throwOk;
int PhaseBeaconRegionBlocked(void){return VHSeries() && VHSlot(currentLevel)==7;}
int RejectHeartBeacon(void){
    if(!PhaseBeaconRegionBlocked())return 0;
    pickupMsg=Tr("HEART / Phase beacon disabled here. No charge used.","借时心室禁用相位信标，未消耗次数");
    pickupMsgTimer=1.8f;
    return 1;
}

void ThrowItem(int type,float charge){
    launched7=-1;g_throwOk=0;
    if(AirP6External()&&air.phase)return;
    if(type==6&&RejectHeartBeacon())return;
    Shot q;
    if(type<0||type>7||!ThrowBuildFlight(type==7?6:type,charge,posX,posY,dirX,dirY,&q))return;
    if(type==7)q.kind=13; /* preserved legacy direct phase-anchor entry */
    if(type==0){
        for(int i=0;i<MAX_THROWN;i++)if(!thrown[i].active){
            thrown[i]=(Thrown){.x=posX+(VHVolume()?0.f:.45f*dirX),.y=posY+(VHVolume()?0.f:.45f*dirY),.z=q.z,.vz=q.vz,.vx=q.vx,.vy=q.vy,.type=0,.life=FLARE_LIFE_SECONDS,.active=1};g_throwOk=1;break;
        }
    }else for(int i=0;i<MAX_SHOTS;i++)if(!shot[i].active){
        launched7=i;pouchItem7[i]=0;shot[i]=q;if(q.kind==12&&CanityRules256Active())PhaseFlightBegin(i,posX,posY);if(type==1&&trainingMode)PracticeStoneLaunch259(i,posX,posY);g_throwOk=1;break;
    }
    if(type==1){if(g_throwOk){PlaySfx(SFX_THROW,.42f+.36f*q.charge);AddShake(.08f,.045f*q.charge);}}
    else PlaySfx(SFX_THROW,.6f);
}

void UpdateShotAt(int i,float dt) {
        if((unsigned)i>=MAX_SHOTS || !(dt>0) || !isfinite(dt))return;
        Shot *projectile=&shot[i];
        if (!projectile->active){pouchItem7[i]=0;return;}
        projectile->life-=dt;
        projectile->age+=dt;
        projectile->ignoreTargetTime=fmaxf(0,projectile->ignoreTargetTime-dt);

        const ShotSpec *spec=ShotSpecFor(projectile->kind);
        int stone=projectile->kind==1;
        int tactical=spec->effect==FX_TACTICAL;
        /* Preserve the higher gravity of the legacy utility throws. */
        float verticalScale=stone || tactical ? 1.f : 2.f;
        float gravity=ThrowFlightGravity(projectile->kind);
        float stepLength=hypotf(hypotf(projectile->vx,projectile->vy),verticalScale*projectile->vz)*dt;
        int steps=(int)(stepLength/.12f)+1;
        float stepTime=dt/steps;
        for (int step=0;step<steps && projectile->active;step++) {
            float nx=projectile->x+projectile->vx*stepTime;
            float ny=projectile->y+projectile->vy*stepTime;
            float nz=projectile->z+(projectile->vz-.5f*gravity*stepTime)*stepTime*verticalScale;
            if(AirP6ImportShot(i,nx,ny,nz))break;
            if(projectile->kind==12 && CanityRules256Active() && !PhaseFlightAdvance(i,nx,ny) && !AirP6PhaseTransit(projectile->x,projectile->y,projectile->z*.44f,nx,ny,nz*.44f)){
                FinishShot(i);break;
            }
            /* A flat renderer still uses actual deck transitions in the range. */
            if(VHVolume() || (stone && PracticeAtrium259() && VHOpen())){
                float z=projectile->z*.44f,x=projectile->x,y=projectile->y;
                int moving=VHFlight(&x,&y,&z,nx,ny,nz*.44f);
                /* VHFlight checks the actual flight height, including the shaft. */
                projectile->x=nx=x;projectile->y=ny=y;projectile->z=z/.44f;
                if(!moving){FinishShot(i);break;}
            }else{
                if(tactical?(Blocked(nx,ny)&&!AirP6ProjectileTransit(projectile->x,projectile->y,projectile->z*.44f,nx,ny,nz*.44f,.12f)):ShotBlocked(nx,ny)){FinishShot(i);break;}
                projectile->x=nx;projectile->y=ny;projectile->z=nz;
            }
            projectile->vz-=gravity*stepTime;

            if (projectile->z<=0) { projectile->z=0;FinishShot(i);break; }
            if (stone) {
                if (projectile->z<2.1f && ShotStoneLockNear(nx,ny,.57f)>=0) { FinishShot(i);break; }
                if (EnvP1StoneContact(nx,ny,projectile->z)>=0) { FinishShot(i);break; }
                if (projectile->z<1.9f) StoneHitTargets(projectile,SHOT_RADIUS+.24f,0);
            } else if ((!VHVolume() || projectile->z<3.2f) && ShotHitsActor(projectile,spec)) {
                FinishShot(i);
            }
        }
        if (projectile->active && projectile->life<=0) FinishShot(i);
        if(!projectile->active && pouchItem7[i]){
            if(!air.phase){
                hintItem7=pouchItem7[i];hintKept7=pouchKept7[i];
                hintFloor7=currentLevel;hintUntil7=g_timeSec+1.6;
            }
            pouchItem7[i]=0;
        }
}
void UpdateShots(float dt) {
    for (int i=0;i<MAX_SHOTS;i++)UpdateShotAt(i,dt);
    AirP6MazeFlightTick(dt);

    /* 更新玻璃金币 */
    for (int i = 0; i < MAX_SHOTS * SHARD_COUNT; i++) {
        if (!shards_debris[i].active) continue;
        shards_debris[i].age += dt;
        shards_debris[i].life -= dt;
        shards_debris[i].x += shards_debris[i].vx * dt;
        shards_debris[i].y += shards_debris[i].vy * dt;
        shards_debris[i].z += shards_debris[i].vz * dt;
        shards_debris[i].vz -= GRAVITY * dt;
        if (shards_debris[i].z <= 0.0f) {
            shards_debris[i].z = 0.0f;
            shards_debris[i].vz *= -0.3f;  /* 反弹衰减 */
            shards_debris[i].vx *= 0.7f;
            shards_debris[i].vy *= 0.7f;
        }
        if (shards_debris[i].life <= 0.0f) {
            shards_debris[i].active = 0;
        }
    }
}
