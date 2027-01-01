#include "game.h"
#include "save.h"
#include "config_256.h"
#include "system_256.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_menu.h"
#include "skills.h"
#include "player_api.h"
#include "player_tick.h"
#include "loop_api.h"
#include "loop_private.h"
#include "world_api.h"
#include "state.h"
#include "difficulty.h"
#include "protocol.h"
#include "lang.h"
#include "render.h"
#include "entity.h"
#include "environment_256.h"
#include "plat.h"
#include "warden.h"
#include "tactical_256.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int checks,fail,seenCap,seenRates,capsInk,ratesInk;
static float expectedBat,expectedSan,stepRadius;
void __real_MakeFootstepNoise(float,float,float);
void __wrap_MakeFootstepNoise(float x,float y,float r){stepRadius=r;__real_MakeFootstepNoise(x,y,r);}
#define CK(c,msg) do{checks++;if(!(c)){fail++;printf("FAIL %d %s\n",__LINE__,msg);}}while(0)
#define CLOSE256(a,b) (fabsf((a)-(b))<.006f)
unsigned* __wrap_PlatAcquireTarget(int w,int h){static unsigned fb[1920*1080];return w*h<=1920*1080?fb:NULL;}
void __wrap_PlatShowCursor(int enabled){(void)enabled;}
int __wrap_PlatFocused(void){return 1;}
static int previewKind(const char *s){
 if(!strncmp(s,"F1 LIT / ",9)||!strncmp(s,"一层明区 / ",strlen("一层明区 / ")) ||
    !strncmp(s,"F1 / SAN",8)||!strncmp(s,"一层 理",strlen("一层 理")))return 1;
 if(!strncmp(s,"MOVE ",5)||!strncmp(s,"移动 ",strlen("移动 ")) ||
    (s[0]=='M'&&s[1]>='0'&&s[1]<='9')||!strncmp(s,"速",strlen("速")))return 2;
 return 0;
}
static unsigned previewInk(RECT r){
 unsigned sum=0;int x0=r.left*renderW/winW,x1=r.right*renderW/winW;
 int y0=r.top*renderH/winH,y1=r.bottom*renderH/winH;
 if(x0<0||y0<0||x1>renderW||y1>renderH||x1<=x0||y1<=y0)return 0;
 for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++)sum+=pixels[y*renderW+x]&0xffffffu;
 return sum;
}
static void previewDrawn(int kind,const char *s,RECT r,unsigned before){
 if(!kind)return;
 CK(r.left>=0&&r.top>=0&&r.right<=winW&&r.bottom<=winH,"preview semantic text bounds inside actual window");
 unsigned after=previewInk(r);
 if(kind==1){seenCap++;capsInk=after!=before;}
 else{
   seenRates++;ratesInk=after!=before;
   char v[24];snprintf(v,sizeof v,"%.2f/s",(double)expectedBat);CK(strstr(s,v)!=NULL,"UI rate uses verified battery rate");
   snprintf(v,sizeof v,"%.3f/s",(double)expectedSan);CK(strstr(s,v)!=NULL,"UI rate uses verified sanity loss");
 }
}
void __real_UiFitSettingLine(RECT,const char*,unsigned,int);
void __wrap_UiFitSettingLine(RECT r,const char *s,unsigned col,int a){
 int k=previewKind(s);unsigned before=k?previewInk(r):0;
 __real_UiFitSettingLine(r,s,col,a);previewDrawn(k,s,r,before);
}
void __real_UiRoleText(int,int,const char*,unsigned,UiFontRole);
void __wrap_UiRoleText(int x,int y,const char *s,unsigned col,UiFontRole role){
 int k=previewKind(s);RECT r={x,y,x+UiRoleWidth(s,role),y+UiRoleHeight(role)};
 unsigned before=k?previewInk(r):0;
 __real_UiRoleText(x,y,s,col,role);previewDrawn(k,s,r,before);
}
static void fresh(void){
 currentState=STATE_MAIN_MENU;runInProgress=0;
 LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
}
static void probe(int role,int d,int rank){
 protocolProfile.selected=(unsigned)role;protocolProfile.unlocked=15;difficulty=d;
 memset(skillRank,0,sizeof skillRank);
 skillRank[SK_BATTERY]=rank;
 skillRank[SK_GHOSTSTEP]=rank;
 skillRank[SK_REST]=rank;
 activeKeystone=role==1?SK_SALVAGE:-1;
 if(role==1)skillRank[SK_SALVAGE]=1;
 SysBuildPreview p;Sys256ComputeBuildPreview(role,d,&p);
 fresh();CK(protocolRun.role==role && currentLevel==1,"actual entered role and new floor");
 modBatteryMul=modSanityMul=1.f;for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
 for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
 WardenReset();ClearFx();
 sanity=SanityMax();battery=(float)BatteryMax();flashlightOn=1;hiddenIn=-1;
 CK(CLOSE256(SanityMax(),p.sanityCap)&&CLOSE256(BatteryMax(),p.batteryCap)&&CLOSE256(StaminaMax(),p.staminaCap),"real caps equal preview");
 const float sa=sanity,ba=battery;
 PlayerTickVitals(1.f,0);PlayerTickBattery(1.f);
 CK(CLOSE256(ba-battery,p.flashDrainMul),"actual lit battery change over one second equals preview");
 CK(CLOSE256(sa-sanity,p.sanityDrainPerSec),"actual neutral sanity change over one second equals preview");
 const float actualBat=ba-battery,actualSan=sa-sanity;
 dirX=1.f;dirY=0.f;
 /* Isolate unobstructed neutral movement, not pathfinding or floor effects. */
 int found=0;
 for(int y=2;y<MAP_HEIGHT-2&&!found;y++)for(int x=2;x<MAP_WIDTH-2&&!found;x++)
   if(!Blocked(x+.5f,y+.5f)&&!Blocked(x+.9f,y+.5f)){posX=x+.5f;posY=y+.5f;found=1;}
 CK(found,"a clear floor tile exists");
 PlayerFrameInput input={1,0,1};sprinting=0;
 PlayerApplyMovement(.05f,&input);
 CK(CLOSE256(playerMoveSpeedNow,p.moveSpeed),"actual lit unimpeded walk speed equals preview");
 keys[g_bindings[ACT_MOVE_FWD]]=keys[g_bindings[ACT_SPRINT]]=1;
 stepTimer=.299f;stepRadius=-1.f;Update(.02f);
 keys[g_bindings[ACT_MOVE_FWD]]=keys[g_bindings[ACT_SPRINT]]=0;
 CK(CLOSE256(stepRadius,9.f*p.noiseMul),"actual sprint footstep radius uses preview noise factor and active crown");
 WrenchStartSwing(0.f);
 CK(CLOSE256(wrenchCd,p.wrenchLightCd),"actual wrench light cooldown equals preview");
 expectedSan=p.sanityDrainPerSec;expectedBat=p.flashDrainMul;
 printf("role=%d difficulty=%d rank=%d caps %.0f/%.0f/%.0f light %.3f->%.3f sanity %.3f->%.3f wrench %.2f\n",
 role,d,rank,(double)p.sanityCap,(double)p.batteryCap,(double)p.staminaCap,(double)p.flashDrainMul,(double)actualBat,(double)p.sanityDrainPerSec,(double)actualSan,(double)wrenchCd);
 ResetRunModeFlags();currentState=STATE_HUB;
 const int sizes[][2]={{800,600},{1280,720},{1920,1080}};
 for(int j=0;j<3;j++)for(int lang=0;lang<=1;lang++){
    g_lang=lang;winW=sizes[j][0];winH=sizes[j][1];resIndex=RES_AUTO;renderScaleIndex=0;InitPixels();
    seenCap=seenRates=capsInk=ratesInk=0;
    memset(pixels,0,(size_t)renderW*renderH*sizeof(*pixels));DrawSkillTree();
    CK(seenCap==1&&seenRates==1&&capsInk&&ratesInk,"permanent skills draws bilingual real cap and rate ink");
 }
}
int main(void){
 LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
 for(int role=0;role<4;role++)for(int d=0;d<3;d++)probe(role,d,(role+1)%3);
 printf("actual skill preview: %d checks, %d failures\n",checks,fail);return !!fail;
}
