/* Headless native renderer + production logical input. Use an isolated profile. */
#include "common.h"
#include "game.h"
#include "bench.h"
#include "lang.h"
#include "loop_api.h"
#include "loop_private.h"
#include "protocol.h"
#include "present_api.h"
#include "render.h"
#include "save.h"
#include "shop.h"
#include "skills.h"
#include "state.h"
#include "ui.h"
#include "ui_menu.h"
#include "ui_theme.h"
#include "ui_tree_path.h"
#include "ui_text.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int checks,fail;
#define CK(q) do{++checks;if(!(q)){++fail;fprintf(stderr,"tree:%d: %s\n",__LINE__,#q);}}while(0)
unsigned* __wrap_PlatAcquireTarget(int w,int h){static unsigned fb[2560*1440];return w*h<=2560*1440?fb:NULL;}
void __wrap_PlatShowCursor(int enabled){(void)enabled;}
int __wrap_PlatFocused(void){return 1;}
static char footer[256],endpoint[128];static RECT footerBox,hintBox; static int endX,endY;
void __real_UiFitSettingLine(RECT,const char*,unsigned,int);
void __wrap_UiFitSettingLine(RECT r,const char *s,unsigned col,int align){
    if(!strncmp(s,"TAB",3))hintBox=r;
    if(!strncmp(s,"PATH: ",6)||!strncmp(s,"分支：",strlen("分支："))){
        snprintf(footer,sizeof footer,"%s",s);footerBox=r;
    }
    if(!strcmp(s,SkillArchetypeName(0,g_lang==LANG_ZH)) || !strcmp(s,SkillArchetypeName(1,g_lang==LANG_ZH)) ||
       !strcmp(s,SkillArchetypeName(2,g_lang==LANG_ZH)) || !strcmp(s,SkillArchetypeName(-1,g_lang==LANG_ZH)) ||
       !strcmp(s,ProtocolRoleName(protocolRun.role))) {
        snprintf(endpoint,sizeof endpoint,"%s",s);endX=r.left;endY=r.top;
    }
    __real_UiFitSettingLine(r,s,col,align);
}
static int sp(int i){return SkillIsPlayerFacing(i) && i!=SK_ORIGIN?SkillEdgeNeighbor(i,0):-1;}
/* P6 footer uses semantic text. Observe its actual draw call as well
   as the legacy terminal/tag rectangles; keep every hit and branch check. */
