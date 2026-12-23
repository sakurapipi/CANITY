#include "threat_tier.h"
#include "save.h"
#include "common.h"
#include "ui_theme.h"
#include "ui.h"
#include "present_api.h"
#include "economy.h"
#include "state.h"
#include "threat.h"
#include "loop_api.h"
#include "player_api.h"
#include "render.h"
static int IsRunSurface(GameState state) {
    return state==STATE_PLAYING || state==STATE_SAFEHOUSE || state==STATE_PAUSED ||
           state==STATE_SKILL_PICK || state==STATE_GAMEOVER;
}
int UiThemeTier(void) {
    if(currentState==STATE_MAIN_MENU && SaveHasPendingRun() && MainMenuContinueFocused())
        return SavePendingThreatTier();
    const int overlay=currentState==STATE_SETTINGS || currentState==STATE_HELP ||
                      currentState==STATE_BESTIARY;
    if(!IsRunSurface(currentState) && !(overlay && IsRunSurface(prevState)))return PreviewThreatTier();
    /* Training/guide intentionally suppress gameplay threat boosts. Do not
       use that mechanical zero to paint their HUD or nested pause pages. */
    if(trainingMode || guideMode)return PreviewThreatTier();
    return CurrentRunThreatTier();
}
unsigned int UiThemeColor(int role) {
    static const unsigned int colors[4][7] = {
        {0x79CDF2, 0xF0F5FF, 0x0B111B, 0x172433, 0x294D6C, 0x4C718D, 0x243F56},
        {0xA99AFF, 0xEEE8FF, 0x10101D, 0x26213D, 0x4F4270, 0x7E6C9D, 0x3C3159},
        {0xF0C45A, 0xFFF2CF, 0x16140B, 0x302918, 0x665221, 0xA58535, 0x493B1D},
        {0xF12B1C, 0xF1E5CF, 0x0C0708, 0x210D0E, 0x581718, 0x9A3029, 0x3C1015}};
    int tier = UiThemeTier();
    return colors[tier][role >= 0 && role < 7 ? role : 0];
}

/* Keep body ink brighter than the accent, especially for blood-red contracts.
   Non-colour signatures and explicit semantic warning/reward colours remain. */
unsigned UiThemeText(int role) {
    const unsigned hi=UiThemeColor(1),lo=UiThemeColor(5);
    const int weight=role==1?52:role==2?25:role==3?100:80;
    unsigned out=0;
    for(int i=0;i<24;i+=8)out|=((((hi>>i)&255)*weight+((lo>>i)&255)*(100-weight))/100)<<i;
    return out;
}

/* Blood tier: broken registration rails, dry stains, hanging filaments and
 * interrupted warning bars. Confined to gutters: no scene warp or strobe. */
void UiDecayFrame(void) {
    int tier = UiThemeTier();
    if (tier < 2 || winW < 100 || winH < 100)
        return;
    int red = tier == 3, gutter = UIS(red ? 17 : 9), count = red ? 44 : 18;
    if (gutter > winW / 30)
        gutter = winW / 30;
    for (int i = 0; i < count; i++) {
        int y = (i * 83 + 11) % winH, x = i % 2 ? winW - gutter : 0;
        int length = UIS(4 + i % 9);
        BlendRectWin(x, y, x + gutter, y + UIS(1), red ? 0x78251C : UI_EDGE, .9f);
        BlendRectWin(x + gutter / 2, y, x + gutter / 2 + 1, y + length, red ? 0xB53D29 : UI_ACCENT,
                     .6f);
        if (red) {
            int tooth = UIS(2 + i % 5);
            for (int row = 0; row < tooth; row++)
                BlendRectWin(x, y + row, x + gutter - row, y + row + 1, 0x060708, .95f);
            if (i % 4 == 0) {
                BlendRectWin(x + 2, y + 2, x + gutter - 2, y + 3, 0xC1AA87, .45f);
                for (int wire = 0; wire < 3; wire++)
                    BlendRectWin(x + 2 + wire * 3, y + 4, x + 3 + wire * 3, y + length + wire * 2,
                                 0x4E2925, .8f);
            }
        }
    }
    if (red)
        for (int i = 0; i < 19; i++) {
            int x = winW * (i + 1) / 20, span = UIS(7 + i % 5);
            BlendRectWin(x, 1, x + span, 3, 0xAC3727, .8f);
            BlendRectWin(x + 2, 4, x + span / 2, 5, 0x725044, .6f);
            BlendRectWin(x, winH - 3, x + span / 2, winH - 1, 0x551B18, .8f);
        }
}
void UiCorrodeRect(int x0, int y0, int x1, int y1) {
    int tier = UiThemeTier();
    if (tier < 2 || x1 - x0 < 20 || y1 - y0 < 16)
        return;
    int red = tier == 3, depth = red ? UIS(9) : UIS(4);
    if (depth > (y1 - y0) / 5)
        depth = (y1 - y0) / 5;
    unsigned seed = (unsigned)(x0 * 127 + y0 * 331 + x1 * 17);
    int count = red ? 17 : 6;
    for (int i = 0; i < count; i++) {
        seed = seed * 1664525u + 1013904223u;
        int x = x0 + 3 + (int)(seed % (unsigned)(x1 - x0 - 9));
        int len = 2 + (int)(seed % (red ? 9u : 5u));
        /* Scrape only the topmost 2px; deeper damage belongs at corners. */
        BlendRectWin(x, y0, x + len < x1 ? x + len : x1, y0 + 2, 0x080B0D, .95f);
        if (red && (i % 3 == 0)) {
            int xx = i % 2 ? x0 + 2 : x1 - 4;
            for (int row = 0; row < depth; row++) {
                BlendRectWin(xx, y0 + row, xx + 1 + (row % 2), y0 + row + 1, 0x07090B, .95f);
                BlendRectWin(xx, y1 - 1 - row, xx + 1, y1 - row, 0xBA5135, .48f);
            }
        }
    }
    if (red)
        for (int side = 0; side < 2; side++) {
            int x = side ? x1 - 4 : x0 + 1;
            for (int n = 0; n < 4; n++) {
                int y = y0 + 4 + (y1 - y0 - 8) * (n + 1) / 5;
                BlendRectWin(x, y, x + 3, y + 2, 0x9B3527, .8f);
                BlendRectWin(x + 1, y + 2, x + 2, y + 5, 0x342121, .9f);
            }
        }
}

