#include "../test_common.h"
#include "lang.h"
#include "calibration.h"
#include "lockbox.h"
#include "ui_theme.h"
#include "ui_text.h"
#include "ui_field_style.h"
#include "protocol.h"
#include "ui_archive.h"
#include "tutorial.h"
#include "../../src/domain/ui/ui_overlay.h"
#include "../../src/domain/render/map_markers.h"

static int painted_mask(unsigned int *actual,int w,int h,unsigned int ink,int fromY) {
    if(w<=0 || h<=0 || w>renderW || h>renderH)return 0;
    for(int y=fromY;y+h<=renderH;y++) for(int x=0;x+w<=renderW;x++) {
        int match=1;
        for(int j=0;j<h && match;j++) for(int i=0;i<w;i++)
            if((pixels[(size_t)j*renderW+i]==ink)!=(actual[(size_t)(y+j)*renderW+x+i]==ink)){match=0;break;}
        if(match)return 1;
    }
    return 0;
}
static int painted_text(unsigned int *actual,const char *text,int small,unsigned int ink,int fromY) {
    int w=small?DrawTextSmallWidth(text)-2:TextWidthWin(text);
    int h=small?FONT_H:TextHeightWin();
    memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
    if(small) DrawTextSmallWin(0,0,text,ink);
    else DrawTextWin(0,0,text,ink);
    return painted_mask(actual,w,h,ink,fromY);
}
/* Entire glyph silhouette, not the obsolete opaque gray. The floating ink
 * is blended over the scene with a one-pixel contact shadow. */
static int floating_ink(unsigned px,unsigned ink){
    for(int sh=0;sh<=16;sh+=8){
        unsigned a=(px>>sh)&255u,c=(ink>>sh)&255u;
        if(a<(c*232u>>8)||a>((c*232u+255u*24u)>>8))return 0;
    }
    return 1;
}
static int painted_floating_label(const unsigned* actual,const char* text,unsigned ink,int fromY){
    int sc=TextScale(),w=(TextSmallLiteralWidth(text)-2)*sc,h=FONT_H*sc;
    if(w<=0||h<=0||w>renderW/2||h>renderH)return 0;
    memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
    UiDrawLiteralAtScale(0,0,text,0xffffffu,sc);
    int expected=0;
    for(int j=0;j<h;j++)for(int i=0;i<w;i++)expected+=pixels[(size_t)j*renderW+i]==0xffffffu;
    if(!expected)return 0;
    for(int y=fromY;y+h<=renderH;y++)for(int x=0;x+w<=renderW/2;x++){
        int match=1;
        for(int j=0;j<h&&match;j++)for(int i=0;i<w;i++)
            if((pixels[(size_t)j*renderW+i]==0xffffffu)!=floating_ink(actual[(size_t)(j+y)*renderW+x+i],ink)){match=0;break;}
        if(match)return 1;
    }
    return 0;
}
static int painted_literal_scale(unsigned int *actual,const char *text,int scale,unsigned ink,int fromY) {
    memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
    UiDrawLiteralAtScale(0,0,text,ink,scale);
    return painted_mask(actual,(TextSmallLiteralWidth(text)-2)*scale,FONT_H*scale,ink,fromY);
}