void __real_UiRoleText(int,int,const char*,unsigned,UiFontRole);
void __wrap_UiRoleText(int x,int y,const char *s,unsigned col,UiFontRole role){
    if(!strncmp(s,"PATH: ",6)||!strncmp(s,"分支：",strlen("分支："))){
        snprintf(footer,sizeof footer,"%s",s);
        footerBox=(RECT){x,y,x+UiRoleWidth(s,role),y+UiRoleHeight(role)};
    }
    __real_UiRoleText(x,y,s,col,role);
}
static int cx(RECT r){return (r.left+r.right)/2;}
static int cy(RECT r){return (r.top+r.bottom)/2;}
static void clear(void){
    memset(pixels,0,(size_t)renderW*renderH*sizeof(*pixels));footer[0]=endpoint[0]=0;
}
static void img(const char *key,int lang,int z,int rank) {
    if(!getenv("CANITY_TREE_FRAMES") && !(getenv("CANITY_INSPECTOR_FRAMES") && !strcmp(key,"inspector")))return;
    char name[120];snprintf(name,sizeof name,"%s-%d-z%d-r%d.ppm",key,lang,z,rank);
    FILE *f=fopen(name,"wb");if(!f)return;
    fprintf(f,"P6\n%d %d\n255\n",renderW,renderH);
    for(int i=0;i<renderW*renderH;++i){unsigned c=pixels[i];fputc(c>>16,f);fputc(c>>8,f);fputc(c,f);}fclose(f);
}
static int sampleColor(RECT r,unsigned color){
    int n=0;for(int y=r.top;y<r.bottom;++y)for(int x=r.left;x<r.right;++x)
        if((pixels[y*renderW+x]&0xffffffu)==color)++n;
    return n;
}
static void drawMeta(void){clear();DrawSkillTree();}
static void drawBench(void){clear();UiDrawMenuPages();}
static void key(int k){CanityKeyDown(k,0);CanityKeyUp(k);}
static void click(int x,int y){CanityMouseClick(x,y);CanityMouseRelease();}
static void zoomMeta(float z,int id){
    SkillZoomAt(.001f,0,0);SkillZoomAt(z/(SkillViewZoom()*.01f),0,0);SkillCenterOn(id);
}
static void testMeta(int language){
    g_lang=language;currentState=STATE_HUB;hubSelection=0;DrawSkillTree();
    int oldW=0,oldH=0;const float zooms[]={.18f,1.f,2.6f};
    for(int z=0;z<3;++z){
        zoomMeta(zooms[z],0);
        RECT r=SkillNodeRect(0);
        CK(r.right-r.left>oldW && r.bottom-r.top>oldH);oldW=r.right-r.left;oldH=r.bottom-r.top;
        CK(SkillNodeHitTest(cx(r),cy(r))==0);
        for(int rank=0;rank<=3;++rank){
            skillRank[0]=rank;drawMeta();
            CK(strstr(footer,SkillArchetypeName(0,language==LANG_ZH))!=NULL);
            char v[16];snprintf(v,sizeof v,"%d/3",rank);CK(strstr(footer,v)!=NULL);
            /* Confirm the whole frame used each correct ink, inside the card,
             * and the noncolor engraving apart from the metallic top edge. */
            RECT core={r.left+1,r.top+(r.bottom-r.top)/5,r.right-1,r.bottom-2};
            const unsigned ink[]={0,0xF2C36B,0x76CAF0,0xE1D4FB};
            if(rank){CK(sampleColor(core,ink[rank])>=rank*3);}
            if(rank==3){CK(sampleColor(r,0xF2C36B)>0 && sampleColor(r,0x90D8C9)>0 &&
                            sampleColor(r,0x76CAF0)>0 && sampleColor(r,0xCCA8E5)>0);}
            CK(SkillNodeHitTest(cx(r),footerBox.top+2)==-1);
            img("meta",language,z,rank);
        }
    }
    /* Two branches with multiple tails, plus the separate shared utility path. */
    int starts[]={31,35,43,45};int expected[]={16,17,44,49};
    for(int a=0;a<4;++a){
        int id=starts[a],tip=TreeRouteTip(id,SKILL_COUNT,sp,SkillArchetype);
        CK(tip==expected[a]);
        hubSelection=id;zoomMeta(1.f,tip);drawMeta();
        const char *b=SkillArchetypeName(SkillArchetype(id),language==LANG_ZH);
        CK(strstr(footer,b)!=NULL && !strcmp(endpoint,b));
        RECT r=SkillNodeRect(tip);CK(abs(endX-cx(r))<r.right-r.left+64 && abs(endY-cy(r))<r.bottom-r.top+40);
        img("terminal",language,a,0);
        SkillDragStart(20,20);SkillDragMove(2020,20);SkillDragEnd();drawMeta();
        CK(!endpoint[0] && strstr(footer,b)!=NULL);
    }
    /* An unclipped card near the last graph row can be clicked; once panned
     * half behind the footer neither it nor its hidden half can be selected. */
    hubSelection=0;zoomMeta(1.f,0);drawMeta();RECT r=SkillNodeRect(0);
    SkillDragStart(0,0);SkillDragMove(0,footerBox.top-cy(r));SkillDragEnd();drawMeta();r=SkillNodeRect(0);
    CK(SkillNodeHitTest(cx(r),r.top+1)!=0);
}
static void purchase(void){
    g_lang=LANG_EN;currentState=STATE_HUB;hubSelection=1;skillRank[SK_ORIGIN]=1;
    skillRank[0]=0;bankGold=20000;zoomMeta(1.f,0);drawMeta();RECT r=SkillNodeRect(0);
    click(cx(r),cy(r));CK(hubSelection==0 && skillRank[0]==1 && bankGold==19750);
    RECT buy;HubPurchaseRect(&buy);click(cx(buy),cy(buy));CK(skillRank[0]==2 && bankGold==17800);
    key(VK_RETURN);CK(skillRank[0]==3 && bankGold==14300);
    click(cx(buy),cy(buy));CK(skillRank[0]==3 && bankGold==14300);
    skillRank[0]=0;bankGold=0;LoadSettings();CK(skillRank[0]==3 && bankGold==14300);
}
static void testBench(int language){
    g_lang=language;currentState=STATE_SAFEHOUSE;shopPage=SHP_TREE;dailyMode=0;
    const int ids[]={BENCH_EVERLIGHT,BENCH_DEEP_DIVIDEND,BENCH_OPENING_BONUS,BENCH_COUNT+9};
    drawBench();
    for(int t=0;t<4;++t)for(int z=0;z<3;++z){
        const float zooms[]={.18f,1.f,2.6f};
        int id=ids[t];if(id>=BenchGraphCount())continue;
        shopNodeSel=id;treeVK=zooms[z];treeVX=winW*.65f-BenchNodeWorldX(id)*treeVK;treeVY=winH*.4f-BenchNodeWorldY(id)*treeVK;
        drawBench();
        const char* b=id>=BENCH_COUNT?ProtocolRoleName(protocolRun.role):SkillArchetypeName(BenchArchetype(id),language==LANG_ZH);
        CK(strstr(footer,b)!=NULL);CK(BenchNodeAt((int)(winW*.65f),(int)(winH*.4f))==id);
        if(z!=0)CK(!strcmp(endpoint,b));
        img("bench",language,z,t);
        BenchPanBy(5000,0);drawBench();CK(strstr(footer,b)!=NULL && !endpoint[0]);
    }
}
static void buyBench(void){
    ResetRunModeFlags();LoopQueueStart(START_NORMAL,0);StartGame();
    currentState=STATE_SAFEHOUSE;hiddenIn=0;shopPage=SHP_TREE;shopNodeSel=4;drawBench();
    int id=BENCH_ENDURANCE,cost=BenchNodeCost(id);
    benchOwned=0;carryGold=2000;treeVK=1;treeVX=winW*.65f-BenchNodeWorldX(id);treeVY=winH*.4f-BenchNodeWorldY(id);
    drawBench();
    click((int)(winW*.65f),(int)(winH*.4f));CK(shopNodeSel==id && !BenchHas(id));
    int x0,y0,x1,y1;BenchBuyButtonRect(&x0,&y0,&x1,&y1);click((x0+x1)/2,(y0+y1)/2);
    CK(BenchHas(id) && carryGold==2000-cost && g_saveState==1);
    click((x0+x1)/2,(y0+y1)/2);CK(carryGold==2000-cost);
    benchOwned=0;carryGold=0;LoadSettings();ContinueRun();
    CK(BenchHas(id) && carryGold==2000-cost && skillRank[0]==3);
}
static void checkHint(void){
    const int size[][2]={{800,600},{1280,720},{2560,1440}};
    for(int n=0;n<3;++n)for(int lang=0;lang<2;++lang){
        g_lang=lang;
        winW=size[n][0];winH=size[n][1];for(int i=0;i<RES_COUNT;++i)if(resolutions[i][0]==winW && resolutions[i][1]==winH)resIndex=i;
        InitPixels();currentState=STATE_HUB;drawMeta();
        RECT buy;HubPurchaseRect(&buy);SkillTreeLayout l;SkillTreeCompute(&l);
        printf("hint %dx%d buy=%ld area=%ld..%ld bottom=%ld ink=%d\n",winW,winH,buy.bottom,hintBox.top,hintBox.bottom,l.panel.bottom,sampleColor(hintBox,UI_INK_DIM));CK(hintBox.top>=buy.bottom+1 && hintBox.bottom<l.panel.bottom && hintBox.bottom-hintBox.top>=FONT_H);
        /* Use explicit text-color pixel coverage, not just a declared rectangle. */
        CK(sampleColor(hintBox,UI_INK_DIM)>0);
        img("footer",lang,n,0);
    }
}
#ifdef CANITY258_UI_READING
typedef struct {RECT box;char text[256];} PaintedWord;
static PaintedWord inspectorInk[48];static int words,reading;
void __real_UiTrack(int,int,int,int,const char*);
void __wrap_UiTrack(int x,int y,int w,int h,const char *t){
    if(reading && t && x>=winW*.30f && y>BenchGraphBottom() && words<48){
        inspectorInk[words].box=(RECT){x,y,x+w,y+h};
        snprintf(inspectorInk[words++].text,256,"%s",t);
    }
    __real_UiTrack(x,y,w,h,t);
}
static void compact(char *dst,const char *src){
    while(*src){if(*src!=' ' && *src!='\n')*dst++=*src;++src;}*dst=0;
}
static void inspectRows(void){
    char actual[4096],expected[256];size_t used=0;
    words=0;reading=1;drawBench();reading=0;actual[0]=0;
    int x0,y0,x1,y1;BenchBuyButtonRect(&x0,&y0,&x1,&y1);
    for(int i=0;i<words;i++){
        PaintedWord *p=inspectorInk+i;
        CK(p->box.left>=0 && p->box.right<=winW && p->box.bottom<=winH);
        for(int j=0;j<i;j++){
            RECT q=inspectorInk[j].box,r=p->box;
            CK(q.right<=r.left || r.right<=q.left || q.bottom<=r.top || r.bottom<=q.top);
        }
        compact(actual+used,p->text);used=strlen(actual);
    }
    compact(expected,BenchNodeDescription(shopNodeSel));
    if(!strstr(actual,expected))fprintf(stderr,"missing inspector effect: node %d %dx%d <%s> <%s>\n",shopNodeSel,winW,winH,expected,actual);
    CK(strstr(actual,expected)!=NULL);
    compact(expected,BenchNodeName(shopNodeSel));CK(strstr(actual,expected)!=NULL);
    CK(strstr(actual,Tr("COST","价格")) && strstr(actual,Tr("THREAT","威胁")));
    CK(strstr(actual,Tr("FIRST:","前置：")) && strstr(actual,Tr("BUY","购买")));
}
#endif
/* The in-run inspector and the permanent tree are independent screens.
 * Exercise direct purchase (with no previous node click) at the enlarged
 * target edges and ensure the adjacent non-button rectangle is inert. */
