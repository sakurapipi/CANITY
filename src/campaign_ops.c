/* Special Operations: real, discriminated field objectives on the existing campaign maps.
   Primary and optional objects use the normal saved, rendered, hold-to-inspect prop path. */
#include "campaign_ops.h"
#include "campaign.h"
#include "config_256.h"
#include "entity.h"
#include "game.h"
#include "state.h"
#include "map_rooms.h"
#include "lang.h"
#include "world_api.h"
#include <stddef.h>

typedef struct {unsigned char x,y,kind,type,prior,powered;const char *en,*zh;} Op;
enum {MAIN,TACTIC,HIDDEN};
#define O(x,y,k,t,p,w,e,z) {x,y,k,t,p,w,e,z}
/* Device order is local to each landing. Reels and sealed assets are delivered via the
   previous floor's exit, thus a save on a later landing has already secured the earlier ones. */
static const Op circuit[]={
 O(7,8,1,MAIN,0,0,"Route auxiliary power","切换辅助电路"),O(29,26,3,MAIN,1,1,"Recover black-box data","取回黑匣数据"),
 O(6,26,5,TACTIC,1,1,"Redirect the service beacon","转移检修灯信号"),O(29,8,1,HIDDEN,0,0,"Restore backup circuit","恢复备用电路")};
static const Op reels1[]={O(5,5,4,MAIN,0,0,"Recover archive reel I","取回录音一"),O(28,23,4,MAIN,0,0,"Recover archive reel II","取回录音二")};
static const Op reels2[]={O(29,11,4,MAIN,0,0,"Recover archive reel III","取回录音三"),O(5,23,1,MAIN,1,1,"Play the three archive reels","在设备上播放三段录音"),
 O(23,29,1,TACTIC,0,0,"Isolate the PA source","隔离广播声源"),O(4,6,4,HIDDEN,0,0,"Inspect unnumbered alcove","寻找未编号侧室")};
static const Op steam[]={
 O(8,5,1,MAIN,0,1,"Close west steam valve","关闭西侧蒸汽阀"),O(27,29,1,MAIN,0,1,"Close east steam valve","关闭东侧蒸汽阀"),
 O(27,12,5,TACTIC,0,1,"Vent the pursuit lane","用蒸汽遮断追击线"),O(8,27,4,HIDDEN,0,0,"Inspect maintenance bypass","调查检修旁路")};
static const Op vault1[]={O(7,5,2,MAIN,0,0,"Seal north vault assets","封存北库任务资产")};
static const Op vault2[]={O(15,14,2,MAIN,0,0,"Seal central vault assets","封存中央库任务资产")};
static const Op vault3[]={O(23,21,2,MAIN,0,0,"Seal south vault assets","封存南库任务资产"),
 O(13,6,4,TACTIC,0,0,"Identify counterfeit coins","辨别伪造金币"),O(23,23,2,HIDDEN,0,0,"Recover the collector stash","取回拾荒者藏品")};
static const Op train[]={
 O(5,8,1,MAIN,0,0,"Release passenger carriage","通过客运车厢"),O(8,14,2,MAIN,1,0,"Release freight carriage","通过货运车厢"),
 O(14,23,6,MAIN,2,0,"Release medical carriage","通过医疗车厢"),O(20,12,1,MAIN,3,0,"Release generator carriage","通过发电车厢"),
 O(26,24,3,MAIN,4,0,"Release quarantine carriage","通过污染车厢"),O(30,28,1,MAIN,5,1,"Open driver's cab","打开驾驶室"),
 O(14,7,1,TACTIC,0,1,"Restore emergency side door","修复应急侧门"),O(30,6,4,HIDDEN,0,0,"Recover train recorder","取回列车记录")};
