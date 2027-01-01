#include "coop/coop_session.h"
#include "state.h"
#include "loop_api.h"
#include "player_api.h"
#include "present_api.h"
#include "plat.h"
#include "tactical_tools.h"
#include "tactical_256.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

static int coopBindings[CK_TOTAL]={'V','B','G','H','K','U','N',VK_RETURN,VK_BACK};
static int loaded;
static FILE *KeyFile(int write){
    const wchar_t *base=_wgetenv(L"CANITY_DATA_DIR");
    wchar_t path[520];
    if(!base || !*base || wcslen(base)>480)return NULL;
    swprintf(path,520,L"%ls\\coop_keys.ini",base);
    return _wfopen(path,write?L"wb":L"rb");
}
static int AllowedKey(int k){
    return (k>='A' && k<='Z' && !strchr("WASDEY",k)) || k==VK_BACK || k==VK_RETURN;
}
int CoopKey(int action){
    if(!loaded){
        loaded=1;
        FILE *f=KeyFile(0);
        if(f){
            int temp[CK_TOTAL],ok=1;
            for(int i=0;i<CK_TOTAL && ok;i++){
                if(fscanf(f,"%d",&temp[i])!=1 || !AllowedKey(temp[i])){ok=0;break;}
                for(int j=0;j<i;j++)if(temp[i]==temp[j])ok=0;
            }
            fclose(f);
            if(ok)memcpy(coopBindings,temp,sizeof coopBindings);
        }
    }
    return (unsigned)action<CK_TOTAL?coopBindings[action]:0;
}
const char *CoopKeyLabel(int action){
    static char names[CK_TOTAL][2];
    int k=CoopKey(action);
    if(!k)return "?";
    if(k==VK_RETURN)return "Enter";
    if(k==VK_BACK)return "Backspace";
    names[action][0]=(char)k;
    return names[action];
}
int CoopRebind(int a,int k){
    if((unsigned)a>=CK_TOTAL||!AllowedKey(k))return 0;
    int old=CoopKey(a);
    int next[CK_TOTAL];
    memcpy(next,coopBindings,sizeof next);
    for(int i=0;i<CK_TOTAL;i++)if(next[i]==k)next[i]=old;
    next[a]=k;
    FILE *f=KeyFile(1);if(!f)return 0;
    int ok=1;
    for(int i=0;i<CK_TOTAL;i++)if(fprintf(f,"%d ",next[i])<0)ok=0;
    if(fclose(f)!=0 || !ok)return 0;
    memcpy(coopBindings,next,sizeof next);
    return 1;
}

static struct {unsigned match;int floor,active,armed,sent;float hold;} vote;
float CoopLeaveProgress(void){return vote.hold/1.25f;}
static unsigned VoteInput(float dt,unsigned buttons){
    const CoopWorldState*w=CoopWorld();
    if(!w->active || (w->floorPhase!=COOP_TRANS_SEALED_STAGE && w->floorPhase!=COOP_TRANS_ENDLESS_NODE)
       || (buttons&COOP_BTN_MENU_OPEN) || PlatKeyDown(VK_ESCAPE)){
        memset(&vote,0,sizeof vote);return buttons;
    }
    if(!vote.active || vote.match!=w->matchId || vote.floor!=w->floor){
        memset(&vote,0,sizeof vote);vote.active=1;vote.match=w->matchId;vote.floor=w->floor;
    }
    int next=PlatKeyDown(CoopKey(CK_NEXT)),leave=PlatKeyDown(CoopKey(CK_LEAVE));
    if(w->roster.mode==COOP_MODE_ENDLESS &&
       (w->floorPhase!=COOP_TRANS_ENDLESS_NODE || w->floor%5!=0))leave=0;
    if(!next && !leave){vote.armed=1;vote.hold=0;vote.sent=0;return buttons;}
    if(!vote.armed || vote.sent || (next&&leave)){vote.armed=0;vote.hold=0;return 0;}
    if(next){vote.sent=1;return COOP_BTN_CONFIRM_ADVANCE;}
    vote.hold+=fminf(dt,.05f);
    if(vote.hold>=1.25f){vote.sent=1;return COOP_BTN_EXTRACT;}
    return 0;
}