static void checkRunInspector(void){
    const int sz[][2]={{800,600},{1280,720},{1920,1080}};
    for(int k=0;k<3;k++)for(int lang=0;lang<2;lang++){
        winW=sz[k][0];winH=sz[k][1];resIndex=RES_AUTO;
        for(int j=0;j<RES_COUNT;j++)if(resolutions[j][0]==winW && resolutions[j][1]==winH)resIndex=j;
        InitPixels();g_lang=lang;trainingMode=guideMode=0;
        currentState=STATE_SAFEHOUSE;shopPage=SHP_TREE;shopNodeSel=BENCH_ENDURANCE;
        benchOwned=0;carryGold=2000;drawBench();
        int x0,y0,x1,y1;BenchBuyButtonRect(&x0,&y0,&x1,&y1);
        CK(x1-x0>=142 && y1-y0>=48 && y0>BenchGraphBottom());
        CK(x0>=0 && x1<winW && y1<winH && y0>footerBox.bottom);
        CK(footerBox.bottom>footerBox.top && footerBox.top>BenchGraphBottom());
        CK(!BenchBuyButtonAt(x1,y0+1) && !BenchBuyButtonAt(x0,y1));
        click(x0-2,y0+1);CK(!BenchHas(BENCH_ENDURANCE) && carryGold==2000);
        click(x1-2,y0+1);
        CK(BenchHas(BENCH_ENDURANCE) && carryGold==2000-BenchNodeCost(BENCH_ENDURANCE));
        click(x0+1,y1-1);CK(carryGold==2000-BenchNodeCost(BENCH_ENDURANCE));
        drawBench();img("inspector",lang,k,0);
#ifdef CANITY258_UI_READING
        /* Include every ordinary node and all roles, not just a short label. */
        for(int role=0;role<4;role++){protocolRun.role=role;for(int id=role?BENCH_COUNT:0;id<BenchGraphCount();id++){
            shopNodeSel=id;inspectRows();
        }}
#endif
    }
}
int main(void){
    if(!getenv("CANITY_DATA_DIR") || !getenv("CANITY_PLAN20_PROFILE"))return 2;
    resIndex=RES_AUTO;winW=1280;winH=720;renderScaleIndex=0;for(int i=0;i<RES_COUNT;++i)if(resolutions[i][0]==winW && resolutions[i][1]==winH)resIndex=i;InitPixels();
    CK(renderW==winW && renderH==winH);if(fail)return 1;
    ResetRunModeFlags();protocolRun.role=0;LoadSettings();
    testMeta(LANG_EN);testMeta(LANG_ZH);purchase();testBench(LANG_EN);testBench(LANG_ZH);buyBench();checkHint();checkRunInspector();
    printf("Native skill paths/rank ink: %d/%d pass\n",checks-fail,checks);return fail?1:0;
}
