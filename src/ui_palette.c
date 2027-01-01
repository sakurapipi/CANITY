#include "world_api.h"
#include "lockbox.h"
#include "airlock.h"
#include "tactical_256.h"
#include "tactical_tools.h"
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
    /* The menu reflects the selected preference. A pending run advertises
       its own tier in the Continue caption, never by changing the theme. */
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
        {0x79CDF2,0xF2E8D2,0x0C1214,0x182023,0x29434B,0x567B8A,0x223034},
        {0xA99AFF,0xF2E8D2,0x0C1214,0x182023,0x39354A,0x8B7CA6,0x272D35},
        {0xF0C45A,0xF2E8D2,0x0C1214,0x182023,0x493D27,0xA58556,0x332D22},
        {0xF12B1C,0xF2E8D2,0x0C1214,0x182023,0x462A24,0x9A4D3E,0x382722}};
    int tier = UiThemeTier();
    return colors[tier][role >= 0 && role < 7 ? role : 0];
}

/* Keep body ink brighter than the accent, especially for blood-red contracts.
   Non-colour signatures and explicit semantic warning/reward colours remain. */
unsigned UiThemeText(int role) {
    /* Neutral high contrast paper ink; the threat hue belongs to marks,
       not the legibility or chromatic adaptation of body text. */
    const unsigned ink[4]={0xF2E8D2,0xD5C6AD,0xBAAB94,0xFFF3DE};
    return ink[role>=0 && role<4?role:0];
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

/* Low sanity: restrained peripheral physiological stress, no eye cutouts,
   no foreground motion over an instrument, no reticle displacement. */
void UiDreamFrame(void){
    if(currentState!=STATE_PLAYING || !vignetteOn || (isMapOpen&&mapFullScreen) ||
       hiddenIn>=0 || calibActive || lockActive || exitChoiceOpen ||
       TacticalPanelOpen() || Tact256WheelOpen() || air.phase || winW<160 || winH<120)return;
    float stress=fmaxf(0.f,(.62f-sanity/fmaxf(1.f,SanityMax()))/.62f);
    if(stress<=0.f)return;
    float breath=(float)(.65+.35*sin(g_timeSec*1.1));
    int span=UIS(8);if(span<2)span=2;
    unsigned color=UiThemeTier()==3?0xA92C1F:0x713A27;
    const int top=winH/5,bottom=winH*4/5;
    for(int i=0;i<span;i++){
        float a=stress*(1.f-(float)i/span)*(.10f+.16f*breath);
        BlendRectWin(i,top,i+1,bottom,color,a);
        BlendRectWin(winW-i-1,top,winW-i,bottom,color,a);
    }
    for(int j=0;j<9;j++){
        unsigned phase=(unsigned)(g_timeSec*5);
        int y=top+(int)((phase*37u+j*137u)% (unsigned)(bottom-top));
        float a=stress*.16f;int x=j%2?0:winW-span;
        BlendRectWin(x,y,x+span/2+1,y+1,color,a);
    }
}