/* Pure input frame separation:
 * Hardware keyboard/mouse queries happen ONLY here at the platform boundary.
 * Authoritative simulation in coop_sim.c consumes CoopInputFrame exclusively. */

static float lookYaw,lookPitch;
void CoopInputRecordLook(float yaw,float pitch) {
    if (isfinite(yaw) && isfinite(pitch)) { lookYaw+=yaw; lookPitch+=pitch; }
}
void CoopInputConsumeLook(CoopInputFrame *frame) {
    if(frame) { frame->turnYawDelta=lookYaw; frame->turnPitchDelta=lookPitch; }
    lookYaw=lookPitch=0;
}
void CoopInputClear(CoopInputFrame *frame) {
    if (!frame) return;
    memset(frame, 0, sizeof(*frame));
    frame->selectedItem = -1;
}

void CoopInputSampleDesktop(CoopInputFrame *out, unsigned int seq, float dt) {
    (void)dt;
    if (!out) return;
    CoopInputClear(out);
    out->seq = seq;

    if (!PlatFocused() || currentState==STATE_PAUSED || currentState==STATE_SETTINGS) {
        CoopInputConsumeLook(NULL);
        memset(&vote,0,sizeof vote);
        out->focusLost = 1;
        return;
    }

    CoopInputConsumeLook(out);
    float fwd = 0.0f, str = 0.0f;
    if (ActionIsDown(ACT_MOVE_FWD))   fwd += 1.0f;
    if (ActionIsDown(ACT_MOVE_BACK))  fwd -= 1.0f;
    if (ActionIsDown(ACT_MOVE_RIGHT)) str += 1.0f;
    if (ActionIsDown(ACT_MOVE_LEFT))  str -= 1.0f;
    out->moveForward = fwd;
    out->moveStrafe = str;

    unsigned int btns = 0u;
    if (ActionIsDown(ACT_SPRINT))     btns |= COOP_BTN_SPRINT;
    if (ActionIsDown(ACT_FLASHLIGHT)) btns |= COOP_BTN_FLASH;
    if (ActionIsDown(ACT_INTERACT))   btns |= COOP_BTN_INTERACT;
    if (ActionIsDown(ACT_THROW))      btns |= COOP_BTN_THROW;
    if (ActionIsDown(ACT_SWING))      btns |= COOP_BTN_WRENCH;
    if (ActionIsDown(ACT_DECOY))      btns |= COOP_BTN_ABILITY;
    if (ActionIsDown(ACT_ARM_DECOY))  btns |= COOP_BTN_ARM_DECOY;
    if (ActionIsDown(ACT_MINIMAP))    btns |= COOP_BTN_TAB;
    /* C4 cooperative action bindings (sampled cleanly into pure input frame). */
    if (PlatKeyDown(CoopKey(CK_RESCUE)))             btns |= COOP_BTN_REVIVE;
    if (PlatKeyDown(CoopKey(CK_DRAG)))             btns |= COOP_BTN_DRAG;
    if (PlatKeyDown(CoopKey(CK_AGREE)))             btns |= COOP_BTN_EMERG_AGREE;
    if (PlatKeyDown(CoopKey(CK_RECALL)))             btns |= COOP_BTN_RECALL_ACTION;
    if (PlatKeyDown(VK_SPACE))        btns |= COOP_BTN_SPECTATE_NEXT;
    if (PlatKeyDown(VK_MENU)) {
        btns |= COOP_BTN_ALT_ABILITY;
        if(PlatKeyDown('Y')){
            /* Explicit consent chord never spends an ability or accepts a seal. */
            btns &= ~(COOP_BTN_ABILITY|COOP_BTN_EMERG_AGREE);
            btns |= COOP_BTN_ECHO_OPT_IN;
        }
    }
    if (ActionIsDown(ACT_INTERACT))   btns |= COOP_BTN_SEAL_LONG;
    if (PlatKeyDown(CoopKey(CK_SEAL)))             btns |= COOP_BTN_SEAL_SHORT;
    if (TacticalPanelOpen() || Tact256WheelOpen() || (isMapOpen && mapFullScreen)) {
        btns |= COOP_BTN_MENU_OPEN;
    }
    out->buttons = VoteInput(dt,btns);
    out->selectedItem = throwSelected;
}
