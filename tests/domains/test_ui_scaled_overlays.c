#include "../test_common.h"
#include "lang.h"
#include "calibration.h"
#include "lockbox.h"
#include "ui_theme.h"
#include "../../src/domain/ui/ui_overlay.h"

static int painted_text(unsigned int *actual,const char *text,int small,unsigned int ink,int fromY) {
    int w=small?DrawTextSmallWidth(text)-2:TextWidthWin(text);
    int h=small?FONT_H:TextHeightWin();
    memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
    if(small) DrawTextSmallWin(0,0,text,ink);
    else DrawTextWin(0,0,text,ink);
    if(w<=0 || h<=0 || w>renderW || h>renderH)return 0;
    for(int y=fromY;y+h<=renderH;y++) for(int x=0;x+w<=renderW;x++) {
        int match=1;
        for(int j=0;j<h && match;j++) for(int i=0;i<w;i++)
            if((pixels[(size_t)j*renderW+i]==ink)!=(actual[(size_t)(y+j)*renderW+x+i]==ink)){match=0;break;}
        if(match)return 1;
    }
    return 0;
}

void TestUiScaledOverlays(void) {
    const int oldW=winW,oldH=winH,oldQuality=renderScaleIndex,oldLang=g_lang;
    const int oldHidden=hiddenIn,oldSafe=playerInSafe,oldLock=lockActive,oldCalib=calibActive;
    const float oldCooldown=calibCooldown;
    const GameState oldState=currentState;
    winW=800;winH=600;g_lang=LANG_EN;hiddenIn=-1;playerInSafe=0;lockActive=calibActive=0;calibCooldown=0;
    for(renderScaleIndex=2;renderScaleIndex<=3;renderScaleIndex++) {
        InitPixels();
        CHECK(pixels!=NULL,"scaled overlay fixture requires its actual Windows framebuffer");
        size_t bytes=(size_t)renderW*renderH*sizeof *pixels;
        unsigned int* actual=malloc(bytes);
        CHECK(actual!=NULL,"scaled overlay fixture can snapshot framebuffer");
        currentState=STATE_SAFEHOUSE;UiLayoutBegin();UiDrawCalibration();
        memcpy(actual,pixels,bytes);
        CHECK(painted_text(actual,"EXIT",1,UI_ACCENT,renderH*2/3),
              "calibration draws the entire EXIT word in the low quality footer");
        currentState=STATE_PLAYING;memset(pixels,0,bytes);UiLayoutBegin();DrawHUD();
        memcpy(actual,pixels,bytes);
        CHECK(painted_text(actual,"RUN",0,0x00A0A0A0u,renderH*2/3),
              "in-game RUN text remains visible at the bottom in low quality");
        CHECK(painted_text(actual,"HIDE TO USE",0,0x00505050u,renderH*3/4),
              "bottom calibration status displays all required glyphs");
        free(actual);
    }
    winW=oldW;winH=oldH;renderScaleIndex=oldQuality;g_lang=oldLang;
    currentState=oldState;hiddenIn=oldHidden;playerInSafe=oldSafe;lockActive=oldLock;
    calibActive=oldCalib;calibCooldown=oldCooldown;InitPixels();UiLayoutBegin();
}
