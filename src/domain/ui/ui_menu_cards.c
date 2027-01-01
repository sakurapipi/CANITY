#include "loop_api.h"
/* Read-only main menu artwork and mode briefings. The menu owns focus,
 * navigation, and the ambient event clock; this component owns card pixels
 * and briefing text only. All render routes use the same visual rules. */
#include "common.h"
#include "ui_menu_cards.h"
#include "ui_field_style.h"
#include "ui_archive.h"
#include "ui_text.h"
#include "lang.h"
#include "loop_private.h"
#include "ui_menu.h"
#include "ui_theme.h"
#include "ui_pages.h"
#include "shop.h"
#include "station7.h"
#include "world_api.h"
#include "protocol.h"
#include "upgrade_run.h"
#include "economy.h"
#include "run_economy.h"
#include "bench.h"
#include "skills.h"
#include "wallet.h"
#include "state.h"
#include "sprites.h"
#include "config_256.h"
#include "present_api.h"
#include "player_api.h"
#include "tactical_256.h"
#include "calibration.h"
#include "airlock.h"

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

/* One counter, in physical left-to-right tray order. These window-space
   rectangles are also used by the touch and mouse hit tests. */
static RECT trayRect7(int i){
    int margin=winW/16,top=winH*15/100,base=winH*74/100,gap=winH/100;
    int step=(base-top)/SHOP_OFFERS;
    return (RECT){margin,top+i*step,winW-margin,top+(i+1)*step-gap};
}
/* Safehouse cards share their geometry with pointer navigation. */
void SafehouseCardRect(int row,RECT* rect) {
    *rect=(RECT){0,0,0,0};if(row<0 || shopPage==SHP_TREE || row>=ShopRowCount())return;
    if(ShopStationDetail()){*rect=trayRect7(row);return;}
    if(StationWorkshop7()){
        int g7=StationGroup7();
        if(g7>=0){
            int badge=g7==P7_BADGE,base=!badge && row<3;
            int slot=row-(!badge&&!base?3:0),cols=base?3:2;
            int rows=base?1:(StationRows7()-(badge?0:3)+1)/2;
            int top=winH*(base||badge?21:44)/100;
            int height=winH*(base?14:badge?64:41)/100;
            int x=winW*6/100,span=winW*45/100;
            int a=x+span*(slot%cols)/cols,b=x+span*(slot%cols+1)/cols;
            int y=top+(slot/cols)*height/rows;
            *rect=(RECT){a+winW/180,y,b-winW/180,y+height/rows-winH/70};
            return;
        }
        int step=winH*72/100/StationRows7(),y=winH*15/100+step*row;
        *rect=(RECT){winW/16,y,winW*51/100,y+step-winH/180};return;
    }
    MenuGeo g=GetMenuGeo();int tx0,ty0,tx1,ty1;PageTabRect(0,&tx0,&ty0,&tx1,&ty1);
    int left=tx1+UIS(20),right=g.panel.right-UIS(18),gap=UIS(10);
    int top=g.panel.top+TextHeightWin()*2+UIS(22),bottom=g.panel.bottom-UIS(64);
    if(ShopStationActive())left=g.panel.left+UIS(18);
    int count=shopPage==SHP_UPGRADE?RUN_UPG_COUNT:shopPage==SHP_REST?5:SHOP_OFFERS;
    if(row==count){
        if(shopPage==SHP_SHOP)right-=UIS(240);
        *rect=(RECT){left,g.panel.bottom-UIS(43),right,g.panel.bottom-UIS(7)};return;
    }
    if(shopPage==SHP_REST){
        int width=(right-left)*52/100,height=(bottom-top-gap*4)/5;
        *rect=(RECT){left,top+row*(height+gap),left+width,top+row*(height+gap)+height};return;
    }
    if (shopPage==SHP_UPGRADE) {
        int columns=(right-left)>=UIS(410)?3:2;
        int rows=1+(RUN_UPG_ROLE+columns-1)/columns;
        int height=(bottom-top-gap*(rows-1))/rows;
        if (row==RUN_UPG_ROLE) {
            *rect=(RECT){left,top,right,top+height};
            return;
        }
        int width=(right-left-gap*(columns-1))/columns;
        int x=left+(row%columns)*(width+gap),y=top+(row/columns+1)*(height+gap);
        *rect=(RECT){x,y,x+width,y+height};
        return;
    }
    int columns=winW>=1000?4:2;
    int rows=(count+columns-1)/columns,width=(right-left-gap*(columns-1))/columns,height=(bottom-top-gap*(rows-1))/rows;
    int col=row%columns,line=row/columns;
    *rect=(RECT){left+col*(width+gap),top+line*(height+gap),left+col*(width+gap)+width,top+line*(height+gap)+height};
}
int SafehouseCardAt(int x,int y) {
    for(int row=0;row<ShopRowCount();row++) {
        RECT r;
        SafehouseCardRect(row,&r);
        if(x>=r.left && x<r.right && y>=r.top && y<r.bottom)return row;
    }
    return -1;
}
static void DrawSupplyIcon(int row,RECT rect) {
    int sprite=ShopProductSprite(row);
    if(sprite>=0) { UiDossierPortrait(sprite,rect,1);
         return;
         }
    int x=(rect.left+rect.right)/2,y=(rect.top+rect.bottom)/2;
    int size=(rect.bottom-rect.top)/3;
    if(size<4)return;
    if(shopOffer[row]==6) {
        FrameRectWin(x-size,y-size/2,x+size,y+size/2,UI_ACCENT,1.0f,UIS(2));
        BlendRectWin(x+size,y-size/5,x+size+UIS(3),y+size/5,UI_ACCENT,1.0f);
        BlendRectWin(x-size+UIS(3),y-size/2+UIS(3),x+size/2,y+size/2-UIS(3),UI_BG_SEL,1.0f);
    } else {
        BlendRectWin(x-size/3,y-size,x+size/3,y+size,UI_ACCENT,1.0f);
        BlendRectWin(x-size,y-size/3,x+size,y+size/3,UI_ACCENT,1.0f);
    }
}
/* Use the same bitmap alphabet as the rest of the game; choose integer backing
   sizes by available width AND height. Layout and input still share the card
   rectangles above, rather than adding a second set of clickable controls. */
