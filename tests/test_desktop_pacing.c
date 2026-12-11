/* Native deterministic scheduler contract: no window, live input, clock or saves. */
#include "common.h"
#include "desktop_pacing.h"
#include <stdio.h>

static int checks, failed, edge, consumed, ticks, clears;
#define CHECK(e) do { ++checks; if (!(e)) { ++failed; fprintf(stderr,"%d: %s\n",__LINE__,#e); } } while(0)
static void tick(void) { ++ticks; if (edge) ++consumed; }
static void clear(void) { ++clears; edge=0; }

static void check_caps(void) {
    const int caps[] = {30, 60, 120, 144, 0};
    for (unsigned c=0; c<sizeof(caps)/sizeof(caps[0]); ++c) {
        DesktopFramePacer p={-1,0.0};
        int rendered=0,waitCalls=0;
        double accum=0.0; ticks=clears=consumed=edge=0;
        for (int i=0;i<4800;++i) {
            double now=(i+1)/4800.0, previous=i/4800.0;
            DesktopAdvanceLogic(&accum,now-previous,LOGIC_STEP,tick,clear);
            rendered += DesktopFrameReady(&p,1,caps[c],now,1);
            waitCalls += DesktopFrameWaitMs(&p,now+LOGIC_STEP-accum,now)!=0;
        }
        CHECK(rendered==(caps[c] ? caps[c] : 4800));
        CHECK((caps[c]==0)==(waitCalls==0));
        CHECK(ticks==120 && ticks==clears);
        printf("cap %3d: %4d ready / 4800 opportunities, %3d logic ticks, %d waits requested\n",
               caps[c],rendered,ticks,waitCalls);
    }
}

int main(void) {
    DesktopFramePacer p={-1,0.0};
    check_caps();
    CHECK(DesktopFrameReady(&p,1,30,0,0));
    CHECK(DesktopFrameWaitMs(&p,LOGIC_STEP,0)==9); /* wake for input/tick before 33ms cap */
    CHECK(!DesktopFrameReady(&p,1,30,0.001,1));  /* dirty cannot bypass a user's cap */
    CHECK(DesktopFrameReady(&p,1,0,0.001,0));    /* no stale deadline from old cap */
    CHECK(DesktopFrameWaitMs(&p,0.020,0.001)==0);
    CHECK(!DesktopFrameReady(&p,0,0,0.002,0));   /* unfocused/minimized/menu */
    CHECK(DesktopFrameWaitMs(&p,0.020,0.002)>0);
    CHECK(DesktopFrameReady(&p,0,0,0.003,1));    /* idle UI can repaint on demand */
    CHECK(DesktopFrameReady(&p,1,144,0.005,0));  /* regain focus without old deadline */
    CHECK(!DesktopFrameReady(&p,1,144,0.006,0));
    CHECK(DesktopFrameReady(&p,1,144,1.005,0));  /* one render, not a burst after a stall */
    CHECK(!DesktopFrameReady(&p,1,144,1.005,0));
    CHECK(DesktopFrameWaitMs(&p,1.0,1.006)==0); /* already owes a logic update */

    double accum=0.0;
    ticks=clears=consumed=0; edge=1;            /* a press & release between ticks */
    DesktopAdvanceLogic(&accum,LOGIC_STEP*0.25,LOGIC_STEP,tick,clear);
    CHECK(edge && consumed==0 && clears==0);
    DesktopAdvanceLogic(&accum,LOGIC_STEP*0.25,LOGIC_STEP,tick,clear);
    CHECK(edge && consumed==0 && clears==0);
    DesktopAdvanceLogic(&accum,LOGIC_STEP*2.6,LOGIC_STEP,tick,clear);
    CHECK(ticks==3 && clears==3 && consumed==1 && !edge);
    DesktopAdvanceLogic(&accum,1.0,LOGIC_STEP,tick,clear);
    CHECK(ticks==19 && accum==0.0 && consumed==1);
    printf("frame pacing: %s (%d checks)\n",failed ? "FAIL" : "PASS",checks);
    return failed!=0;
}
