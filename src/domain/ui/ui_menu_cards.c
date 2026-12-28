/* Read-only main menu artwork and mode briefings. The menu owns focus,
 * navigation, and the ambient event clock; this component owns card pixels
 * and briefing text only. All render routes use the same visual rules. */
#include "common.h"
#include "ui_menu_cards.h"
#include "ui_field_style.h"
#include "ui_archive.h"
#include "ui_text.h"
#include "lang.h"

unsigned UiMenuTone(unsigned a,unsigned b,int strength) {
    unsigned result=0;
    for (int i=0;i<3;i++) {
        unsigned v=(((a>>(i*8))&255)*(100-strength)+((b>>(i*8))&255)*strength)/100;
        result|=v<<(i*8);
    }
    return result;
}
/* Preserve the old corridor on both routes. Only its light falloff changes. */
static void DrawFacilityArt(RECT art) {
    const int combined=UiFieldCombine();
    const unsigned accent=UiMenuTone(UiFieldDim(),UiFieldAccent(),combined?75:65);
    int w=art.right-art.left,h=art.bottom-art.top;
    if (w<20 || h<20) return;
    const unsigned backdrop=UiFieldBg(),rowFill=UI_BG_ROW;
    int cx=art.left+w*47/100,cy=art.top+h*49/100;
    int dw=w/10,dh=h/3;
    for (int y=art.top;y<art.bottom;y++) {
        float d=(float)abs(y-cy)/fmaxf(1,h/2);
        int left=cx-dw-(int)(d*w*.28f);
        int right=cx+dw+(int)(d*w*.28f);
        unsigned wall=UiMenuTone(backdrop,accent,(combined?13:9)+(int)(d*12));
        unsigned middle=y<cy?UiMenuTone(rowFill,accent,14):UiMenuTone(backdrop,accent,8);
        BlendRectWin(art.left,y,left,y+1,wall,1);
        BlendRectWin(left,y,right,y+1,middle,1);
        BlendRectWin(right,y,art.right,y+1,wall,1);
    }
    int edge=UIS(2);
    for (int n=1;n<=5;n++) {
        int offset=n*n*w/106;
        int y=n*n*h/108;
        int x0=cx-dw-offset,x1=cx+dw+offset;
        BlendRectWin(x0,cy-dh/2-y,x1,cy-dh/2-y+edge,accent,.35f);
        BlendRectWin(x0,cy+dh/2+y,x1,cy+dh/2+y+edge,accent,.24f);
        BlendRectWin(x0,cy-dh/2-y,x0+edge,cy+dh/2+y,accent,.24f);
        BlendRectWin(x1-edge,cy-dh/2-y,x1,cy+dh/2+y,accent,.24f);
    }
    BlendRectWin(cx-dw,cy-dh/2,cx+dw,cy+dh/2,UiMenuTone(0x080a0c,accent,4),1);
    FrameRectWin(cx-dw,cy-dh/2,cx+dw,cy+dh/2,accent,.9f,2);
    BlendRectWin(cx-1,cy-dh/2,cx+1,cy+dh/2,accent,.28f);
    for (int i=0;i<4;i++) {
        int y=cy+dh/2+h/20+i*h/21;
        int half=dw/6+i*w/45;
        BlendRectWin(cx-half,y,cx+half,y+edge,accent,.95f);
    }
    FrameRectWin(art.left,art.top,art.right,art.bottom,accent,.55f,1);
}
/* Render the events inside the old artwork card; no overlay on buttons,
 * no camera jolt or full-screen flashing. Geometry remains stable when disabled.
 * Existing palette + low-contrast glass/reflections give CPU and Web parity. */