static int ShopReadScale(void){return renderH>=1080?3:2;}
static int ShopGlyphWidth(const char* s,int scale){
    return ((TextSmallLiteralWidth(s)-2)*scale*winW+renderW-1)/renderW;
}
static int ShopGlyphHeight(int scale){return (FONT_H*scale*winH+renderH-1)/renderH;}
static int ShopMeasureLine(const char* s,RECT r,int scale){
    while(scale>1 && (ShopGlyphWidth(s,scale)>r.right-r.left ||
                      ShopGlyphHeight(scale)>r.bottom-r.top))--scale;
    return ShopGlyphWidth(s,scale)<=r.right-r.left &&
           ShopGlyphHeight(scale)<=r.bottom-r.top ? scale:0;
}
static void ShopLine(RECT r,const char* s,unsigned ink,int scale,int align){
    scale=ShopMeasureLine(s,r,scale);
    if(!scale || !s[0])return;
    const int w=ShopGlyphWidth(s,scale),h=ShopGlyphHeight(scale);
    int x=align<0?r.left:align>0?r.right-w:(r.left+r.right-w)/2;
    UiDrawLiteralAtScale(x,(r.top+r.bottom-h)/2,s,ink,scale);
}
/* Split a complete two-line label at a UTF-8 boundary, preferring whitespace
   for English. No slicing off a final digit or the percent sign of a price. */
