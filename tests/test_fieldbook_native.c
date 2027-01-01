/* Render and navigate the production Survival Guide into memory. No HWND,
 * profile load/save, input synthesis, overlay or actual games are involved. */
#include "common.h"
#include "help_book.h"
#include "lang.h"
#include "loop_api.h"
#include "present_api.h"
#include "render.h"
#include "sprites.h"
#include "state.h"
#include "world_api.h"
#include "ui.h"
#include "bestiary.h"
#include "skills.h"
#include "bench.h"
#include "tactical_tools.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks,failures;
#define CHECK(expr) do{checks++;if(!(expr)){failures++;fprintf(stderr,"line %d: %s\n",__LINE__,#expr);}}while(0)
static void draw(void){UiLayoutBegin();HelpBookDraw();}
#ifndef GUIDE_BASELINE
static int outside,plates,stepScale,seenKey,sawTip,downX,downY,upX,upY,backX,backY,foundIndex;
static char transcript[32768];static int txLen;
void __real_UiDrawLiteralAtScale(int,int,const char*,unsigned,int);
void __wrap_UiDrawLiteralAtScale(int x,int y,const char *t,unsigned color,int scale){
    int w=((TextSmallLiteralWidth(t)-2)*scale*winW+renderW-1)/renderW,h=(FONT_H*scale*winH+renderH-1)/renderH;
    if(x<0 || y<0 || x+w>winW+1 || y+h>winH+1)outside++;
    if(strstr(t,"1. "))stepScale=scale;
    if(strstr(t,"F8"))seenKey=1;
    if(strstr(t,"arena.") || (g_lang==LANG_ZH && strstr(t,"场。")))sawTip=1;
    if(strstr(t,"PgDn") || strstr(t,"下翻")){downX=x+w/2;downY=y+h/2;}
    if(strstr(t,"PgUp") || strstr(t,"上翻")){upX=x+w/2;upY=y+h/2;}
    if(strstr(t,"ESC BACK") || strstr(t,"ESC 返回")){backX=x+w/2;backY=y+h/2;}
    if(strstr(t,"INDEX") || strstr(t,"目录")){const char *slash=strchr(t,'/');if(slash && slash-t>=2)foundIndex=atoi(slash-2);}
    if(txLen+(int)strlen(t)+2<(int)sizeof transcript){txLen+=snprintf(transcript+txLen,sizeof transcript-(size_t)txLen,"%s\n",t);}
    __real_UiDrawLiteralAtScale(x,y,t,color,scale);
}
void __real_UiDossierPortrait(int,RECT,int);
void __wrap_UiDossierPortrait(int id,RECT r,int ident){
    Sprite *spr=SpriteGet(id);
    CHECK(spr && spr->px && spr->bx1>spr->bx0 && spr->by1>spr->by0 && r.right>r.left && r.bottom>r.top);
    if(r.left<0 || r.top<0 || r.right>winW || r.bottom>winH)outside++;
    plates++;__real_UiDossierPortrait(id,r,ident);
}
static void oneframe(void){plates=seenKey=sawTip=stepScale=txLen=0;foundIndex=0;transcript[0]=0;draw();}
#endif

static int save_bmp(const char *prefix,int lang){
    char path[MAX_PATH];
    if(snprintf(path,sizeof path,"%s-%d-%s.bmp",prefix,winW,lang==LANG_EN?"en":"zh")>=(int)sizeof path)return 0;
    FILE *fp=fopen(path,"wb");if(!fp)return 0;
    BITMAPFILEHEADER fh={0};BITMAPINFOHEADER bi={0};
    bi.biSize=sizeof bi;bi.biWidth=renderW;bi.biHeight=-renderH;bi.biPlanes=1;bi.biBitCount=32;
    fh.bfType=0x4d42;fh.bfOffBits=sizeof fh+sizeof bi;fh.bfSize=fh.bfOffBits+renderW*renderH*4;
    int ok=fwrite(&fh,sizeof fh,1,fp)==1 && fwrite(&bi,sizeof bi,1,fp)==1 &&
           fwrite(pixels,sizeof(*pixels),(size_t)renderW*renderH,fp)==(size_t)renderW*renderH;
    return fclose(fp)==0 && ok;
}
int main(int argc,char **argv){
    static const int sizes[][2]={{640,360},{1920,1080},{2560,1440}};
    currentState=STATE_HELP;prevState=STATE_PAUSED;
    SpritesInit();CHECK(SpritesReady());
    for(int s=0;s<3;s++){
        winW=renderW=sizes[s][0];winH=renderH=sizes[s][1];
        pixels=calloc((size_t)renderW*renderH,sizeof *pixels);if(!pixels)return 2;
        for(int lang=0;lang<2;lang++){
            g_lang=lang;g_bindings[ACT_INTERACT]='E';HelpBookKey('2');draw();
            if(argc==2)CHECK(save_bmp(argv[1],lang));
#ifndef GUIDE_BASELINE
            g_bindings[ACT_INTERACT]=VK_F8;
            oneframe();CHECK(plates==3 && foundIndex==1);
            CHECK(stepScale==(s==0?2:s==1?3:4));
            int observedKey=seenKey,guard=0;
            /* Reach the final tip through the same scroll controls provided to players. */
            while(!sawTip && guard++<80){
                if(guard%3==0)HelpBookClick(downX,downY);
                else if(guard%3==1)HelpBookKey(VK_NEXT);
                else HelpBookWheel(1,winW-20,winH/2);
                oneframe();observedKey|=seenKey;
            }
            CHECK(sawTip && observedKey && guard<80);
            for(int i=0;i<guard;i++){
                if(i%3==0)HelpBookClick(upX,upY);
                else if(i%3==1)HelpBookWheel(-1,winW-20,winH/2);
                else HelpBookKey(VK_PRIOR);
            }
            oneframe();CHECK(stepScale>0);
            if(s==0){
                const int count[5]={5,10,SKILL_PLAYER_COUNT-1,3,TOOL_COUNT+BENCH_COUNT+INRUN_COUNT};
                for(int t=0;t<5;t++){
                    HelpBookKey('1'+t);
                    for(int i=0;i<count[t];i++){
                        oneframe();CHECK(foundIndex==i+1 && txLen>0);HelpBookKey(VK_DOWN);
                    }
                    oneframe();CHECK(foundIndex==1);
                }
                HelpBookKey('3');HelpBookText('z');HelpBookText('z');HelpBookText('z');oneframe();
                CHECK(strstr(transcript,lang==LANG_EN?"NO MATCHING SKILL":"未找到匹配技能"));
                HelpBookKey(VK_BACK);HelpBookClearSearch();oneframe();CHECK(!strstr(transcript,"ZZZ"));
                HelpBookKey('2');HelpBookWheel(1,winW/10,winH/2);oneframe();CHECK(foundIndex==2 && plates==0);
                HelpBookClick(winW/2,winH*70/720+3);oneframe();CHECK(HelpBookSearching());
            }
            HelpBookClick(backX,backY);CHECK(currentState==STATE_PAUSED);currentState=STATE_HELP;
            CHECK(!outside);
#endif
        }
        free(pixels);pixels=NULL;
    }
    printf("Survival fieldbook: %d/%d passed (%s)\n",checks-failures,checks,failures?"FAIL":"PASS");
    return failures!=0;
}