/* Original weirdcore collage: photocopied eye cutouts, misregistered red/cyan
 * ink, torn paper and registration marks. No full-screen strobe or text mask. */
void UiDreamFrame(void) {
    if (currentState == STATE_PAUSED ||
        (currentState == STATE_SETTINGS && prevState == STATE_PAUSED))
        return;
    if (winW < 160 || winH < 120)
        return;
    int live = currentState == STATE_PLAYING;
    float ratio = live ? sanity / fmaxf(1.0f, SanityMax()) : .55f;
    float stress = live ? fmaxf(0, (.62f - ratio) / .62f) : .16f;
    if (live && (!vignetteOn || stress <= 0))
        return;
    int w = UIS(45), h = UIS(19), pad = UIS(9);
    if (w > winW / 10)
        w = winW / 10;
    if (h > winH / 16)
        h = winH / 16;
    int drift = (int)(sinf((float)g_timeSec * .34f) * UIS(3));
    for (int side = 0; side < 2; side++) {
        int cx = side ? winW - pad - w : pad + w, cy = winH / 3 + side * winH / 5 + drift;
        float alpha = live ? .12f + stress * .24f : .15f;
        /* The existing dream collage outside play is intentionally unchanged.
         * In play only two tiny patches animate; no RNG or mutable clock. */
        int lid=h,gaze=2,irisRadius=h/2;
        unsigned paper=0xDAD8CC,ink=0x181A22;
        if(live) {
            const double now=g_timeSec;
            const float inward=side?-1.f:1.f;
            const float shift=(float)sin(now*.70 + side*.85);
            gaze=(int)(inward*w*.08f + shift*w*(.09f+.09f*stress));
            /* One gentle, staggered blink per 5.8s, always leaving a slit.
             * Rise/fall have zero slope at their ends; no brightness pulse. */
            const double phase=fmod(now+(side?.71:0),5.8);
            float shut=1.f-fminf(1.f,(float)fabs(phase-3.0)/.39f);
            shut=shut*shut*(3.f-2.f*shut);
            lid=(int)(h*(1.f-.84f*shut)+.5f);
            if(lid<1)lid=1;
            irisRadius=(int)(h*(.50f+.13f*stress));
            int shade=(int)(32.f*stress);
            paper=(unsigned)((218-shade)<<16|(216-shade)<<8|(204-shade));
        }
        for (int y = -lid; y <= lid; y++) {
            int half = (int)(w * (1.0f - fabsf((float)y) / (float)lid));
            BlendRectWin(cx - half, cy + y, cx + half + 1, cy + y + 1, paper, alpha);
            if (abs(y) < (live?(lid+1)/2:h/2)) {
                int iris = irisRadius - abs(y) / 2;
                int lo=cx+gaze-iris,hi=cx+gaze+iris;
                /* Clip the entire iris to the eyelid's painted scanline. */
                if(lo<cx-half)lo=cx-half;
                if(hi>cx+half+1)hi=cx+half+1;
                BlendRectWin(lo, cy + y, hi, cy + y + 1, ink,alpha + .15f);
                int pupil=live?cx+gaze:cx;
                BlendRectWin(pupil-1,cy+y,pupil+2,cy+y+1,0x900F1B,alpha);
            }
        }
        for (int i = 0; i < 7; i++) {
            int x = side ? winW - pad - UIS(2 + i % 3) : pad + UIS(i % 3);
            int y = winH / 5 + i * winH / 13;
            BlendRectWin(x, y, x + UIS(2), y + UIS(8 + i % 4), i % 2 ? 0xBC1827 : 0x87BDD0,
                         .12f + stress * .25f);
        }
    }
}