static void DrawFacilityAtmosphere(RECT art,unsigned accent,SysMenuAmbientBeat beat,float a){
    int w=art.right-art.left,h=art.bottom-art.top;
    if(w<80 || h<80)return;
    int x=art.left,y=art.top;
    unsigned wall=UiMenuTone(UiFieldBg(),accent,18), metal=UiMenuTone(UiFieldDim(),accent,42);
    int lx=x+w*46/100,ly=y+h*15/100,lw=w/15;
    BlendRectWin(lx-1,y+h/40,lx+1,ly,metal,.8f);
    FrameRectWin(lx-lw,ly,lx+lw,ly+h/20,metal,.8f,1);
    float lamp=beat==MENU_BEAT_FLICKER_LAMP?(.24f-.17f*a):.24f;
    BlendRectWin(lx-lw+1,ly+1,lx+lw-1,ly+h/20-1,0x837548,lamp);
    /* The right wall window is stable, with one faint external silhouette. */
    int wx=x+w*72/100,wy=y+h*22/100,ww=w*19/100,wh=h*31/100;
    BlendRectWin(wx,wy,wx+ww,wy+wh,0x080e12,.85f);
    FrameRectWin(wx,wy,wx+ww,wy+wh,metal,.8f,2);
    BlendRectWin(wx+ww/2,wy,wx+ww/2+2,wy+wh,metal,.48f);
    for(int k=0;k<3;k++){
        int sx=wx+ww*(2+k*2)/10;BlendRectWin(sx,wy+3,sx+1,wy+wh-3,0x596870,.21f);
    }
    if(beat==MENU_BEAT_WINDOW_SHADOW){
        int sx=wx+ww/2+(int)(a*ww/8),sy=wy+wh/5;
        BlendRectWin(sx-ww/12,sy,sx+ww/12,sy+wh/5,0x020305,.65f*a);
        BlendRectWin(sx-ww/7,sy+wh/5,sx+ww/7,wy+wh-2,0x020305,.55f*a);
    }
    /* A thin portrait and glass scratches, with a single shadow behind its frame. */
    int fx=x+w/9,fy=y+h/4,fw=w/9,fh=h/4;
    FrameRectWin(fx,fy,fx+fw,fy+fh,metal,.74f,2);
    BlendRectWin(fx+3,fy+3,fx+fw-3,fy+fh-3,wall,.82f);
    int eye=fx+fw/2+(beat==MENU_BEAT_PORTRAIT_SHIFT?(int)(a*fw/5):0);
    BlendRectWin(eye-fw/9,fy+fh/6,eye+fw/9,fy+fh/2,0x111419,.76f);
    BlendRectWin(eye-fw/5,fy+fh/2,eye+fw/5,fy+fh*4/5,0x16191c,.75f);
    if(beat==MENU_BEAT_HALL_HUNTER){
        int bx=x+w*47/100,by=y+h*43/100,bw=w/48,bh=h/17;
        BlendRectWin(bx-bw,by,bx+bw,by+bh,0x050607,.83f*a);
        BlendRectWin(bx-bw*2,by+bh,bx+bw*2,by+bh*3,0x030406,.79f*a);
        BlendRectWin(bx-bw*3,by+bh,bx-bw*2,by+bh*3,0x050607,.72f*a);
        BlendRectWin(bx+bw*2,by+bh,bx+bw*3,by+bh*3,0x050607,.72f*a);
        BlendRectWin(bx-bw*2,by+bh*3,bx-bw/2,by+bh*4,0x030406,.75f*a);
        BlendRectWin(bx+bw/2,by+bh*3,bx+bw*2,by+bh*4,0x030406,.75f*a);
    }
    if(beat==MENU_BEAT_METAL_CLANG){
        int sx=x+w*28/100,sy=y+h*76/100;
        for(int i=0;i<5;i++){
            int ex=sx+(i-2)*w/45,ey=sy+i*h/80;
            BlendRectWin(ex,ey,ex+2,ey+2,0xa98b57,.38f*a);
        }
    }
}

void UiDrawFacilityCard(RECT card,SysMenuAmbientBeat beat,float strength){
    DrawFacilityArt(card);
    DrawFacilityAtmosphere(card,UiFieldAccent(),beat,strength);
}

void UiDrawCampaignCard(RECT card){
    int w=card.right-card.left-UIS(18),top=card.top+UIS(10),bottom=card.bottom-UIS(6);
    const char *brief[5]={
        Tr("BLACKBOX: divided power / redirect light / backup line","黑匣：分区供电 / 诱光 / 备用线路"),
        Tr("ARCHIVE: three reels / isolate PA / side alcove","档案：三盘磁带 / 隔离广播 / 隐藏侧室"),
        Tr("CONDENSER: close valves / steam cover / bypass","冷凝：关闭阀门 / 蒸汽断视 / 检修旁路"),
        Tr("VAULT: sealed task assets / false gold / stash","金库：封存任务资产 / 识破假金 / 藏财点"),
        Tr("TRAIN: six doors / emergency lane / recorder","列车：六节机关 / 应急侧门 / 列车记录")};
    for(int i=0;i<5 && top<bottom;i++){
        UiDossierText(brief[i],card.left+UIS(9),top,w,bottom,UI_INK);
        top+=UiDossierMeasure(brief[i],w)+UIS(8);
    }
}

void UiDrawStoryCard(RECT card,MainMenuAction a){
    int w=card.right-card.left-UIS(20),top=card.top+UIS(14);
    const int survival=a==MENU_STORY_SURVIVAL || (a>=MENU_STORY_HARD_REPLAY_1 && a<=MENU_STORY_HARD_REPLAY_3);
    if(a>=MENU_STORY_REPLAY_1 && a<=MENU_STORY_HARD_REPLAY_3){
        char replay[120];snprintf(replay,sizeof replay,Tr("CHAPTER %d / %s / NO REPEAT REWARD","章节%d / %s / 不重复结算"),
            1+(a-MENU_STORY_REPLAY_1)%3,survival?Tr("Survival","生存"):Tr("Narrative","叙事"));
        UiDossierText(replay,card.left+UIS(10),top,w,card.bottom,UI_ACCENT);
        return;
    }
    UiDossierText(survival?Tr("B-17 / SURVIVAL","B-17 / 生存体验"):Tr("B-17 / NARRATIVE","B-17 / 叙事体验"),
        card.left+UIS(10),top,w,card.bottom,UI_ACCENT);
    top+=UiDossierMeasure("B-17 / SURVIVAL",w)+UIS(12);
    UiDossierText(survival?Tr("Live hunters, limited resources and chapter retries. The same story, checkpoints and ending.",
                             "真实敌人、有限资源与章节重试。保留原剧情、检查点和结尾。"):
                           Tr("No live hunters or resource drain. Solve the original story devices at your own pace.",
                              "无真实追击或资源消耗，自由体验原剧情机关。"),
         card.left+UIS(10),top,w,card.bottom-UIS(10),UI_INK);
}