static int story_ink(unsigned int color) {
    int count=0;
    for(size_t i=0;i<(size_t)renderW*renderH;i++) count+=pixels[i]==color;
    return count;
}
static int story_reference(const char *text,unsigned int color) {
    memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
    int remaining=0;
    UiDossierScrolled(text,6,4,winW-12,winH,color,0,&remaining);
    CHECK(!remaining,"story reference must have enough room for every glyph");
    return story_ink(color);
}
static void test_story_copy(void) {
    const int oldW=winW,oldH=winH,oldQuality=renderScaleIndex,oldLang=g_lang;
    const int oldGuide=protocolProfile.guide,oldMap=isMapOpen,oldTraining=trainingMode;
    const int oldLock=lockActive,oldCalib=calibActive;
    const GameState oldState=currentState;
    const ProtocolRun oldRun=protocolRun;
    const StoryTrial oldTrial=ProtocolCaptureTrial();
    winW=800;winH=600;currentState=STATE_PLAYING;
    protocolRun.story=3;protocolRun.role=3;protocolRun.flags=PROTOCOL_MISSIONS|1;
    protocolProfile.guide=0;isMapOpen=trainingMode=lockActive=calibActive=0;
    for(renderScaleIndex=0;renderScaleIndex<4;renderScaleIndex++){
        InitPixels();
        CHECK(pixels!=NULL,"story UI test needs the real framebuffer");
        const size_t bytes=(size_t)renderW*renderH*sizeof *pixels;
        for(g_lang=LANG_EN;g_lang<LANG_COUNT;g_lang++){
            const char *ending=Tr("B-17 closed. The evacuation log had no blank lines.",
                                  "B-17\u5df2\u5173\u95ed\uff0c\u758f\u6563\u540d\u518c\u4e0a\u6ca1\u6709\u7a7a\u7740\u7684\u540d\u5b57\u3002");
            const int endingExpected=story_reference(ending,0xf0eae1);
            memset(pixels,0,bytes);
            ProtocolCinematicTransition(1);ProtocolCinematicDraw();
            if(story_ink(0xf0eae1)!=endingExpected)
                fprintf(stderr,"END scale=%d lang=%d expected=%d actual=%d\n",
                        renderScaleIndex,g_lang,endingExpected,story_ink(0xf0eae1));
            CHECK(story_ink(0xf0eae1)==endingExpected,"B-17 ending renders all subtitle glyphs");
            ProtocolCinematicSkip();
            for(int alarm=0;alarm<2;alarm++){
                const StoryTrial trial={.time=alarm?5.9f:6.1f,.x=2,.y=2};
                ProtocolRestoreTrial(&trial);
                int expected=story_reference(ProtocolObjective(),UI_INK);
                memset(pixels,0,bytes);
                DrawTutorialPanel();
                if(story_ink(UI_INK)!=expected)
                    fprintf(stderr,"OBJECTIVE scale=%d lang=%d alarm=%d expected=%d actual=%d\n",
                            renderScaleIndex,g_lang,alarm,expected,story_ink(UI_INK));
                CHECK(story_ink(UI_INK)==expected,"B-17 pressure objective renders all instruction glyphs");
            }
        }
    }
    winW=oldW;winH=oldH;renderScaleIndex=oldQuality;g_lang=oldLang;
    protocolProfile.guide=oldGuide;isMapOpen=oldMap;trainingMode=oldTraining;
    lockActive=oldLock;calibActive=oldCalib;currentState=oldState;
    protocolRun=oldRun;ProtocolRestoreTrial(&oldTrial);InitPixels();UiLayoutBegin();
}


static void test_training_copy(void) {
    const int oldW=winW,oldH=winH,oldQuality=renderScaleIndex,oldLang=g_lang;
    const int oldMap=isMapOpen,oldTraining=trainingMode,oldGuide=guideMode;
    const int oldStep=tutorialStep,oldDone=tutorialDone,oldLock=lockActive,oldCalib=calibActive;
    const GameState oldState=currentState;
    const float oldX=posX,oldY=posY;
    currentState=STATE_PLAYING;
    trainingMode=guideMode=1;isMapOpen=tutorialDone=lockActive=calibActive=0;
    const int sizes[][3]={{1280,720,0},{1600,900,0},{800,600,3}};
    const int steps[]={TUT_MOVE,TUT_LOOK,TUT_BEACON,TUT_SHOP,TUT_RHYTHM};
    for(size_t size=0;size<sizeof sizes/sizeof sizes[0];size++){
        winW=sizes[size][0];winH=sizes[size][1];renderScaleIndex=sizes[size][2];
        InitPixels();CHECK(pixels!=NULL,"training text test requires a framebuffer");
        const size_t bytes=(size_t)renderW*renderH*sizeof *pixels;
        for(g_lang=LANG_EN;g_lang<LANG_COUNT;g_lang++)for(size_t i=0;i<sizeof steps/sizeof steps[0];i++){
            tutorialStep=steps[i];
            /* The checkpoint has independent labels; isolate the lesson card. */
            float targetX,targetY;
            TutorialTarget(&targetX,&targetY);posX=targetX;posY=targetY;
            /* Focus borders share neutral body ink in the CPU palette; an
             * entire-frame count includes the panel perimeter. Verify the
             * exact hint glyph mask within its measured body rectangle, not
             * any border, heading, or similarly-coloured decoration. */
            const int top=UiWalletBottom(),pad=UIS(9),gap=UIS(4);
            char heading[64];
            snprintf(heading,sizeof heading,Tr("COURSE %d/%d","课程 %d/%d"),
                     TutorialStepNumber(),TutorialStepTotal());
            const char *objective=TutorialObjective(),*hint=TutorialHint();
            int w=winW*48/100;if(w>UIS(500))w=UIS(500);
            int width=w-2*pad;
            if(UiDossierMeasure(hint,width)>winH/5||TextMediumLiteralWidth(objective)>width){
                w=winW*70/100;width=w-2*pad;
            }
            if(UiDossierMeasure(hint,width)>winH*28/100){w=winW*85/100;width=w-2*pad;}
            const int x=winW-w-UIS(12)+pad;
            const int y=top+pad+UiDossierMeasure(heading,width)+gap+UiDossierMeasure(objective,width)+gap;
            const int bottom=y+UiDossierMeasure(hint,width);
            CHECK(x>=0&&x+width<=winW&&y>=0&&bottom<=winH,"training hint region remains inside screen");
            unsigned *drawn=malloc(bytes);CHECK(drawn!=NULL,"training glyph mask capture");
            memset(pixels,0,bytes);DrawTutorialPanel();memcpy(drawn,pixels,bytes);
            memset(pixels,0,bytes);int remaining=0;
            UiDossierScrolled(hint,x,y,width,bottom,UI_INK,0,&remaining);
            CHECK(!remaining,"training hint reference fits every glyph");
            int expected=0,actual=0,mismatch=0;
            const int x0=x*renderW/winW,x1=((x+width)*renderW+winW-1)/winW;
            const int y0=y*renderH/winH,y1=(bottom*renderH+winH-1)/winH;
            for(int v=y0;v<y1;v++)for(int u=x0;u<x1;u++){
                size_t n=(size_t)v*renderW+u;
                int want=pixels[n]==UI_INK,got=drawn[n]==UI_INK;
                expected+=want;actual+=got;mismatch+=(want!=got);
            }
            free(drawn);
            if(mismatch||!expected)
                fprintf(stderr,"TRAINING width=%d lang=%d step=%d expected=%d actual=%d mismatched=%d\n",
                        winW,g_lang,tutorialStep,expected,actual,mismatch);
            CHECK(expected>0&&actual==expected&&mismatch==0,"all tutorial hint glyphs remain visible");
        }
    }
    winW=oldW;winH=oldH;renderScaleIndex=oldQuality;g_lang=oldLang;isMapOpen=oldMap;
    trainingMode=oldTraining;guideMode=oldGuide;tutorialStep=oldStep;tutorialDone=oldDone;
    posX=oldX;posY=oldY;lockActive=oldLock;calibActive=oldCalib;currentState=oldState;InitPixels();UiLayoutBegin();
}

