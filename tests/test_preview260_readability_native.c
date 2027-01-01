/* Isolated native capture of actual UI draw functions, layout and action
 * routing; game states/seeds are staged, not represented as a natural run. */
#include "rc4_room_walk_helpers.h"
#include "ui_pages.h"
#include "tactical_tools.h"
#include "lockbox.h"
#include "airlock.h"
#include "tutorial.h"
void DrawTutorialPanel(void);
static unsigned backing[2560*1440];
static int passed,failed,slotKeys,dialDigits,ft,mode,roomPage;
static RECT card;
#define CK(v) do{if(!(v)){++failed;fprintf(stderr,"line %d: %s (%dx%d lang=%d)\n",__LINE__,#v,winW,winH,g_lang);}else ++passed;}while(0)
unsigned * __wrap_PlatAcquireTarget(int w,int h){return w*h<=2560*1440?backing:NULL;}
void __wrap_PlatWindowSize(int *w,int *h){*w=winW;*h=winH;}
void __real_UiFitSettingLine(RECT,const char*,unsigned,int);
void __wrap_UiFitSettingLine(RECT r,const char *s,unsigned c,int a){
    if(mode==1 && !strncmp(s,"TAB",3)){AchGeo g;AchCompute(&g);
        CK(r.bottom<g.panel.bottom && r.top>=g.stripY1 && r.bottom-r.top>0);ft++;}
    if(mode==2 && s[0]=='['&&s[strlen(s)-1]==']'&&r.top<winH/3){
        int bw=(TextSmallLiteralWidth(s)-2)*winW/renderW,bh=FONT_H*winH/renderH;
        CK(r.right-r.left>=bw && r.bottom-r.top>=bh);slotKeys++;
    }
    __real_UiFitSettingLine(r,s,c,a);
}
void __real_UiDrawLiteralAtScale(int,int,const char*,unsigned,int);
void __wrap_UiDrawLiteralAtScale(int x,int y,const char *s,unsigned col,int k){
    if(mode==3&&s[0]>='0'&&s[0]<='9'&&!s[1]){CK(k==2);CK(x>=0&&y>=0&&x<winW&&y<winH);++dialDigits;}
    __real_UiDrawLiteralAtScale(x,y,s,col,k);
}
void __real_UiTrack(int,int,int,int,const char *);
void __wrap_UiTrack(int x,int y,int w,int h,const char*s){
    if(mode==4&&!strcmp(s,"practice controls")){card=(RECT){x,y,x+w,y+h};++roomPage;}
    __real_UiTrack(x,y,w,h,s);
}
static void pnginput(const char *name){
    char file[100];snprintf(file,sizeof file,"%s-%dx%d-%s.ppm",name,winW,winH,g_lang==LANG_ZH?"zh":"en");
    FILE *fp=fopen(file,"wb");if(!fp)exit(8);fprintf(fp,"P6\n%d %d\n255\n",renderW,renderH);
    unsigned char *row=malloc(3*(size_t)renderW);if(!row)exit(8);
    for(int y=0;y<renderH;y++){for(int x=0;x<renderW;x++){
        unsigned c=pixels[y*renderW+x];row[x*3]=c>>16;row[x*3+1]=c>>8;row[x*3+2]=c;}
        fwrite(row,3,renderW,fp);}free(row);fclose(fp);
}
static void clearbuf(void){memset(pixels,0,renderW*renderH*sizeof *pixels);}
int main(void){
    if(!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    (void)capture;(void)aim;
    resIndex=0;renderScaleIndex=0;winW=800;winH=600;InitPixels();
    LoadSettings();ResetRunModeFlags();currentState=STATE_PLAYING;
    TacticalResetRun(); lockActive=0;calibActive=0;trainingMode=0;
    const int sizes[][2]={{800,600},{1280,720},{1920,1080},{2560,1440}};
    for(int j=0;j<4;j++){
        winW=sizes[j][0];winH=sizes[j][1];resIndex=RES_AUTO;
        for(int k=0;k<RES_COUNT;k++)if(resolutions[k][0]==winW&&resolutions[k][1]==winH)resIndex=k;
        InitPixels();CK(renderW==winW&&renderH==winH);
        for(int lng=0;lng<2;lng++){
            g_lang=lng?LANG_ZH:LANG_EN;clearbuf();mode=1;ft=0;UiDrawAchievementsPage(GetMenuGeo());CK(ft==1);
            if(j<=1)pnginput("achievements");
            clearbuf();mode=2;slotKeys=0;CK(TacticalInputKey('J',0));CK(TacticalPanelOpen());TacticalDrawPanel();CK(slotKeys==4);
            if(j<=1)pnginput("quick-slots");
            CK(TacticalInputKey(VK_ESCAPE,0));CK(!TacticalPanelOpen());
            clearbuf();mode=3;dialDigits=0;
            containers[0].active=1;containers[0].locked=1;containerCount=1;
            LockOpenFor(0,LOCK_TYPE_DIAL);DrawLockOverlay();CK(dialDigits==3);if(j<=1)pnginput("dial");CloseLockOverlay();
            if(j==1){
                clearbuf();mode=4;roomPage=0;trainingMode=1;guideMode=0;tutorialDone=0;air.phase=AIR_ENTRY;
                DrawTutorialPanel();CK(roomPage==1);
                int unit=winH/8;int northRight=winW/2+3*unit/2;
                CK(card.left>=northRight && card.right<=winW && card.top>=0 && card.bottom<=winH);
                pnginput("training-north");trainingMode=0;air.phase=0;
            }
        }
    }
    printf("T10 drawing/hit layout entries: %d pass / %d fail; real plate, binding chips, dials and north-cell rectangles.\n",passed,failed);
    return failed?1:0;
}
