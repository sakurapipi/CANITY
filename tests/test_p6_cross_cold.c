/* Run against the merged Preview 6 native build, not the isolated combat base. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "vertical258.h"
#include "bench.h"
#include "wallet.h"
#include "tactical_tools.h"
#include "combat_p6_wire.h"
#include "environment_p1_state.h"
#include "entity.h"
#define REQ(e) do{if(!(e)){fprintf(stderr,"cold failed %d F%d seed%d expr=%s\n",__LINE__,currentLevel,roomSeedUsed,#e);return 1;}}while(0)
typedef struct {int seed,floor;unsigned id;float x,y,ttl;} Receipt;
static int glass(unsigned id){
  for(int i=0;i<Env256WorldObjectCount();i++){
      const EnvWorldObject *o=Env256WorldObjectAt(i);
      if(o->kind==ENV_OBJ_BROKEN_GLASS&&(o->p1.flags&P5_STONE)&&(!id||o->p1.stableId==id))return i;}return -1;
}
static int focusGlass(const EnvWorldObject *o){
  for(int j=0;j<16;j++){float a=j*.392699f,x=o->x+.8f*cosf(a),y=o->y+.8f*sinf(a);
      if(Blocked(x,y)||!VerticalContact(x,y,o->x,o->y)||!HasLOS(x,y,o->x,o->y))continue;
      posX=x;posY=y;dirX=-cosf(a);dirY=-sinf(a);ApplyFov();return 1;}return 0;
}
int main(int argc,char **argv){
   (void)aim;(void)capture;REQ(argc==2&&getenv("CANITY_DATA_DIR"));Receipt r={0};int id;
   if(!strcmp(argv[1],"write")){
       rng_world_seed(183);RunRngSeed(183);LoopQueueStart(START_NORMAL,0);StartGame();REQ(runInProgress&&!LoopRunReplacementPending());
       for(int s=0;s<200&&glass(0)<0;s++){currentLevel=1;Config256SetSeedOverride(1,61001+s*9);GenerateLevel();}
       id=glass(0);REQ(id>=0);const EnvWorldObject *o=Env256WorldObjectAt(id);
       r.seed=roomSeedUsed;r.floor=currentLevel;r.id=o->p1.stableId;
       hiddenIn=-1;REQ(focusGlass(o));bottles=RunItemCap(1);char msg[160];REQ(Env256InteractObject(id,posX,posY,msg,sizeof msg)&&o->state==1&&o->p1.auxTime==1);
       for(int i=0;i<containerCount;i++){
           Container *c=&containers[i];if(!c->active||c->searched)continue;
           for(int j=0;j<16;j++){
               float a=j*.392699f,x=c->x+.8f*cosf(a),y=c->y+.8f*sinf(a);
               if(Blocked(x,y)||!VerticalContact(x,y,c->x,c->y)||!HasLOS(x,y,c->x,c->y))continue;
               TacticalImpact(TOOL_SHOT_FIRST+TOOL_REVEAL,x,y);
               if(CombatDustRemaining(c->x,c->y)>0){r.x=c->x;r.y=c->y;r.ttl=CombatDustRemaining(c->x,c->y);break;}
           }
           if(r.ttl>0)break;
       }
       REQ(r.ttl>0);ScavengerSlowApply(37);ApplyHunterSlow(.2f,9);
       SaveGame();REQ(g_saveState==1);
       FILE *fp=fopen("fixture.receipt","wb");REQ(fp);REQ(fwrite(&r,sizeof r,1,fp)==1);fclose(fp);
       printf("write floor%d seed%d glass%u dust%.2f scav%.2f\n",r.floor,r.seed,r.id,r.ttl,ScavengerSlowRemaining());return 0;
   }
   FILE *fp=fopen("fixture.receipt","rb");REQ(fp);REQ(fread(&r,sizeof r,1,fp)==1);fclose(fp);
   REQ(LoadSettings());ContinueRun();REQ(runInProgress&&currentLevel==r.floor&&roomSeedUsed==r.seed);
   id=glass(r.id);REQ(id>=0);const EnvWorldObject *o=Env256WorldObjectAt(id);
   REQ(o->state==1&&fabsf(CombatDustRemaining(r.x,r.y)-r.ttl)<.01f&&fabsf(ScavengerSlowRemaining()-37)<.01f&&FxStrength(FX_SLOW)>.66f);
   REQ(focusGlass(o));char msg[160];
   if(!strcmp(argv[1],"claim")){
       REQ(bottles==RunItemCap(1)&&o->p1.auxTime==1);REQ(!Env256InteractObject(id,posX,posY,msg,sizeof msg)&&o->p1.auxTime==1);
       bottles--;REQ(Env256InteractObject(id,posX,posY,msg,sizeof msg)&&!o->p1.auxTime&&bottles==RunItemCap(1));
       SaveGame();REQ(g_saveState==1);puts("fresh process pending preserved, claim exactly once");return 0;
   }
   REQ(!o->p1.auxTime);bottles--;int before=bottles;REQ(!Env256InteractObject(id,posX,posY,msg,sizeof msg)&&bottles==before);
   currentLevel++;GenerateLevel();REQ(!CombatDustRemaining(r.x,r.y));puts("second fresh process claimed remains consumed, floor resets dust");return 0;
}