#define USE(a) do {*n=(int)(sizeof(a)/sizeof(a[0]));return a;}while(0)
static const Op *ops(int *n){
 *n=0;if(!campaignMode||!CanityRules256Active())return NULL;
 int sub=currentLevel-CampaignStartFloor(campaignStage);
 switch(campaignStage){case 0:USE(circuit);case 1:if(!sub)USE(reels1);USE(reels2);case 2:USE(steam);
 case 3:if(!sub)USE(vault1);if(sub==1)USE(vault2);USE(vault3);case 4:USE(train);default:return NULL;}
}
static int link(const Op *o){
 for(int i=0;i<roomPropCount;i++)if(roomProps[i].active && roomProps[i].kind==o->kind &&
     roomProps[i].x==o->x+.5f && roomProps[i].y==o->y+.5f)return i;
 return -1;
}
void CampaignOpsPlace(void){
 int n=0;const Op *a=ops(&n);
 for(int i=0;i<n;i++){const Op *o=a+i;if(!RoomPropAdd(o->x+.5f,o->y+.5f,o->kind))continue;
  RoomProp *p=roomProps+roomPropCount-1;p->searchLeft=1;p->blocks=0;}
}
int CampaignOpsPresent(void){int n;const Op *a=ops(&n);return n && link(a)>=0;}
int CampaignOpAtProp(int p){int n;const Op *a=ops(&n);if(p<0||p>=roomPropCount)return -1;
 for(int i=0;i<n;i++)if(link(a+i)==p)return i;
 return -1;}
const char *CampaignOpLabel(int p){int n;const Op *a=ops(&n);int i=CampaignOpAtProp(p);return i<0?NULL:Tr(a[i].en,a[i].zh);}
static int completed(const Op *o){int ix=link(o);return ix>=0 && roomProps[ix].searched>0;}
const char *CampaignOpNext(void){
 int n;const Op *a=ops(&n);if(!n||!CampaignOpsPresent())return NULL;
 for(int i=0;i<n;i++)if(a[i].type==MAIN&&!completed(a+i))return Tr(a[i].en,a[i].zh);
 return NULL;
}
int CampaignOpsExitReady(void){return !CampaignOpNext();}
int CampaignOpsStarCount(void){
 int n,stars=0;const Op *a=ops(&n);if(!n||!CampaignOpsPresent()||!CampaignOpsExitReady())return 0;
 for(int i=0;i<n;i++)if(a[i].type!=MAIN&&completed(a+i))stars++;
 return 1+stars;
}
int CampaignOpUse(int prop){
 int n;const Op *a=ops(&n);int i=CampaignOpAtProp(prop);if(i<0)return 0;
 const Op *o=a+i;if(completed(o))return 1;
 if(o->prior && !completed(a+o->prior-1))
   pickupMsg=Tr(a[o->prior-1].en,a[o->prior-1].zh);
 else if(o->powered && !breakerOpen)
   pickupMsg=Tr("Restore power at the breaker first","先给配电箱通电");
 else{
   if(campaignStage==0 && o->type==TACTIC){
    int slot=-1;for(int k=0;k<MAX_THROWN;k++)if(!thrown[k].active){slot=k;break;}
    if(slot<0){pickupMsg=Tr("Wait for a deployed light to fade","等待已部署的灯光熄灭");pickupMsgTimer=2;return 1;}
    thrown[slot]=(Thrown){.active=1,.type=0,.x=roomProps[prop].x,.y=roomProps[prop].y,.life=FLARE_LIFE_SECONDS};
   }
   if(campaignStage==2 && o->type==TACTIC)SpawnSmoke(roomProps[prop].x,roomProps[prop].y);
   roomProps[prop].searched=1;roomProps[prop].searchLeft=0;
   pickupMsg=Tr(o->en,o->zh);
   /* The archive deck and the last train gate produce actual sound for investigators. */
   if((campaignStage==1 && o->prior)||(campaignStage==4 && i==5))MakeActionNoise(roomProps[prop].x,roomProps[prop].y,16,NOISE_SEARCH);
 }
 pickupMsgTimer=2.2f;hoverKind=0;uiDirty=1;return 1;
}
