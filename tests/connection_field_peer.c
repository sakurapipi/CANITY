/* Real authenticated remote client; replace only local hardware and desired input.
 * Checks both independent UIs, no shared profile, no production ledger. */
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "coop/coop_immersion.h"
#include "coop/coop_closure.h"
#include "network/net_online.h"
#include "game.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int __wrap_PlatFocused(void){return 1;}
void __wrap_PlatShowCursor(int v){(void)v;}void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
void __wrap_PlaySfx(int i,float v){(void)i;(void)v;}
void __wrap_AudioPlayWorld(int id,float x,float y,float vol,float r,int p){(void)id;(void)x;(void)y;(void)vol;(void)r;(void)p;}
static CoopVoiceTxFn sendSilence;static int receivedNear,receivedSealed;
void __real_CoopImmersionSetTxHooks(CoopPingTxFn,CoopVoiceTxFn);
void __wrap_CoopImmersionSetTxHooks(CoopPingTxFn p,CoopVoiceTxFn v){sendSilence=v;__real_CoopImmersionSetTxHooks(p,v);}
void __wrap_CoopVoiceReceiveFrame(int source,uint8_t rms,const uint8_t*data,size_t n){
    if(source==1&&n==160&&data[0]==255){if(rms==33)receivedNear++;if(rms==34)receivedSealed++;}
}
static int actor,act,left,releaseFrames,aim,webSeen,slowSeen,wrenchHold,wrenchIn,wrenchClear;
void __wrap_CoopInputSampleDesktop(CoopInputFrame *in,unsigned seq,float dt){
    (void)dt;CoopInputClear(in);in->seq=seq;
    if(wrenchHold>0){in->buttons=COOP_BTN_WRENCH|COOP_BTN_REVIVE;wrenchHold--;}
    else if(left>0){in->buttons=COOP_BTN_INTERACT;left--;}else if(releaseFrames<100)releaseFrames++;
}
void __real_CoopSimPredictLocal(int pid,const CoopInputFrame*f,float dt);
void __wrap_CoopSimPredictLocal(int pid,const CoopInputFrame*f,float dt){
    CoopWorldState*w=CoopWorld();int gold=w->players[pid].carryGold,items[ITEM_SLOT_COUNT],tx=w->txCount;
    memcpy(items,w->players[pid].items,sizeof items);__real_CoopSimPredictLocal(pid,f,dt);
    if(gold!=w->players[pid].carryGold||tx!=w->txCount||memcmp(items,w->players[pid].items,sizeof items))exit(8);
}
static void interact(void){act++;left=3;releaseFrames=0;}
int main(int argc,char**argv){
    if(argc!=5||!getenv("CANITY_NET_LOOPBACK_ONLY")||!getenv("CANITY_DATA_DIR"))return 2;
    actor=atoi(argv[1]);int called=0,sent=0,config=0,ready=0,start=0,passed=0,n=0,wrenchSent=0,privateOk=0,bag=0,isolated=0,sentSealed=0;char hint[160]="";
    unsigned long long then=GetTickCount64();
    NetOnlineInit();if(!NetOnlineConnectDirectory(argv[2]))return 3;
    while(GetTickCount64()-then<24000){
        NetOnlineTick(.01f);int s=NetOnlineGetState(),pid=NetOnlineGetLocalPid();
        if(s==ONLINE_STATE_READY&&!called){
            if(!actor)called=NetOnlineCreateRoom("field-test","",NET_REGION_CN_EAST,COOP_MODE_NORMAL,COOP_TIER_1,2,0);
            else{FILE*f=fopen(argv[3],"r");if(f){char code[12];if(fscanf(f,"%11s",code)==1&&strlen(code)==6)called=NetOnlineJoinByCode(code,"");fclose(f);}}
        }
        const NetOnlineRoster*r=NetOnlineGetRoster();
        if(s==ONLINE_STATE_LOBBY&&pid>=0&&r&&r->base.configVersion){
            if(!actor&&!sent){FILE*f=fopen(argv[3],"w");if(f){fputs(r->roomCode,f);fclose(f);sent=1;}}
            if(!config)config=NetOnlineSetLocalPrincipal(1);
            if(!ready&&r->base.seats[pid].principalIndex==1)ready=NetOnlineToggleReady();
            if(!actor&&!start&&r->base.seats[0].ready&&r->base.seats[1].ready)start=NetOnlineStartCountdown(1);
        }
        if(s==ONLINE_STATE_IN_MATCH&&pid>=0){
            CoopWorldState*w=CoopWorld();CoopPlayerState*p=&w->players[pid];++n;
            if(actor&&passed&&!wrenchSent){wrenchHold=3;wrenchSent=1;}
            CoopViewHands hand;
            if(CoopDisplayPose(w,1)==COOP_ANIM_WRENCH){
                if(!actor||(CoopViewHandMotion(&hand)&&hand.swing>0&&hand.swing<=.2661f))wrenchIn=1;
            }else if(wrenchIn&&(!actor||p->wrenchCd>3.f))wrenchClear=1;
            char motion[100];int motionHint=CoopLocalMotionHint(1,motion,sizeof motion);
            if(!actor&&(w->special.webRemain[pid]>0||w->special.slow[pid]>0||motionHint))return 7;
            if(actor&&motionHint&&w->special.webRemain[pid]>.5f&&strstr(motion,"tap E"))webSeen=1;
            if(actor&&motionHint&&w->special.slow[pid]>.25f&&strstr(motion,"Slowed"))slowSeen=1;
            uint8_t silence[160];memset(silence,255,sizeof silence); /* Synthetic u-law silence, real transport. */
            if(actor&&sendSilence&&privateOk&&w->players[0].region==COOP_REGION_AIRLOCK_EAST&&n%4==0)
                sendSilence(33,silence,sizeof silence);
            if(actor&&sendSilence&&passed&&w->players[0].region==COOP_REGION_MAZE&&w->doorSealed){
                sendSilence(34,silence,sizeof silence);if(++sentSealed>=30&&webSeen&&slowSeen){FILE*f=fopen(argv[4],"w");if(f){fputs("ok",f);fclose(f);}break;}
            }
            if(!actor&&passed&&p->region==COOP_REGION_MAZE&&w->doorSealed&&receivedNear>0){
                FILE*f=fopen(argv[4],"r");if(f){fclose(f);if(++isolated>20)break;}
            }
            /* Clients keep their own camera orientation; face the authored storefront. */
            if(!aim&&p->region==COOP_REGION_AIRLOCK_EAST){p->dirX=0;p->dirY=1;p->planeX=-.66f;p->planeY=0;aim=1;}
            if(p->region==COOP_REGION_AIRLOCK_EAST&&CoopInteractPrompt(pid,1,hint,sizeof hint)){
                if(actor&&act==0&&strstr(hint,"Flare")&&p->items[0]==2&&carryGold==150)interact();
                if(actor&&act==1&&strstr(hint,"Sold out")&&flares==3&&carryGold==132)privateOk++;
                if(actor&&act==1&&privateOk&&releaseFrames>6&&strstr(hint,"Recover dropped gear")&&w->bags[0].active&&!w->bags[0].items[2])interact();
                if(actor&&act==2&&privateOk&&smokeBombs==4&&carryGold==132&&flares==3&&!w->bags[0].active){
                    passed=1;
                }
                if(!actor&&p->items[0]==7&&!smokeBombs&&carryGold==150&&!(w->stockSold[0]&1)){
                    if(w->bags[0].active)bag=1;
                    if(bag&&!w->bags[0].active&&strstr(hint,"Flare"))passed=1;
                }
            }
        }
        Sleep(10);
    }
    printf("dedicated actor=%d pass=%d state=%d inputs=%d matchFrames=%d private=%d sawBag=%d inventory=%d/%d gold=%d hint=%s status=%s\n",
        actor,passed,NetOnlineGetState(),act,n,privateOk,bag,flares,smokeBombs,carryGold,hint,NetOnlineStatusText(0));fflush(stdout);
    printf("synthetic u-law: audible received=%d, sealed received=%d, sealed sent=%d; physical audio not used\n",receivedNear,receivedSealed,sentSealed);
    printf("private web/slow HUD seen=%d/%d (manager must see neither)\n",webSeen,slowSeen);
    printf("real V down/up: guest swing seen=%d, returned to neutral with cooldown still active=%d\n",wrenchIn,wrenchClear);
    return passed&&wrenchIn&&wrenchClear&&((actor&&webSeen&&slowSeen&&sentSealed>=30)||(!actor&&isolated>20&&receivedNear>0&&receivedSealed==0))?0:4;
}