static void test_localized_map_at_minimum_quality(void){
    const int oldW=winW,oldH=winH,oldQuality=renderScaleIndex,oldLang=g_lang,oldFull=mapFullScreen;
    const int oldKey=g_bindings[ACT_MAP];
    winW=800;winH=600;renderScaleIndex=3;g_lang=LANG_ZH;mapFullScreen=1;
    g_bindings[ACT_MAP]='Y';InitPixels();
    CHECK(pixels!=NULL,"map legend test uses the minimum-quality native framebuffer");
    char text[100];
    MapStatusText(text,sizeof text,1);
    CHECK(strstr(text,"Y") && !strstr(text,"CLOSE") && !strstr(text,"MAP FREE"),
          "Chinese map status retains the rebound close key without English guidance");
    /* P6 intentionally shortens the shared-cell legend and gives it the
     * semantic metadata role; preserve exact visible-glyph coverage. */
    for(g_lang=LANG_EN;g_lang<LANG_COUNT;g_lang++){
        const unsigned noteColor=UI_INK_DIM;
        const char *note=Tr("WHITE: SHARED","白点：同格");
        memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
        UiRoleText(8,8,note,noteColor,UI_FONT_META);
        const int expected=story_ink(noteColor);
        memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
        RenderMap();
        const int actual=story_ink(noteColor);
        if(actual!=expected)
            fprintf(stderr,"MAP NOTE lang=%d expected=%d actual=%d\n",g_lang,expected,actual);
        CHECK(expected>0&&actual==expected,"all current shared-cell footnote glyphs remain visible at minimum quality");
    }
    winW=oldW;winH=oldH;renderScaleIndex=oldQuality;g_lang=oldLang;mapFullScreen=oldFull;
    g_bindings[ACT_MAP]=oldKey;InitPixels();UiLayoutBegin();
}

