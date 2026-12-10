/* Candidate ghost crown. Only controls the emission of one NEW player
 * footstep; it never mutates existing suspicion, sight or earlier sounds. */
#include "common.h"
#include "skills.h"
#include "plan20_prototypes.h"
#include "player_api.h"
#include "world_api.h"
#include "state.h"
#include "player_tick.h"

static float charge, windowLeft, cooldown;
static int armed;
void BalanceGhostReset(void) {
    charge=windowLeft=cooldown=0; armed=0;
}
void BalanceGhostCapture(float out[4]) {
    if(!out)return;
    out[0]=charge; out[1]=windowLeft; out[2]=cooldown; out[3]=(float)armed;
}
int BalanceGhostRestore(const float in[4]) {
    if(!in || !isfinite(in[0]) || !isfinite(in[1]) || !isfinite(in[2]) ||
       in[0]<0 || in[0]>3 || in[1]<0 || in[1]>2 || in[2]<0 || in[2]>12 ||
       (in[3]!=0 && in[3]!=1))return 0;
    if ((in[2]>0 && (in[3]!=0 || in[0]>0 || in[1]>0)) ||
        (in[3]!=0 && (in[0]<3 || in[1]>0)) ||
        (in[1]>0 && in[0]>0))return 0;
    charge=in[0]; windowLeft=in[1]; cooldown=in[2]; armed=(int)in[3];
    return 1;
}
void BalanceGhostTick(float dt,int isMoving) {
    if(!Plan20PrototypeEnabled(P20_GHOST_STEP) || !SkillGhostFormOwned()) {
        BalanceGhostReset(); return;
    }
    if(!isfinite(dt) || dt<=0)return;
    if(cooldown>0){cooldown=fmaxf(0,cooldown-dt);return;}
    if(windowLeft>0){windowLeft=fmaxf(0,windowLeft-dt);return;}
    if(armed) {
        /* A prerequisite already silences the first 3s. Do not spend two effects
         * on one footstep; a fully charged crown may carry one step into light. */
        if(isMoving && PlayerQuietStepTime()<=0){armed=0;charge=0;windowLeft=2;}
        return;
    }
    if(isMoving || flashlightOn){charge=0;return;}
    charge=fminf(3,charge+dt); if(charge>=3)armed=1;
}
int BalanceGhostSuppressFootstep(void) {
    if(!Plan20PrototypeEnabled(P20_GHOST_STEP) || !SkillGhostFormOwned() ||
       windowLeft<=0)return 0;
    windowLeft=charge=0; armed=0; cooldown=12; return 1;
}