static int ShopPair(const char* s,int width,int scale,char first[192],char second[192]){
    size_t n=strlen(s);
    if(!n || n>=192)return 0;
    strcpy(first,s);second[0]=0;
    if(ShopGlyphWidth(first,scale)<=width)return 1;
    for(int spaces=1;spaces>=0;spaces--)for(size_t i=n-1;i>0;i--){
        unsigned char c=(unsigned char)s[i];
        if((c&0xc0)==0x80 || (spaces && c!=' '))continue;
        const char* tail=s+i;
        while(*tail==' ')tail++;
        if(!*tail)continue;
        memcpy(first,s,i);first[i]=0;
        if(ShopGlyphWidth(first,scale)<=width && ShopGlyphWidth(tail,scale)<=width){
            strcpy(second,tail);return 2;
        }
    }
    return 0;
}
static void ShopBlock(RECT r,const char* s,unsigned ink,int scale){
    char first[192],second[192];
    const int width=r.right-r.left;
    if(!s || !s[0] || width<=0 || r.bottom<=r.top)return;
    for(;scale>0;scale--){
        int rows=ShopPair(s,width,scale,first,second);
        int h=ShopGlyphHeight(scale);
        if(!rows || rows*h>r.bottom-r.top)continue;
        int y=r.top+(r.bottom-r.top-rows*h)/2;
        ShopLine((RECT){r.left,y,r.right,y+h},first,ink,scale,-1);
        if(rows==2)ShopLine((RECT){r.left,y+h,r.right,y+h+h},second,ink,scale,-1);
        return;
    }
}
static void DrawSupplyCard(int row,RECT r) {
    const int pad=UIS(9),gap=UIS(4),x=r.left+pad,right=r.right-pad;
    const int width=right-x,height=r.bottom-r.top-2*pad;
    if(width<=0 || height<3*ShopGlyphHeight(1))return;
    const int scale=ShopReadScale(), compact=height<ShopGlyphHeight(scale)*6;
    int y=r.top+pad;
    int actionH=ShopGlyphHeight(scale);
    if(height<actionH*3+gap*2)actionH=ShopGlyphHeight(1);
    const int actionY=r.bottom-pad-actionH;
    const int discounted=ShopIsDiscounted(row),percent=ShopBeaconPercentAt(row);
    const int affordable=ShopCanBuyProduct(row);
    char badge[64],price[64],state[64],base[64];

    int titleH=ShopGlyphHeight(renderH>=1080?4:2);
    if(!ShopMeasureLine(ShopProductName(row),(RECT){x,0,right,titleH},scale))
        titleH+=ShopGlyphHeight(1);
    ShopBlock((RECT){x,y,right,y+titleH},ShopProductName(row),UI_INK_TITLE,scale);
    y+=titleH+gap;

    snprintf(price,sizeof price,Tr("%d GOLD","%d 金币"),ShopPriceAt(row));
    int priceScale=scale+1;
    if(priceScale>4)priceScale=4;
    int priceH=ShopGlyphHeight(priceScale);
    if(compact && priceH+actionH>height/2)priceH=ShopGlyphHeight(scale);
    if(actionY-y<priceH)priceH=ShopGlyphHeight(1);
    int metaH=ShopGlyphHeight(scale);
    if(actionY-y-priceH<metaH)metaH=ShopGlyphHeight(1);
    const int meta=(discounted||percent) && actionY-y>=priceH+metaH+gap;
    int priceY=actionY-priceH-gap-(meta?metaH:0);
    /* Short cards keep money and action visible before reserving icon space. */
    if(priceY<y){priceY=y;if(priceY+priceH>actionY)priceY=actionY-priceH;}
    int freeH=priceY-y-gap;
    const int side=width<freeH?width:freeH;
    RECT icon={(r.left+r.right-side)/2,y+(freeH-side)/2,(r.left+r.right+side)/2,y+(freeH+side)/2};
    if(side>=UIS(16))DrawSupplyIcon(row,icon);

    if(discounted){
        snprintf(badge,sizeof badge,g_lang==LANG_ZH?"限时省 %d%%":"SAVE %d%%",(int)(shopDiscountPct*100.0f+.5f));
        snprintf(base,sizeof base,Tr("WAS %d","原价 %d"),ShopBasePriceAt(row));
        const int split=x+width*54/100;
        if(meta){
            RECT left={x,priceY+priceH,split-2,priceY+priceH+metaH};
            if(!ShopMeasureLine(base,left,1))snprintf(base,sizeof base,"%d",ShopBasePriceAt(row));
            ShopLine(left,base,UI_INK_DIM,scale,-1);
            ShopLine((RECT){split,priceY+priceH,right,priceY+priceH+metaH},badge,UI_ACCENT,scale,1);
        }else snprintf(price,sizeof price,Tr("%d G   -%d%%","%d 金币  省 %d%%"),
                       ShopPriceAt(row),(int)(shopDiscountPct*100.0f+.5f));
    }
    if(percent && meta){
        snprintf(badge,sizeof badge,Tr("%d%% OF BALANCE","余额的 %d%%"),percent);
        ShopLine((RECT){x,priceY+priceH,right,priceY+priceH+metaH},badge,UI_INFO,scale,-1);
    }
    if(percent && !meta)snprintf(price,sizeof price,Tr("%d G  /  %d%%","%d 金币 / %d%%"),ShopPriceAt(row),percent);
    ShopLine((RECT){x,priceY,right,priceY+priceH},price,UI_GOLD,priceScale,-1);
    const float cooldown=ShopCooldownOf(row);
    if(cooldown>.05f)snprintf(state,sizeof state,Tr("RESTOCK %ds","补货中 %d 秒"),(int)ceilf(cooldown));
    else snprintf(state,sizeof state,"%s",affordable?Tr("BUY","购买"):Tr("FULL / LOW GOLD","满载或金币不足"));
    BlendRectWin(r.left,actionY-2,r.right,r.bottom,UI_BG_PANEL,.62f);
    ShopLine((RECT){x,actionY,right,r.bottom-pad},state,affordable?UI_OK:UI_INK_DIM,scale,-1);
}
static void DrawRecoveryCard(int row,RECT r) {
    int x=r.left+UIS(8),right=r.right-UIS(8),top=r.top+UIS(4),bottom=r.bottom-UIS(4);
    int scale=ShopReadScale(),height=bottom-top;
    const char* name=ShopServiceName(row);
    char text[160];
    if(row<3)snprintf(text,sizeof text,Tr("%d GOLD | USES %d","%d 金币 | 已用 %d 次"),ShopServicePrice(row),ShopServiceUses(row));
    else if(row==4)snprintf(text,sizeof text,Tr("FREE | CD %ds","免费 | 冷却 %d 秒"),(int)ceilf(calibCooldown));
    else snprintf(text,sizeof text,"%s",Tr("FREE | SKILL LIMIT","免费 | 技能限制"));
    int rows=height>=ShopGlyphHeight(scale)*3+UIS(3)?3:2;
    int cell=height/rows;
    ShopLine((RECT){x,top,right,top+cell},name,UI_INK_TITLE,scale,-1);
    ShopLine((RECT){x,top+cell,right,top+2*cell},text,UI_GOLD,scale,-1);
    if(rows==3)ShopLine((RECT){x,top+2*cell,right,bottom},ShopServiceStatus(row),
                       ShopServiceCanUse(row)?UI_OK:UI_INK_DIM,scale,-1);
}
static void DrawRecoveryDetail(void) {
    RECT first;SafehouseCardRect(0,&first);MenuGeo g=GetMenuGeo();
    int x=first.right+UIS(20),right=g.panel.right-UIS(28),bottom=g.panel.bottom-UIS(65),y=first.top;
    int row=shopRow<5?shopRow:0,w=right-x;char text[160];
    UiPanel(x-UIS(8),y,right+UIS(8),bottom,UI_PANEL_NORMAL);y+=UIS(12);
    y=UiDossierText(ShopServiceName(row),x,y,w,bottom,UI_INK_TITLE)+UIS(18);
    if(row<3){float values[3]={sanity,battery,stamina};float maximum=row==0?SanityMax():row==1?(float)BatteryMax():StaminaMax();
        snprintf(text,sizeof(text),Tr("CURRENT %.0f / %.0f","当前 %.0f / %.0f"),(double)values[row],(double)maximum);
        y=UiDossierText(text,x,y,w,bottom,UI_INK)+UIS(10);
        UiBar(x,y,w,UIS(8),values[row]/fmaxf(1,maximum),UI_BAR_NORMAL,UI_ACCENT);y+=UIS(20);
        snprintf(text,sizeof(text),Tr("RESTORE +%.2f / PRICE %d GOLD","本次恢复 +%.2f / 当前价格 %d金币"),(double)ShopServiceGain(row),ShopServicePrice(row));
        y=UiDossierText(text,x,y,w,bottom,UI_GOLD)+UIS(12);
        y=UiDossierText(row==0?Tr("Unlimited recovery. Every use doubles this service price for the rest of the run.","无次数限制。每次使用后，本项服务本局价格翻倍。"):Tr("No cooldown or use limit; prices double per use and persist between floors.","无冷却、无次数限制；每次价格翻倍，跨层保留涨价。"),x,y,w,bottom,UI_INK_DIM)+UIS(14);
    }else y=UiDossierText(row==3?Tr("Skip this non-boss floor. Requires the permanent SHORTCUT skill; once per run.","需要永久捷径技能，跳过当前非首领层，每局限一次。"):Tr("Each QWER hit restores sanity and battery; combos improve recovery. Six misses end the game. Finish for gold. Passive resource drain pauses during play.","每次QWER命中恢复理智和电量，连击提高恢复量；累计6次失误结束。完成可获金币，游玩期间暂停自然理智与电量消耗。"),x,y,w,bottom,UI_INK)+UIS(15);
    if(row==4){
        snprintf(text,sizeof text,Tr("GOLD STILL AVAILABLE ON THIS FLOOR: %d","本层节律校准剩余金币：%d"),RunEconomyRhythmRemaining());
        y=UiDossierText(text,x,y,w,bottom,UI_GOLD)+UIS(6);
    }
    UiDossierText(ShopServiceStatus(row),x,y,w,bottom-UIS(10),ShopServiceCanUse(row)?UI_OK:UI_INFO);
}
static void DrawUpgradeCard(int row,RECT r) {
    int pad=4,x=r.left+pad+UIS(4),right=r.right-pad,y=r.top+pad,bottom=r.bottom-pad;
    int level=RunUpgLevel(row),cost=RunUpgCost(row),h=(bottom-y)/4;
    const char *desc=Tr(RunUpgDesc(row),RunUpgDescZh(row));
    char effect[144],price[72];
    if(row==4 && CanityRules256Active()){
        WrenchActionSpec light,heavy;
        Tact256WrenchSpec(WRENCH_ACT_LIGHT,level,&light);
        Tact256WrenchSpec(WRENCH_ACT_HEAVY,level,&heavy);
        snprintf(effect,sizeof effect,Tr("CD %.1f/%.1fs  Heavy push %.1fm","轻/重冷却 %.1f/%.1f秒  重击退 %.1f格"),
            (double)light.cooldown,(double)heavy.cooldown,(double)heavy.knockback);
        desc=effect;
    }else if(row==RUN_UPG_MINIMAP){
        snprintf(effect,sizeof effect,Tr("Trail: %d cells / Free map","足迹：%d 格 / 地图免费"),6*level);
        desc=effect;
    }
    if(cost<0)snprintf(price,sizeof price,"%s",Tr("MAX LEVEL","已满级"));
    else snprintf(price,sizeof price,Tr("LV %d/%d / %d GOLD","等级 %d/%d / %d 金币"),level,RUN_UPG_MAX,cost);
    int one=(FONT_H*winH+renderH-1)/renderH;
    if(h<one)h=one;
    UiFitSettingLine((RECT){x,y,right,y+h},Tr(RunUpgName(row),RunUpgNameZh(row)),UI_INK_TITLE,-1);
    y+=h;
    int pip=(right-x)/RUN_UPG_MAX;
    for(int i=0;i<RUN_UPG_MAX;i++)
        BlendRectWin(x+i*pip,y,x+(i+1)*pip-3,y+2,i<level?UI_ACCENT:UI_EDGE,1);
    UiFitReadingBlock((RECT){x,y+3,right,bottom-h},desc,UI_INK);
    UiFitSettingLine((RECT){x,bottom-h,right,bottom},price,cost>=0&&WalletCanPayRun(cost)?UI_GOLD:UI_INK_DIM,-1);
}
#include "station_counter_p7.inc"
#include "station_workshop_p7.inc"
void DrawSafehousePage(void) {
    if(ShopStationDetail()){drawCounter7();return;}
    if(StationWorkshop7()){drawWorkshop7();return;}
    MenuGeo g=GetMenuGeo();
    UiPanel9(g.panel.left,g.panel.top,g.panel.right,g.panel.bottom,0);
    DrawPageTabs();
    int x0,y0,x1,y1;
    ShopBackButtonRect(&x0,&y0,&x1,&y1);
    UiRow(x0,y0,x1,y1,UI_ROW_NORMAL,1.0f);
    ShopLine((RECT){x0+2,y0,x1-2,y1},Tr("BACK","返回"),UI_ACCENT,ShopReadScale(),0);
    UiWalletAt(g.panel.right-UIS(18),g.panel.top+UIS(4),ShopReadScale(),WalletRun(),1);
    if(shopPage==SHP_SHOP){RECT r;char refresh[96];ShopRefreshButtonRect(&r);
        UiRow(r.left,r.top,r.right,r.bottom,UI_ROW_NORMAL,1);
        if(air.enabled)snprintf(refresh,sizeof(refresh),"%s",Tr("RESTOCK AT AIRLOCK","在气闸刷新"));
        else if(ShopRefreshCooldown()>0)snprintf(refresh,sizeof(refresh),Tr("RESTOCK IN %ds  [F5]","刷新剩余 %d秒 [F5]"),(int)ceilf(ShopRefreshCooldown()));
        else snprintf(refresh,sizeof(refresh),"%s",Tr("REFRESH STOCK [F5]","刷新补给 [F5]"));
        r.left+=UIS(6);r.right-=UIS(6);
        ShopBlock(r,refresh,ShopRefreshCooldown()>0?UI_INK_DIM:UI_ACCENT,ShopReadScale());
    }
    int count=shopPage==SHP_UPGRADE?RUN_UPG_COUNT:(shopPage==SHP_REST?5:4);
    for(int row=0;row<ShopRowCount();row++) {
        RECT r;
        SafehouseCardRect(row,&r);
        if(r.right<=r.left || r.bottom<=r.top)continue;
        const int focused=shopRow==row;
        const int hovered=safehouseHoverRow==row &&
            g_mousePos.x>=r.left && g_mousePos.x<r.right &&
            g_mousePos.y>=r.top && g_mousePos.y<r.bottom;
        /* Hover must follow the displayed card, not reassign the Enter target. */
        UiRow(r.left,r.top,r.right,r.bottom,focused?UI_ROW_SEL:UI_ROW_NORMAL,1.0f);
        FrameRectWin(r.left,r.top,r.right,r.bottom,focused?UI_EDGE_HOT:hovered?UI_INFO:UI_EDGE,
                     .95f,focused||hovered?2:1);
        if(row>=count) {
            const char* label=Tr("LEAVE SAFE HOUSE","离开安全屋");
            char footer[160];
            snprintf(footer,sizeof(footer),"%s",label);
            r.left+=UIS(6);r.right-=UIS(6);
            ShopLine(r,footer,UI_ACCENT,ShopReadScale(),0);
        } else if(shopPage==SHP_SHOP)DrawSupplyCard(row,r);
        else if(shopPage==SHP_REST)DrawRecoveryCard(row,r);
        else DrawUpgradeCard(row,r);
    }
    if(shopPage==SHP_REST)DrawRecoveryDetail();
}