void TestUiScaledOverlays(void) {
    test_story_copy();
    test_training_copy();
    test_localized_map_at_minimum_quality();
    const int oldW=winW,oldH=winH,oldQuality=renderScaleIndex,oldLang=g_lang;
    const int oldHidden=hiddenIn,oldSafe=playerInSafe,oldLock=lockActive,oldCalib=calibActive;
    const float oldCooldown=calibCooldown,oldSanity=sanity;
    const int oldHideNear=hideSpotNear;
    const GameState oldState=currentState;
    winW=800;winH=600;g_lang=LANG_EN;hiddenIn=-1;hideSpotNear=-1;playerInSafe=0;lockActive=calibActive=0;calibCooldown=0;
    sanity=SanityMax()*.6f; /* P6 only presents calibration guidance when relevant. */
    for(renderScaleIndex=2;renderScaleIndex<=3;renderScaleIndex++) {
        InitPixels();
        CHECK(pixels!=NULL,"scaled overlay fixture requires its actual Windows framebuffer");
        size_t bytes=(size_t)renderW*renderH*sizeof *pixels;
        unsigned int* actual=malloc(bytes);
        CHECK(actual!=NULL,"scaled overlay fixture can snapshot framebuffer");
        currentState=STATE_SAFEHOUSE;UiLayoutBegin();UiDrawCalibration();
        memcpy(actual,pixels,bytes);
        CHECK(painted_literal_scale(actual,"EXIT",2,UI_ACCENT,renderH*2/3),
              "native quality choice preserves the entire enlarged EXIT footer glyphs");
        currentState=STATE_PLAYING;memset(pixels,0,bytes);UiLayoutBegin();DrawHUD();
        memcpy(actual,pixels,bytes);
        CHECK(painted_floating_label(actual,"RUN",UI_FIELD_DIM,renderH*2/3),
              "in-game RUN text remains visible at the bottom in low quality");
        CHECK(painted_text(actual,"HIDE TO USE",0,0x00c7d5dfu,renderH*3/4),
              "bottom calibration status displays all required glyphs");
        playerInSafe=1;memset(pixels,0,bytes);UiLayoutBegin();DrawHUD();
        memcpy(actual,pixels,bytes);
        CHECK(painted_text(actual,"HIDE TO USE",0,0x00c7d5dfu,renderH*3/4),
              "safe radius without cover never advertises CALIB READY");
        playerInSafe=0;
        sanity=SanityMax();memset(pixels,0,bytes);UiLayoutBegin();DrawHUD();
        memcpy(actual,pixels,bytes);
        CHECK(!painted_text(actual,"HIDE TO USE",0,0x00c7d5dfu,renderH*3/4),
              "full sanity without a nearby hiding spot suppresses irrelevant calibration guidance");
        sanity=SanityMax()*.6f;
        g_lang=LANG_ZH;memset(pixels,0,bytes);UiLayoutBegin();DrawHUD();
        memcpy(actual,pixels,bytes);
        CHECK(painted_floating_label(actual,"\u51b2\u523a",UI_FIELD_DIM,renderH*2/3),
              "the Chinese sprint label remains complete and bottom-left in low quality");
        g_lang=LANG_EN;
        free(actual);
    }
    winW=oldW;winH=oldH;renderScaleIndex=oldQuality;g_lang=oldLang;
    currentState=oldState;hiddenIn=oldHidden;playerInSafe=oldSafe;lockActive=oldLock;
    calibActive=oldCalib;calibCooldown=oldCooldown;sanity=oldSanity;hideSpotNear=oldHideNear;InitPixels();UiLayoutBegin();
}

void TestRunReplacementLabels(void) {
    const int oldW=winW,oldH=winH,oldQuality=renderScaleIndex,oldLang=g_lang;
    winW=800;winH=600;
    CHECK(LoopRunReplacementPending(),"replacement fixture has an actual pending prompt");
    for(renderScaleIndex=0;renderScaleIndex<4;renderScaleIndex++){
        InitPixels();
        for(g_lang=LANG_EN;g_lang<LANG_COUNT;g_lang++){
            RECT keep;RunReplacementButtonRect(0,&keep);
            const char *label=Tr("KEEP PROGRESS [ESC]",
                "保留进度 [ESC]");
            memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
            int remaining=0;
            UiDossierScrolled(label,6,4,keep.right-keep.left-2*UIS(8),winH,UI_OK,0,&remaining);
            CHECK(!remaining,"full keep label can be laid out at nominal button width");
            const int expected=story_ink(UI_OK);
            RenderFrame();
            int inside=0,outside=0;
            for(int y=0;y<renderH;y++)for(int x=0;x<renderW;x++){
                if(pixels[(size_t)y*renderW+x]!=UI_OK)continue;
                if(x*winW>=keep.left*renderW && (x+1)*winW<=keep.right*renderW &&
                   y*winH>=keep.top*renderH && (y+1)*winH<=keep.bottom*renderH)inside++;
                else outside++;
            }
            if(outside || inside!=expected)
                fprintf(stderr,"KEEP scale=%d lang=%d expected=%d inside=%d outside=%d\n",
                        renderScaleIndex,g_lang,expected,inside,outside);
            CHECK(!outside,"keep lettering must never reach a different hitbox");
            CHECK(inside==expected,"every glyph of the keep label fits inside its clickable bounds");
        }
    }
    winW=oldW;winH=oldH;renderScaleIndex=oldQuality;g_lang=oldLang;
    InitPixels();UiLayoutBegin();
}
