/* Production render + public input gate. Fixture setup explicitly selects
 * floors/cameras; these captures do not claim a natural eight-floor run. */
#include "rc4_room_walk_helpers.h"
#include "environment_facility_p1.h"
#include "skills.h"
#include "ui_menu.h"
#include "training_drills_256.h"
#include "tutorial.h"
#include "airlock.h"
#include "vertical258.h"
void DrawTutorialPanel(void);
void UiDrawCover(void);
void UiDrawRoomHint(void);
static int checks,fail,roomSeen,hideSeen,lines;
#define CK(a) do{++checks;if(!(a)){++fail;fprintf(stderr,"FAIL %d %s, window %dx%d f%d lng%d\n",__LINE__,#a,winW,winH,currentLevel,g_lang);}}while(0)
void __wrap_PlatWindowSize(int*w,int*h){*w=winW;*h=winH;}
void __real_UiTrack(int,int,int,int,const char*);
void __wrap_UiTrack(int x,int y,int w,int h,const char*s){
    if(s&&(!strcmp(s,"room controls")||!strcmp(s,"hide status")||!strcmp(s,"hide receipt"))){
        CK(x>=0 && y>=0 && x+w<=winW && y+h<=winH);
        if(!strcmp(s,"room controls"))++roomSeen;
        if(!strcmp(s,"hide status"))++hideSeen;
    }
    __real_UiTrack(x,y,w,h,s);
}
void __real_UiReadingAt(RECT,const char*,unsigned,int);
void __wrap_UiReadingAt(RECT r,const char*s,unsigned c,int z){
    if(roomSeen&&s&&*s){
        ++lines;
        CK(r.left>=0&&r.right<=winW&&r.top>=0&&r.bottom<=winH);
        CK(r.bottom-r.top>=UiReadingHeight(s,r.right-r.left,z));
    }
    __real_UiReadingAt(r,s,c,z);
}
static void frame(const char *tag,int gpu){
    char name[120];snprintf(name,sizeof name,"%s-%s-%dx%d-%s.ppm",tag,gpu?"combine":"cpu",winW,winH,g_lang==LANG_ZH?"zh":"en");
    FILE *p=fopen(name,"wb");if(!p)exit(7);
    fprintf(p,"P6\n%d %d\n255\n",renderW,renderH);unsigned char *row=malloc(3*(size_t)renderW);
    if(!row)exit(7);
    for(int y=0;y<renderH;y++){for(int x=0;x<renderW;x++){unsigned c=pixels[y*renderW+x];row[3*x]=c>>16;row[3*x+1]=c>>8;row[3*x+2]=c;}fwrite(row,3,renderW,p);}
    free(row);fclose(p);
}
static int interactHide(void){
    for(int i=0;i<hideSpotCount;i++)if(hideSpots[i].active && !hideSpots[i].broken){
        int approach=0;
        for(int rr=1;rr<=4 && !approach;rr++)for(int k=0;k<24 && !approach;k++){
            float a=k*6.2831853f/24.f,r=rr*.28f,x=hideSpots[i].x-r*cosf(a),y=hideSpots[i].y-r*sinf(a);
            if(Blocked(x,y)||!HasLOS(x,y,hideSpots[i].x,hideSpots[i].y))continue;
            posX=x;posY=y;dirX=cosf(a);dirY=sinf(a);planeX=-dirY*.66f;planeY=dirX*.66f;Update(.02f);
            if(hideSpotNear==i&&hoverKind==0)approach=1;
        }
        if(!approach)continue;
        keys[g_bindings[ACT_INTERACT]]=keyPressed[g_bindings[ACT_INTERACT]]=1;Update(.032f);
        keys[g_bindings[ACT_INTERACT]]=keyPressed[g_bindings[ACT_INTERACT]]=0;Update(.032f);
        if(hiddenIn==i)return 1;
    }return 0;
}
static void floorSetup(int f){
    Env256ResetRun();Config256ResetRun(113,55);g_c256.mapGenVersion=CANITY_MAPGEN_256_DENSE;
    trainingMode=dailyMode=campaignMode=0;protocolRun.story=0;currentState=STATE_PLAYING;
    currentLevel=f;Config256SetSeedOverride(1,6000+(f-1));GenerateLevel();CK(EnvP5Generation());
}
static void captureFloor(int f,int gpu,int active){
    floorSetup(f);CK(hatchCount>0);
    int focused=aim(hatches[0].x,hatches[0].y,4,0);if(!focused){
        posX=hatches[0].x;posY=hatches[0].y;InteractionRefreshTargets();
    }
    CK(RoomThemeGuideVisible());roomTheme.guideExpanded=1;
    char tag[20];snprintf(tag,sizeof tag,"F%d-guide",f);
    for(int l=0;l<2;l++){
        g_lang=l?LANG_ZH:LANG_EN;lines=roomSeen=0;RenderFrame();CK(roomSeen>0);CK(lines>=2);
        if(active)frame(tag,gpu);
    }roomSeen=0;
}
static void worldView(int f,int gpu){
    floorSetup(f);float x=hatches[0].x,y=hatches[0].y;
    /* Identical eye distance/orientation preference F3/F8 for silhouette review.
     * Keep the spectral position physically reachable and in line of sight. */
    int view=0;
    for(int sq=0;sq<16&&!view;sq++){
        float a=(float)(sq*3.14159265/8),d=2.6f,px=x+d*cosf(a),py=y+d*sinf(a);
        if(Blocked(px,py)||!HasLOS(px,py,x,y)||VHDeck((int)x,(int)y)!=VHDeck((int)px,(int)py))continue;
        posX=px;posY=py;dirX=-cosf(a);dirY=-sinf(a);planeX=-dirY*.66f;planeY=dirX*.66f;view=1;
    }CK(view);roomTheme.guideExpanded=0;InteractionRefreshTargets();
    g_lang=LANG_ZH;RenderFrame();frame(f==8?"F8-console":"F3-station",gpu);
}
static void region(int w,int h){
    winW=w;winH=h;resIndex=RES_AUTO;
    for(int i=0;i<RES_COUNT;i++)if(resolutions[i][0]==w&&resolutions[i][1]==h)resIndex=i;
    InitPixels();CK(renderW==winW&&renderH==winH);
}
int main(int argc,char **argv){
    if(argc!=2||!getenv("CANITY_DATA_DIR")||g_hwnd)return 3;
    int gpu=atoi(argv[1]);(void)capture;
    rng_world_seed(31);RunRngSeed(31);winW=1280;winH=720;resIndex=2;renderScaleIndex=0;
    PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();CK(currentState==STATE_PLAYING);
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    for(int i=0;i<80;i++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(8);}
    printf("selected route %d / actual Combine %d\n",gpu,UiFieldCombine());CK(UiFieldCombine()==gpu);
    if(UiFieldCombine()!=gpu)return 9;
    static const int sizes[][2]={{1280,720},{1920,1080},{2560,1440},{2560,1080}};
    for(int r=0;r<4;r++){
        region(sizes[r][0],sizes[r][1]);
        for(int lang=0;lang<2;lang++){
            g_lang=lang?LANG_ZH:LANG_EN;
            currentState=STATE_HUB;hubSelection=0;SkillResetView();RenderFrame();
            for(int id=0;id<SKILL_COUNT;id++)if(SkillIsPlayerFacing(id)){
                RECT q=SkillNodeRect(id);
                CK(q.bottom<=winH && q.top>=0 && q.left>=0 && q.right<=winW && q.bottom>q.top && q.right>q.left);
                int hit=SkillNodeHitTest((q.left+q.right)/2,(q.top+q.bottom)/2);
                if(hit!=id)fprintf(stderr,"id%d hit%d rect %ld,%ld %ld,%ld z%d\\n",id,hit,q.left,q.top,q.right,q.bottom,SkillViewZoom());
                CK(hit==id);
            }frame("star-overview",gpu);
            protocolProfile.briefSeen=1;currentState=STATE_MAIN_MENU;MainMenuRefocus(MENU_MORE);CK(MainMenuResolve()==MENU_NONE);
            RenderFrame();frame("more-endless",gpu);
            if(r==0){
                trainingMode=1;guideMode=tutorialDone=0;currentState=STATE_PLAYING;air.phase=AIR_ENTRY;
                CK(UiTrainingControlsKey(0x73,0));CK(UiTrainingControlsActive());
                RenderFrame();frame("training-desk",gpu);CK(UiTrainingControlsKey(VK_ESCAPE,0));CK(!UiTrainingControlsActive());
                trainingMode=0;air.phase=0;
            }
        }
        for(int f=1;f<=8;f++)captureFloor(f,gpu,r==0||f==5||f==8);
        if(r==0){worldView(3,gpu);worldView(8,gpu);}
        floorSetup(1);int inside=interactHide();CK(inside);
        if(inside)for(int j=0;j<2;j++){g_lang=j?LANG_ZH:LANG_EN;hideSeen=0;RenderFrame();CK(hideSeen);frame("hide",gpu);}
    }
    printf("Actual P5 native framebuffer: %d checks, %d failures\n",checks,fail);ShutdownWorkers();return !!fail;
}
