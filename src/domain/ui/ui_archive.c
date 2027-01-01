#include "ui_field_style.h"
#include "events.h"
#include "loop_api.h"
#include "state.h"
#include "world_api.h"
#include "evolution_art.h"
#include "threat_tier.h"
#include "player_api.h"
/* Shared guide entrance; monster and room records keep independent selections. */
#include "common.h"
#include "ui_archive.h"
#include "ui.h"
#include "ui_text.h"
#include "ui_pages.h"
#include "ui_menu.h"
#include "ui_theme.h"
#include "bestiary.h"
#include "room_archetype.h"
#include "room_theme.h"
#include "hatch.h"
#include "sprites.h"
#include "render.h"
#include "lang.h"
#include "present_api.h"
#include "protocol.h"
#include "achievements.h"
#include "config_256.h"
#include "tactical_256.h"
#include "system_256.h"
#include "tactical_tools.h"
#include "ui_item_stamp.inc"
#include "archive_preview.h"
#include "audio.h"
#include "loop_private.h"
#include "training_drills_256.h"
static int archiveTab=ARCHIVE_MONSTERS,roomSelection=0,eventSelection=0;
static int extraTabSelection[ARCHIVE_TAB_COUNT]={0};
static int detailScroll=0,detailScrollMax=0;
static int portraitTier=-1,archiveVisited,previewDragging,previewMouseX,previewVariant;
static int rememberedScroll[ARCHIVE_TAB_COUNT][128],rememberedTier[BESTIARY_COUNT]={-1,-1,-1,-1,-1,-1,-1},lastValidEntry[ARCHIVE_TAB_COUNT];
static unsigned newMonsterRecords,knownTiers[BESTIARY_COUNT],knownCounters[BESTIARY_COUNT];
static int knownStage[BESTIARY_COUNT];
static RECT previewImage,previewButtons[8];
static float previewAge,previewRedraw;
static int previewWasOpen;
static int rectHit(RECT r,int x,int y){return x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom;}
static void saveScroll(void);
static void stopPreview(void){AudioArchiveStop();Sys256ArchivePreviewLeave();previewDragging=0;previewAge=0;}
static void resetPreview(void){stopPreview();SysArchivePreview *v=Sys256ArchivePreviewState();v->yawDeg=0;v->zoom=1;previewVariant=0;}
static void clearPreviewHit(void){memset(&previewImage,0,sizeof previewImage);memset(previewButtons,0,sizeof previewButtons);}
static int dossierStage(int id){return CanityRules256Active()?Sys256DossierStage(id):BestiaryStage(id);}
static int dossierKnown(int id){return id>=0&&id<BESTIARY_COUNT&&(BestiaryIsSeen(id)||dossierStage(id)>0);}
static int tierKnown(int id,int tier){return CanityRules256Active()?Sys256DossierTierSeen(id,tier):BestiaryIsSeen(id);}
static void updateArchiveDiscovery(void){for(int i=0;i<BESTIARY_COUNT;i++){int n=dossierStage(i);const SysMonsterDossier*d=Sys256DossierGet(i);unsigned tiers=d?d->seenTierMask:0,counters=d?d->counterMask:0;if(n>knownStage[i]||(tiers&~knownTiers[i])||(counters&~knownCounters[i]))newMonsterRecords|=1u<<i;knownStage[i]=n;knownTiers[i]=tiers;knownCounters[i]=counters;}}

int UiArchiveTab(void){return archiveTab;}
int UiArchiveEntryCount(void){
    switch(archiveTab){
    case ARCHIVE_MONSTERS:     return BESTIARY_COUNT;
    case ARCHIVE_ROOMS:        return ROOM_ARCHETYPE_COUNT;
    case ARCHIVE_EVENTS:       return EVENT_COUNT;
    case ARCHIVE_TOOLS:        return 14;
    case ARCHIVE_ROLES:        return 4;
    case ARCHIVE_SUPPLIES:     return 6;
    case ARCHIVE_STORY:        return 6;
    case ARCHIVE_ACHIEVEMENTS: return ACH_COUNT;
    default:                   return BESTIARY_COUNT;
    }
}
int UiArchiveSelection(void){
    if(archiveTab==ARCHIVE_MONSTERS) return bestiarySel;
    if(archiveTab==ARCHIVE_ROOMS)    return roomSelection;
    if(archiveTab==ARCHIVE_EVENTS)   return eventSelection;
    if(archiveTab>=0 && archiveTab<ARCHIVE_TAB_COUNT) return extraTabSelection[archiveTab];
    return bestiarySel;
}
static void saveScroll(void){int i=UiArchiveSelection();if(archiveTab>=0&&archiveTab<ARCHIVE_TAB_COUNT&&i>=0&&i<128)rememberedScroll[archiveTab][i]=detailScroll;}
static void restoreScroll(void){int i=UiArchiveSelection();detailScroll=archiveTab>=0&&archiveTab<ARCHIVE_TAB_COUNT&&i>=0&&i<128?rememberedScroll[archiveTab][i]:0;detailScrollMax=0;}
void UiArchiveSelect(int entry){
    const int tab=archiveTab;
    if(tab<0 || tab>=ARCHIVE_TAB_COUNT || entry<0 || entry>UiArchiveEntryCount())return;
    if(UiArchiveSelection()==entry){if(tab==ARCHIVE_MONSTERS&&entry<BESTIARY_COUNT)newMonsterRecords&=~(1u<<entry);return;}
    if(entry<UiArchiveEntryCount())lastValidEntry[tab]=entry;
    if(UiArchiveSelection()!=entry){saveScroll();if(tab==ARCHIVE_MONSTERS){
        if(bestiarySel>=0&&bestiarySel<BESTIARY_COUNT)rememberedTier[bestiarySel]=portraitTier;
        resetPreview();clearPreviewHit();
    }}
    if(tab==ARCHIVE_ROOMS)roomSelection=entry;
    else if(tab==ARCHIVE_EVENTS)eventSelection=entry;
    else if(tab==ARCHIVE_MONSTERS){bestiarySel=entry;if(entry>=0&&entry<BESTIARY_COUNT){portraitTier=rememberedTier[entry];newMonsterRecords&=~(1u<<entry);}}
    else extraTabSelection[tab]=entry;
    restoreScroll();uiDirty=1;
}
void UiArchiveSetTab(int tab){
    if(tab<ARCHIVE_MONSTERS||tab>=ARCHIVE_TAB_COUNT||tab==archiveTab)return;
    saveScroll();if(tab==ARCHIVE_ROLES || archiveTab==ARCHIVE_ROLES)resetPreview();else stopPreview();clearPreviewHit();archiveTab=tab;restoreScroll();menuScrollOffsets[STATE_BESTIARY]=0;uiDirty=1;
}
static MainMenuAction archiveOrigin=MENU_BESTIARY;
void UiArchiveOrigin(MainMenuAction action){archiveOrigin=action==MENU_ACHIEVEMENTS?action:MENU_BESTIARY;}
MainMenuAction UiArchiveOriginAction(void){return archiveOrigin;}
void UiArchiveOpen(void){
    if(!archiveVisited){archiveVisited=1;for(int i=0;i<BESTIARY_COUNT;i++)rememberedTier[i]=-1;resetPreview();}
    updateArchiveDiscovery();stopPreview();clearPreviewHit();restoreScroll();previewWasOpen=1;uiDirty=1;
}
void UiArchiveClose(void){const int tab=archiveTab;saveScroll();if(tab>=0&&tab<ARCHIVE_TAB_COUNT&&UiArchiveSelection()>=UiArchiveEntryCount())UiArchiveSelect(lastValidEntry[tab]);stopPreview();clearPreviewHit();previewWasOpen=0;}
void UiArchiveTick(float dt){
    int open=currentState==STATE_BESTIARY;
    if(!open){if(previewWasOpen)UiArchiveClose();return;}
    previewWasOpen=1;
    if(archiveTab!=ARCHIVE_ROLES && (archiveTab!=ARCHIVE_MONSTERS||bestiarySel<0||bestiarySel>=BESTIARY_COUNT||!dossierKnown(bestiarySel)))return;
    if(dt>0&&isfinite(dt))previewAge+=fminf(dt,.2f);
    if(Sys256ArchivePreviewState()->audioPlaying&&previewAge>3.f){AudioArchiveStop();Sys256ArchivePreviewState()->audioPlaying=0;}
    if(previewAge-previewRedraw>=.10f||previewAge<previewRedraw){previewRedraw=previewAge;uiDirty=1;}
}
MenuGeo UiArchiveGeometry(void){
    MenuGeo g;memset(&g,0,sizeof(g));
    int pad=UIS(16),th=TextHeightWin();
    if(pad>winH/18)pad=winH/18;
    if(pad<4)pad=4;
    g.title=Tr("CONTAINMENT ARCHIVE","收容档案");
    g.panel=(RECT){pad,pad,winW-pad,winH-pad};g.titleY=g.panel.top+pad;
    g.firstY=g.titleY+th*2+UIS(28);g.count=UiArchiveEntryCount()+1;
    int available=g.panel.bottom-g.firstY-th-UIS(16);
    if(archiveTab==ARCHIVE_EVENTS) {
        available=g.panel.bottom-g.firstY-pad;
        g.rowH=th+UIS(8);
        if(available/g.count>g.rowH)g.rowH=available/g.count;
        g.maxVisibleRows=available/g.rowH;
        if(g.maxVisibleRows>g.count)g.maxVisibleRows=g.count;
        if(g.maxVisibleRows<0)g.maxVisibleRows=0;
        g.scrollOffset=UiArchiveSelection()-g.maxVisibleRows+1;
        if(g.scrollOffset>g.count-g.maxVisibleRows)g.scrollOffset=g.count-g.maxVisibleRows;
        if(g.scrollOffset<0)g.scrollOffset=0;
        return g;
    }
    g.rowH=available/g.count;
    if(g.rowH<th+UIS(10))g.rowH=th+UIS(10);
    g.maxVisibleRows=available/g.rowH;
    if(g.maxVisibleRows<1)g.maxVisibleRows=1;
    if(g.maxVisibleRows>g.count)g.maxVisibleRows=g.count;
    int selected=UiArchiveSelection();
    g.scrollOffset=selected-g.maxVisibleRows+1;
    if(g.scrollOffset<0)g.scrollOffset=0;
    if(g.scrollOffset>g.count-g.maxVisibleRows)g.scrollOffset=g.count-g.maxVisibleRows;
    return g;
}
RECT UiArchiveTabRect(MenuGeo g,int tab){
    int pad=UIS(10),th=TextHeightWin(),width=(g.panel.right-g.panel.left-pad*(ARCHIVE_TAB_COUNT+1))/ARCHIVE_TAB_COUNT;
    int left=g.panel.left+pad+(width+pad)*tab;
    return (RECT){left,g.titleY+th+UIS(6),left+width,g.firstY-UIS(8)};
}
static int ArchiveSplit(MenuGeo g) {
    int width=g.panel.right-g.panel.left;
    return g.panel.left+width*32/100;
}
int UiArchiveRowAt(int x,int y) {
    MenuGeo g=UiArchiveGeometry();
    if(x>=ArchiveSplit(g))return -1;
    for(int i=g.scrollOffset;i<g.count && i<g.scrollOffset+g.maxVisibleRows;i++) {
        RECT row=RowRect(g,i);
        if(x>=row.left && x<row.right && y>=row.top && y<row.bottom)return i;
    }
    return -1;
}
int UiArchiveInDetail(int x) { return x>=ArchiveSplit(UiArchiveGeometry()); }

int UiArchiveTabAt(int x,int y){
    MenuGeo g=UiArchiveGeometry();
    for(int tab=0;tab<ARCHIVE_TAB_COUNT;tab++){
        RECT r=UiArchiveTabRect(g,tab);
        if(x>=r.left && x<r.right && y>=r.top && y<r.bottom)return tab;
    }
    return -1;
}
void UiArchiveScrollDetail(int lines){
    detailScroll+=lines;
    if(detailScroll<0)detailScroll=0;
    if(detailScroll>detailScrollMax)detailScroll=detailScrollMax;
    uiDirty=1;
}
static RECT DetailButtonRect(MenuGeo g,int down){
    int w=UIS(64),h=TextHeightWin()+UIS(8),right=g.panel.right-UIS(12);
    return (RECT){right-(2-down)*w-UIS(8),g.panel.bottom-h-UIS(8),right-(1-down)*w-UIS(12),g.panel.bottom-UIS(8)};
}
int UiArchiveDetailButtonAt(int x,int y){
    if(UiArchiveSelection()>=UiArchiveEntryCount() || (archiveTab!=ARCHIVE_ROOMS && !detailScrollMax))return 0;
    MenuGeo g=UiArchiveGeometry();
    for(int down=0;down<2;down++){
        RECT r=DetailButtonRect(g,down);
        if(x>=r.left && x<=r.right && y>=r.top && y<=r.bottom)return down?1:-1;
    }
    return 0;
}

static int DossierFlow(const char* text,int x,int y,int width,int bottom,unsigned color,int skip,int *remaining,int draw){
    if(remaining)*remaining=0;
    if(!text || width<=0)return y;
    int height=TextMediumLiteralHeight(),step=height+UIS(4);
    while(*text && y+height<=bottom){
        char line[256];int used=0,fit=0;
        if(*text=='\n'){text++;if(skip>0)skip--;else y+=step;continue;}
        while(text[used] && text[used]!='\n' && used<240){
            unsigned char c=(unsigned char)text[used];int n=c<128?1:c<224?2:c<240?3:4;
            if(used+n>=250)break;
            int valid=1;for(int i=1;i<n;i++)if(!text[used+i] || ((unsigned char)text[used+i]&0xC0)!=0x80)valid=0;
            if(!valid)n=1;
            memcpy(line+used,text+used,(size_t)n);used+=n;line[used]=0;
            if(TextMediumLiteralWidth(line)>width)break;
            fit=used;
        }
        if(!fit)break;
        fit=UiWrapBytes(text,fit);
        line[fit]=0;
        if(skip>0)skip--;
        else {if(draw)DrawTextMediumLiteralWin(x,y,line,color);y+=step;}
        text+=fit;
        while(*text==' ')text++;
        if(*text=='\n')text++;
    }
    if(remaining)*remaining=*text && skip==0;
    return y;
}

int UiDossierMeasure(const char* text,int width){
    return DossierFlow(text,0,0,width,0x3fffffff,0,0,NULL,0);
}

int UiDossierScrolled(const char* text,int x,int y,int width,int bottom,unsigned color,int skip,int *remaining){
    return DossierFlow(text,x,y,width,bottom,color,skip,remaining,1);
}

int UiDossierText(const char* text,int x,int y,int width,int bottom,unsigned color){
    return UiDossierScrolled(text,x,y,width,bottom,color,0,NULL);
}

void UiDossierPortrait(int spriteId, RECT box, int identified) {
    if (!SpritesReady() || !pixels || renderW <= 0 || renderH <= 0 || winW <= 0 || winH <= 0) return;
    Sprite* sprite = SpriteGet(spriteId);
    if (!sprite || !sprite->px) return;
    int sx = sprite->bx0, sy = sprite->by0;
    int sw = sprite->bx1-sx, sh = sprite->by1-sy;
    if (sx < 0 || sy < 0 || sw <= 0 || sh <= 0 || sprite->bx1 > sprite->w || sprite->by1 > sprite->h) {
        sx = sy = 0; sw = sprite->w; sh = sprite->h;
    }
    int left = box.left*renderW/winW, top = box.top*renderH/winH;
    int bw = (box.right-box.left)*renderW/winW, bh = (box.bottom-box.top)*renderH/winH;
    if (bw <= 0 || bh <= 0 || sw <= 0 || sh <= 0) return;
    float k = (float)bw/sw; if ((float)bh/sh < k) k = (float)bh/sh;
    int w = (int)(sw*k), h = (int)(sh*k);
    if (w <= 0 || h <= 0) return;
    left += (bw-w)/2; top += (bh-h)/2;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        unsigned int pixel = sprite->px[(sy+y*sh/h)*sprite->w + sx+x*sw/w];
        float alpha = (float)(pixel >> 24)/255.0f;
        if (alpha <= 0.0f) continue;
        PutPixelBlend(left+x,top+y,identified ? (pixel&0xFFFFFFu) : 0x001C2935u,alpha);
    }
}

static int DisplayTier(void) {
    if(portraitTier>=0&&tierKnown(bestiarySel,portraitTier))return portraitTier;
    int current=UiThemeTier();if(tierKnown(bestiarySel,current))return current;
    for(int t=3;t>=0;t--)if(tierKnown(bestiarySel,t))return t;
    return -1;
}
static RECT TierRect(MenuGeo g,int i){int left=g.panel.left+(g.panel.right-g.panel.left)*32/100+UIS(16);int w=(g.panel.right-UIS(16)-left)/5;int y=g.firstY+TextMediumLiteralHeight()*2+UIS(16);return (RECT){left+i*w,y,left+(i+1)*w-UIS(3),y+TextMediumLiteralHeight()+UIS(8)};}
static void archiveChooseTier(int tier){if(tier<0||tierKnown(bestiarySel,tier)){portraitTier=tier;if(bestiarySel>=0&&bestiarySel<BESTIARY_COUNT)rememberedTier[bestiarySel]=tier;stopPreview();uiDirty=1;}}
int UiArchiveTierClick(int x,int y){if(currentState!=STATE_BESTIARY||archiveTab!=ARCHIVE_MONSTERS)return 0;MenuGeo g=UiArchiveGeometry();for(int i=0;i<5;i++){RECT r=TierRect(g,i);if(rectHit(r,x,y)){archiveChooseTier(i<4?i:-1);return 1;}}return 0;}
static const int archiveSfx[7]={SFX_HUNTER_VOICE,SFX_LIGHT_LAUGH,SFX_WRIGGLE,SFX_COLLECTOR_STEP,SFX_SCAVENGER,SFX_WARDEN,SFX_BREATH};
static const int archiveTools[7]={7,0,9,10,12,13,11};
static int archiveRelatedTool(int id){
    static const int item[16]={-1,-1,1,0,2,3,4,5,6,7,11,12,8,9,10,13};
    if(id<0||id>=BESTIARY_COUNT)return -1;
    if(CanityRules256Active()){
        const SysMonsterDossier*d=Sys256DossierGet(id);
        if(d)for(int m=2;m<16;m++)if(d->counterMask&(1u<<m))return item[m];
        if(dossierStage(id)<4)return -1;
    }
    return archiveTools[id];
}
static void playArchiveSound(void){if(DisplayTier()<0)return;SysArchivePreview *v=Sys256ArchivePreviewState();if(v->audioPlaying){AudioArchiveStop();v->audioPlaying=0;}else{AudioArchivePlay(archiveSfx[bestiarySel]);v->audioPlaying=1;previewAge=0;}uiDirty=1;}

static int previewVisible(void){if(currentState==STATE_BESTIARY&&archiveTab==ARCHIVE_ROLES)return UiArchiveSelection()>=0 && UiArchiveSelection()<4;return currentState==STATE_BESTIARY&&archiveTab==ARCHIVE_MONSTERS&&bestiarySel>=0&&bestiarySel<BESTIARY_COUNT&&DisplayTier()>=0;}
static void previewMode(int mode){int unlocked=CanityRules256Active()?dossierStage(bestiarySel):BestiaryStage(bestiarySel)+1;if(mode>=2&&unlocked<3)return;if(mode==3&&unlocked<4)return;Sys256ArchivePreviewState()->animState=mode;previewAge=0;uiDirty=1;}
static void zoomArchive(int direction){SysArchivePreview *v=Sys256ArchivePreviewState();v->zoom=fminf(1.65f,fmaxf(.70f,(v->zoom>0?v->zoom:1)*(direction>0?1.12f:1.f/1.12f)));uiDirty=1;}
static void rotateArchive(float delta){SysArchivePreview *v=Sys256ArchivePreviewState();v->yawDeg=fmodf(v->yawDeg+delta,360.f);uiDirty=1;}
int UiArchiveTierKey(int key){if(currentState!=STATE_BESTIARY||archiveTab!=ARCHIVE_MONSTERS)return 0;if(key>='1'&&key<='4'){archiveChooseTier(key-'1');return 1;}if(key=='0'){archiveChooseTier(-1);return 1;}if(!previewVisible())return 0;
    switch(key){case 'Z':rotateArchive(-15);break;case 'X':rotateArchive(15);break;case 0x6b:case 0xbb:zoomArchive(1);break;case 0x6d:case 0xbd:zoomArchive(-1);break;case 'V':if(bestiarySel==BST_ID_HUNTER)previewVariant=(previewVariant+1)%3;else return 0;break;case 'P':playArchiveSound();break;default:return 0;}uiDirty=1;return 1;}
int UiArchivePreviewClick(int x,int y){if(!previewVisible())return 0;
    if(archiveTab==ARCHIVE_ROLES)return UiArchivePreviewDragBegin(x,y);
    for(int i=0;i<8;i++)if(rectHit(previewButtons[i],x,y)){
        if(i<4)previewMode(i);else if(i==4)playArchiveSound();else if(i==5){if(bestiarySel==BST_ID_HUNTER)previewVariant=(previewVariant+1)%3;}else if(i==6){int tool=archiveRelatedTool(bestiarySel);if(tool>=0){UiArchiveSetTab(ARCHIVE_TOOLS);UiArchiveSelect(tool);}}else resetPreview();uiDirty=1;return 1;}
    return UiArchivePreviewDragBegin(x,y);
}
int UiArchivePreviewDragBegin(int x,int y){if(previewVisible()&&rectHit(previewImage,x,y)){previewDragging=1;previewMouseX=x;return 1;}return 0;}
int UiArchivePreviewMove(int x){if(!previewDragging||!previewVisible())return 0;rotateArchive((x-previewMouseX)*.55f);previewMouseX=x;return 1;}
void UiArchivePreviewRelease(void){previewDragging=0;}
int UiArchivePreviewWheel(int x,int y,int direction){if(previewVisible()&&rectHit(previewImage,x,y)){zoomArchive(direction);return 1;}return 0;}
static void archiveButton(RECT r,const char *label,int hot,int usable){
    UiPanel(r.left,r.top,r.right,r.bottom,hot&&usable?UI_PANEL_HOT:UI_PANEL_NORMAL);
    /* Leave the distressed border visible and keep the label field clear. */
    BlendRectWin(r.left+3,r.top+2,r.right-3,r.bottom-2,hot&&usable?UI_BG_SEL:UI_BG_PANEL,1);
    UiFitSettingLine((RECT){r.left+2,r.top+2,r.right-2,r.bottom-2},label,usable?UI_INK:0x58616a,0);
}
static const char *const basicEn[7]={"Quiet movement and changing direction help you escape.","Break sight; extinguish the flashlight when necessary.","Keep distance and leave yourself an alternate path.","Do not chase stolen gold into an unknown dead end.","Keep moving between distinct hiding places.","Stop moving when the powered sentinel gives warning.","Be cautious around suspicious containers."};
static const char *const basicZh[7]={"降低脚步声，改变方向脱离危险。","遮断视线，必要时熄灭手电。","保持距离，为自己留另一条退路。","不要为了追回金币贸然进入死路。","及时转移，不要反复进入同一藏身处。","警卫发出预警时停止位移。","警惕形迹可疑的物资箱。"};
/* Dossier counter names share the portable catalog with shop and backpack.
   The mask is historical data; keep all bit indices and monster names. */
static const char *counterMethodName(int m){
    static const int portable[]={1,0,2,3,4,5,6};
    if(m>=2 && m<=8)return InventoryName(portable[m-2]);
    if(m==9)return InventoryName(TOOL_FIRST_ITEM+TOOL_ACOUSTIC);
    static const char *const en[]={"Reveal dust","Trace eraser","Prism","Solvent","Magnet","Pulse"};
    static const char *const zh[]={"显影粉","清痕剂","棱镜","溶剂","磁力牵引","脉冲弹"};
    if(m>=10 && m<16)return Tr(en[m-10],zh[m-10]);
    return m==0?Tr("Natural escape","自然脱离"):Tr("Wrench","扳手");
}
/* Append a complete dossier fragment or leave the existing UTF-8 text
   untouched. The larger body fits every current biography and counter list;
   a future oversized fragment cannot leave a partial multibyte glyph. */
static void ArchiveAppend(char *body,size_t capacity,size_t *used,const char *format,...){
    if(!capacity || *used>=capacity-1)return;
    va_list args,probe;
    va_start(args,format);va_copy(probe,args);
    int required=vsnprintf(NULL,0,format,probe);va_end(probe);
    if(required>=0 && (size_t)required<capacity-*used){
        int written=vsnprintf(body+*used,capacity-*used,format,args);
        if(written==required)*used+=(size_t)written;
        else body[*used]='\0';
    }
    va_end(args);
}
static void DrawMonsterArchive(MenuGeo g) {
    int th=TextHeightWin(),pad=UIS(16),split=ArchiveSplit(g),x=split+pad,right=g.panel.right-pad;
    UiPanel(g.panel.left,g.panel.top,g.panel.right,g.panel.bottom,UI_PANEL_NORMAL);DrawTextCenterWin(winW/2,g.titleY,Tr("CONTAINMENT ARCHIVE","收容档案"),UI_ACCENT);
    char text[256];int selected=bestiarySel;
    for(int id=g.scrollOffset;id<g.count&&id<g.scrollOffset+g.maxVisibleRows;id++){
        RECT row=RowRect(g,id);if(id==selected)BlendRectWin(row.left,row.top,row.right,row.bottom,UI_BG_SEL,.95f);
        if(id==BESTIARY_COUNT)snprintf(text,sizeof text,"< %s",Tr("BACK","返回"));else if(!BestiaryIsActive(id))snprintf(text,sizeof text,"%02d  %s",id+1,Tr("ARCHIVED","旧版记录"));
        else snprintf(text,sizeof text,"%02d  %s%s",id+1,dossierKnown(id)?Tr(bestiary[id].nameEn,bestiary[id].nameZh):"???",(newMonsterRecords&(1u<<id))?" *":"");
        ClampRowText(text,row.right-row.left-UIS(12));DrawTextWin(row.left+UIS(6),row.top+(row.bottom-row.top-th)/2,text,id==selected?UI_ACCENT:UI_INK_DIM);
    }
    clearPreviewHit();
    int id=bestiarySel;if(id<0||id>=BESTIARY_COUNT){UiDossierText(Tr("Return to the main menu. Your archive is kept.","返回主菜单，已发现的档案会保留。"),x,g.firstY,right-x,g.panel.bottom-pad,UI_INK_DIM);return;}
    const BestiaryEntry *entry=&bestiary[id];const SysMonsterDossier *d=Sys256DossierGet(id);
    int seen=dossierKnown(id),modern=CanityRules256Active(),stage=modern?Sys256DossierStage(id):(BestiaryStage(id)?BestiaryStage(id)+1:0),active=BestiaryIsActive(id),t=DisplayTier();
    char heading[160];if(seen)snprintf(heading,sizeof heading,"%s / %s",Sys256DossierCode(id),id==BST_ID_HUNTER?Tr("SOUND HUNTER / THREE FORMS","听声鬼／三种形态"):Tr(entry->nameEn,entry->nameZh));else snprintf(heading,sizeof heading,"%s",Tr("UNIDENTIFIED","未知生物"));
    int y=UiDossierText(heading,x,g.firstY,right-x,g.panel.bottom-pad,UI_INK_TITLE);
    snprintf(text,sizeof text,"%s / %s",active?Tr("ACTIVE","现役"):Tr("ARCHIVED","旧版记录"),seen?Tr(entry->tagEn,entry->tagZh):"???");y=UiDossierText(text,x,y,right-x,g.panel.bottom-pad,UI_INK_DIM);
    const char *tierNames[5]={"1 / I","2 / II","3 / III","4 / IV",Tr("AUTO","自动")};
    for(int i=0;i<5;i++){RECT r=TierRect(g,i);int known=i==4||tierKnown(id,i);char label[32];snprintf(label,sizeof label,"%s%s",tierNames[i],known?"":" ?");archiveButton(r,label,known&&(i==portraitTier||(i==4&&portraitTier<0)),known);}
    RECT row=TierRect(g,0);if(y<row.bottom+UIS(7))y=row.bottom+UIS(7);
    int bottom=g.panel.bottom-th-pad,buttonH=TextMediumLiteralHeight()+UIS(8);
    int imageSize=(right-x)*44/100;if(imageSize>(bottom-y-buttonH)*47/100)imageSize=(bottom-y-buttonH)*47/100;if(imageSize<12)return;
    RECT image={x,y,x+imageSize,y+imageSize};previewImage=image;BlendRectWin(image.left,image.top,image.right,image.bottom,0x0c151du,1);
    FrameRectWin(image.left,image.top,image.right,image.bottom,UI_EDGE,.9f,1);
    RECT inset={image.left+UIS(4),image.top+UIS(4),image.right-UIS(4),image.bottom-UIS(4)};
    SysArchivePreview *v=Sys256ArchivePreviewState();if(v->zoom<=0)v->zoom=1;
    if(t<0||!ArchivePreviewDraw(id,previewVariant,t,inset,v->yawDeg,v->zoom,v->animState,previewAge)){DrawEvolutionPortrait(id,previewVariant,t>=0?t:0,inset,seen&&t>=0);if(t>=0)DrawTextSmallLiteralWin(inset.left,inset.top,Tr("STATIC PREVIEW","静态预览"),UI_INK_DIM);}
    int sx=image.right+UIS(10),sy=image.top,sw=right-sx;
    if(modern&&d&&Sys256DossierRecorded(id)){
        snprintf(text,sizeof text,Tr("RESEARCH %d / 4","研究 %d / 4"),stage);sy=UiDossierText(text,sx,sy,sw,image.bottom,UI_ACCENT);
        snprintf(text,sizeof text,Tr("ENCOUNTERS %d / ESCAPES %d","遭遇 %d／脱离 %d"),d->effectiveEncounters,d->escapes);sy=UiDossierText(text,sx,sy,sw,image.bottom,UI_INK);
        snprintf(text,sizeof text,Tr("TRAINING %d (separate)","训练 %d（独立）"),Sys256TrainingEncounterCount(id));sy=UiDossierText(text,sx,sy,sw,image.bottom,UI_INK_DIM);
    }else if(seen)sy=UiDossierText(Tr("Historical record; tier and research not recorded.","历史记录；档位和研究进度未记录。"),sx,sy,sw,image.bottom,UI_INK_DIM);
    if(t>=0){snprintf(text,sizeof text,Tr("OBSERVED FORM %d / 4","已发现形态 %d / 4"),t+1);sy=UiDossierText(text,sx,sy,sw,image.bottom,ThreatTierColor(t));}
    if(stage>=2&&seen){snprintf(text,sizeof text,Tr("RULE RISK %d / 5","当前规则危险 %d / 5"),BestiaryDanger(id));UiDossierText(text,sx,sy,sw,image.bottom,0xdb997du);}
    int by=image.bottom+UIS(5),bw=(right-x)/8;
    char variantLabel[32];snprintf(variantLabel,sizeof variantLabel,"%s %c",Tr("FORM","形态"),'A'+previewVariant);
    const char *buttonNames[8]={Tr("IDLE","待机"),Tr("MOVE","移动"),Tr("WARNING","预警"),Tr("SPECIAL","特殊"),v->audioPlaying?Tr("STOP","停止"):Tr("LISTEN","试听"),variantLabel,Tr("TOOLS","工具"),Tr("RESET","复位")};
    for(int b=0;b<8;b++){RECT r={x+b*bw,by,x+(b+1)*bw-UIS(3),by+buttonH};previewButtons[b]=r;archiveButton(r,buttonNames[b],b<4&&v->animState==b,t>=0&&(b!=2||stage>=3)&&(b!=3||stage>=4)&&(b!=5||id==BST_ID_HUNTER)&&(b!=6||archiveRelatedTool(id)>=0));}
    y=by+buttonH+UIS(7);if(y>=bottom)return;
    char body[4096]={0};size_t used=0;
#define ADD_ARCHIVE(...) ArchiveAppend(body,sizeof body,&used,__VA_ARGS__)
    if(!active)ADD_ARCHIVE("%s",Tr("Legacy record; excluded from completion.","旧版记录，不计入全图鉴。"));
    else if(!seen)ADD_ARCHIVE("%s",Tr("Encounter this creature in a run to discover it. Each form is discovered separately.","在正式对局遭遇这类生物；每种威胁形态独立解锁。"));
    else{
        ADD_ARCHIVE("%s\n%s\n",Tr("BASIC ESCAPE","基础逃生"),Tr(basicEn[id],basicZh[id]));
        if(stage>=2){float hear=entry->getHear?entry->getHear():0;ADD_ARCHIVE("%s: %s",Tr("PRIMARY SENSE","主要感知"),Tr(entry->tagEn,entry->tagZh));if(hear>0)ADD_ARCHIVE(Tr(" / rule hearing %.1f cells","／当前规则听觉 %.1f 格"),(double)hear);ADD_ARCHIVE("\n");}
        if(stage>=3&&t>=0)ADD_ARCHIVE("%s\n%s\n",Tr("BEHAVIOR / WARNING","行为与预警"),EvolutionGuideText(id,t));
        else ADD_ARCHIVE("%s\n",Tr("Behavior unlocks after 3 effective encounters.","累计3次有效遭遇解锁行为和预警。"));
        if(stage>=3 && t>=0 && id==BST_ID_HUNTER)
            ADD_ARCHIVE("%s\n",Tr("A floor muffles running. Throw through the opening to make noise on another floor, then take the other stair.",
                                   "楼板会降低脚步声。从开口向另一层投石，再走另一座楼梯。"));
        if(stage>=3 && t>=0 && id==BST_ID_LIGHT)
            ADD_ARCHIVE("%s\n",Tr("The upper rail leaves a clear sight line. Switch off the light and retreat behind a wall before changing floors.",
                                   "楼上可以从开口看到灯光。先关灯退到墙后，再换层。"));
        if(stage>=4)ADD_ARCHIVE("%s\n%s\n",Tr("COUNTERMEASURE","完整反制"),Tr(entry->counterEn,entry->counterZh));
        else ADD_ARCHIVE("%s\n",Tr("Full countermeasures unlock after 5 effective encounters.","累计5次有效遭遇解锁完整反制。"));
        if(modern&&d&&d->counterMask){ADD_ARCHIVE("%s",Tr("DISCOVERED COUNTERS: ","已验证反制："));for(int m=0,first=1;m<16;m++)if(d->counterMask&(1u<<m)){ADD_ARCHIVE("%s%s",first?"":" / ",counterMethodName(m));first=0;}ADD_ARCHIVE("\n");}
    }
#undef ADD_ARCHIVE
    int footer=bottom-UIS(8),width=right-x,step=TextMediumLiteralHeight()+UIS(4);int needed=UiDossierMeasure(body,width),slots=(footer-y)/step;if(slots<1)slots=1;detailScrollMax=(needed+step-1)/step-slots;if(detailScrollMax<0)detailScrollMax=0;if(detailScroll>detailScrollMax)detailScroll=detailScrollMax;if(detailScroll<0)detailScroll=0;
    UiDossierScrolled(body,x,y,width,footer,UI_INK,detailScroll,NULL);
    if(detailScrollMax){for(int b=0;b<2;b++){RECT r=DetailButtonRect(g,b);archiveButton(r,b?"V":"^",0,b?detailScroll<detailScrollMax:detailScroll>0);}}
    snprintf(text,sizeof text,"%s",Tr("Drag: rotate / Wheel: zoom / 1-4 discovered forms / PgUp PgDn details","拖动旋转／滚轮缩放／1-4已发现形态／翻页键阅读详情"));{
        RECT foot={x,bottom,detailScrollMax?DetailButtonRect(g,0).left-4:right,g.panel.bottom-2};
        int sc=2;
        if(UiReadingHeight(text,foot.right-foot.left,sc)>foot.bottom-foot.top)sc=1;
        UiReadingAt(foot,text,UI_INK_DIM,sc);
    }
}

/* The scrolling text pass never touches gameplay state or the live room event timer. */
static int ArchiveDetailText(const char* text,int x,int y,int width,int top,int bottom,unsigned color,int draw){
    int height=TextMediumLiteralHeight(),step=height+UIS(4);
    if(!text || width<=0)return y;
    while(*text){
        char line[256];int used=0,fit=0;
        if(*text=='\n'){text++;y+=step;continue;}
        while(text[used] && text[used]!='\n' && used<240){
            unsigned char c=(unsigned char)text[used];int bytes=c<128?1:c<224?2:c<240?3:4;
            if(used+bytes>=250)break;
            int valid=1;for(int k=1;k<bytes;k++)if(!text[used+k] || ((unsigned char)text[used+k]&0xC0)!=0x80)valid=0;
            if(!valid)bytes=1;
            memcpy(line+used,text+used,(size_t)bytes);used+=bytes;line[used]=0;
            if(TextMediumLiteralWidth(line)>width)break;
            fit=used;
        }
        if(!fit)break;
        line[fit]=0;
        if(draw && y>=top && y+height<=bottom)DrawTextMediumLiteralWin(x,y,line,color);
        text+=fit;y+=step;if(*text=='\n')text++;
    }
    return y;
}
static int RoomGuideBody(int theme,int x,int y,int width,int top,int bottom,int draw){
    static const char* riskEn[7]={
        "Sound moves, not your body. Hunters can still see or touch you. Leave the well before they arrive.",
        "The exclusive chest pool has 40% loss, 20% break-even and 40% profit odds. Open all vault chests to recover the full rolled total. Leaving early forfeits unclaimed gold.",
        "Prepare your exit route first. The map reveal also sends a loud signal to nearby hunters.",
        "The left and right choices are exclusive. A full destination resource cannot accept another transfer.",
        "A selected target can become unsafe. Recheck the direction before starting the central device; no rotation is forced.",
        "The covenant lasts this run and cannot be undone. Cancel at the second console before starting the central device.",
        "The heart is silent while hunters are stopped. Its final scream attracts attention; plan your escape."
    };
    static const char* riskZh[7]={
        "转移的是声音，不是身体；怪物仍能看见或碰到你。请在怪物到达前离开井口。",
        "独立奖池四成亏损、两成回本、四成盈利。开完全部专属箱才能取齐回款；提前离层会放弃未取金币。保险丝箱不参与奖池。",
        "请先规划离开路线。地图情报伴随着强噪声，会吸引附近猎手。",
        "左右两种转换只能选择一种；目标资源已满时无法继续转换。",
        "预选目标可能失效。启动中央装置前确认目标方向，换位不会自动旋转镜头。",
        "契约持续本局且无法撤销；启动中央装置前可在另一侧控制台取消确认。",
        "静止期间心脏安静，结束时尖啸会吸引注意；请提前规划逃生路线。"
    };
    const char *risk=g_lang==LANG_ZH?riskZh[theme]:riskEn[theme];
    if(CanityRules256Active()){
        if(theme==HATCH_BOILER)risk=Tr("The blind listener follows the induced sound, but other creatures can still see or touch you. Leave before they arrive.","全盲的听声鬼追逐诱导声源，其他怪物仍可能看见或碰到你。请提前离开。");
        else if(theme==HATCH_STORAGE)risk=Tr("40% loss / 60% profit. Recover rewards from all exclusive vault chests; unclaimed gold is lost on leaving the floor. Fuse chests are excluded.","四成亏损、六成盈利。开完全部专属箱才能取齐回款；提前离层会放弃未取金币。保险丝箱不参与奖池。");
        else if(theme==HATCH_WARD)risk=Tr("Choose either side exchange or central emergency stabilization. A full destination resource cannot accept another transfer.","可选两侧转换之一或中央应急稳定。目标资源已满时无法继续转换。");
        else if(theme==HATCH_BRICK)risk=Tr("The fixed linked pad must be free when transit completes. An occupied destination refuses the transfer without consuming a use. Only two trips; 12-second cooldown.","固定双向空间门的落点必须空闲。落点被占时拒绝传送且不扣次数；共两次，每次冷却12秒。");
    }
    if(CanityRules256Active()){
        const char *routes[]={
            Tr("01 / 1F   Use the well to lead pursuit away from the exit.","01 / 1F   用诱导井把怪物引离出口。"),
            Tr("02 / 1F   Restore the three lines in any order. Vault crates are optional.","02 / 1F   三路可自由选择先后，密库可选。"),
            Tr("03 / 2F   Find the beacon above the opening. Return to 1F for the breaker.","03 / 2F   在开口上层找到灯塔，回 1F 接通配电箱。"),
            Tr("04 / 1F   Look down from 2F to plan your approach to the ward.","04 / 1F   从 2F 观察下层，选择前往病区的路线。"),
            Tr("05 / 1F   Both ends of the spatial gate are on this floor.","05 / 1F   空间门两端在同一层。"),
            Tr("06 / 1F   The covenant is optional. Restore one line per floor. Return to 1F.","06 / 1F   契约可选。每层接通一路，再回到 1F。"),
            Tr("07 / 2F   The phase beacon is disabled. Use the heart to cover your descent.","07 / 2F   相位信标不可用。启动心室后下楼。")};
        if((unsigned)theme<7)y=ArchiveDetailText(routes[theme],x,y,width,top,bottom,UI_ACCENT,draw)+UIS(4);
        if(theme==HATCH_POWER)y=ArchiveDetailText(Tr("08 / Classic   Choose one control on 2F. Power the breaker and leave on 3F.",
            "08 / 经典   在 2F 选择一项控制，接通配电箱，从 3F 离开。"),x,y,width,top,bottom,UI_INK,draw)+UIS(4);
    }
    y=ArchiveDetailText(Tr("EFFECT / COST","效果与代价"),x,y,width,top,bottom,UI_ACCENT,draw);
    y=ArchiveDetailText(RoomThemeGuideEffect(theme),x,y,width,top,bottom,UI_INK,draw)+UIS(6);
    y=ArchiveDetailText(Tr("PREPARE / ACTIVATE","准备与启动"),x,y,width,top,bottom,UI_ACCENT,draw);
    if(CanityRules256Active()&&theme==HATCH_BRICK){
        y=ArchiveDetailText(Tr("Calibrate the left spatial relay.","校准左侧空间门继电器。"),x,y,width,top,bottom,UI_INK,draw);
        y=ArchiveDetailText(Tr("Calibrate the right spatial relay.","校准右侧空间门继电器。"),x,y,width,top,bottom,UI_INK,draw);
    }else{
        y=ArchiveDetailText(RoomThemeGuideControl(theme,0),x,y,width,top,bottom,UI_INK,draw);
        y=ArchiveDetailText(RoomThemeGuideControl(theme,1),x,y,width,top,bottom,UI_INK,draw);
    }
    y=ArchiveDetailText(Tr("Then hold INTERACT at the special hatch. Controls never charge or grant supplies.",
                       "完成准备后，在特殊舱门长按交互。控制台本身不扣费，也不发放补给。"),x,y,width,top,bottom,UI_INK_DIM,draw)+UIS(6);
    y=ArchiveDetailText(Tr("RISK / COUNTERPLAY","风险与应对"),x,y,width,top,bottom,0x00DB997Du,draw);
    return ArchiveDetailText(risk,x,y,width,top,bottom,UI_INK,draw);
}
static void DrawRoomBlueprint(int theme,int variant,RECT box) {
    RoomTemplate layout;
    if(!RoomTemplateBuildCurrent(theme,variant,0,&layout))return;
    int w=box.right-box.left,h=box.bottom-box.top;
    if(w<layout.w || h<layout.h)return;
    int pad=UIS(5),th=TextHeightWin();
    if(pad<3)pad=3;
    /* Narrow cards display only the variant identifier instead of forcing
     * labels over the map. Both wide/compact cards still show the same tiles. */
    int panel=w/2>UIS(68) && h>=th+pad*2;
    int legend=panel && h>=2*th+pad*2;
    int plotLeft=panel?box.left+w/2:box.left;
    int cell=(box.right-plotLeft-2*pad)/layout.w;
    if((h-2*pad)/layout.h<cell)cell=(h-2*pad)/layout.h;
    if(cell<1)return;
    int left=plotLeft+(box.right-plotLeft-layout.w*cell)/2;
    int top=box.top+(h-layout.h*cell)/2;
    int right=left+layout.w*cell,bottom=top+layout.h*cell;
    const unsigned ink=0xAEC8D1u,rule=0x385D70u,grid=0x355366u,
                   paper=0x142B3Bu,floor=0x203E50u,pillar=0x749AABu;
    BlendRectWin(box.left,box.top,box.right,box.bottom,paper,1);
    FrameRectWin(box.left,box.top,box.right,box.bottom,rule,1,1);
    BlendRectWin(left,top,right,bottom,floor,1);
    if(cell>=3) {
        for(int x=1;x<layout.w;x++)BlendRectWin(left+x*cell,top,left+x*cell+1,bottom,grid,1);
        for(int y=1;y<layout.h;y++)BlendRectWin(left,top+y*cell,right,top+y*cell+1,grid,1);
    }
    for(int y=0;y<layout.h;y++)for(int x=0;x<layout.w;x++){
        if(layout.tiles[y][x]!=ROOM_TILE_PILLAR)continue;
        int xx=left+x*cell,yy=top+y*cell;
        int seam=cell>=4?1:0;
        BlendRectWin(xx+seam,yy+seam,xx+cell,yy+cell,pillar,1);
        if(cell>=8) {
            BlendRectWin(xx+2,yy+2,xx+cell-1,yy+3,ink,1);
            BlendRectWin(xx+cell-2,yy+3,xx+cell-1,yy+cell-1,rule,1);
        }
    }
    FrameRectWin(left-1,top-1,right+1,bottom+1,rule,1,1);
    if(panel) {
        int x=box.left+pad*2,y=box.top+(h-(legend?2*th:th))/2;
        char title[48];
        snprintf(title,sizeof title,"%s %c",Tr("PLAN","布局"),'A'+variant);
        DrawTextWin(x,y,title,ink);
        if(legend) {
            y+=th;
            int marker=th/2;
            if(marker<3)marker=3;
            BlendRectWin(x,y+th/4,x+marker,y+th/4+marker,pillar,1);
            DrawTextWin(x+marker+pad,y,Tr("PILLAR","柱"),ink);
        }
    }
}
static void DrawDetailButtons(MenuGeo g) {
    for(int down=0;down<2;down++){
        RECT button=DetailButtonRect(g,down);
        int enabled=down?detailScroll<detailScrollMax:detailScroll>0;
        BlendRectWin(button.left,button.top,button.right,button.bottom,enabled?UI_BG_SEL:UI_BG_PANEL,.98f);
        FrameRectWin(button.left,button.top,button.right,button.bottom,UI_EDGE_HOT,.9f,1);
        const char* label=down?Tr("DOWN","下翻"):Tr("UP","上翻");
        DrawTextCenterWin((button.left+button.right)/2,button.top+UIS(3),label,enabled?UI_ACCENT:UI_INK_DIM);
    }
}
static void DrawRoomArchive(MenuGeo g){
    int th=TextHeightWin(),pad=UIS(16),split=g.panel.left+(g.panel.right-g.panel.left)*32/100;
    int x=split+pad,right=g.panel.right-pad,bottom=g.panel.bottom-th-UIS(24);
    UiPanel9(g.panel.left,g.panel.top,g.panel.right,g.panel.bottom,1);
    DrawTextWin(g.panel.left+pad,g.titleY,Tr("CONTAINMENT ARCHIVE","收容档案"),UI_ACCENT);
    const char* count=Tr("7 ROOM ARCHETYPES","七种主题房间");
    DrawTextWin(right-TextWidthWin(count),g.titleY,count,UI_INFO);
    BlendRectWin(split,g.firstY-UIS(8),split+1,g.panel.bottom-pad,UI_EDGE_HOT,.9f);
    for(int id=g.scrollOffset;id<g.count && id<g.scrollOffset+g.maxVisibleRows;id++){
        RECT row=RowRect(g,id);char text[96];
        if(id==roomSelection)BlendRectWin(row.left,row.top,row.right,row.bottom,UI_BG_SEL,.96f);
        if(id==ROOM_ARCHETYPE_COUNT)snprintf(text,sizeof(text),"< %s",Tr("BACK","返回"));
        else snprintf(text,sizeof(text),"%02d %s",id+1,RoomThemeName(id,g_lang==LANG_ZH));
        ClampRowText(text,row.right-row.left-UIS(10));
        DrawTextWin(row.left+UIS(5),row.top+(row.bottom-row.top-th)/2,text,id==roomSelection?UI_ACCENT:UI_INK);
    }
    if(roomSelection>=ROOM_ARCHETYPE_COUNT){
        UiDossierText(Tr("Return to the main menu. Monster and room records are separate.","返回主菜单。怪物与主题房间各自独立分类。"),x,g.firstY,right-x,bottom,UI_INK);
        return;
    }
    int theme=roomSelection;
    int y=UiDossierText(RoomThemeName(theme,g_lang==LANG_ZH),x,g.firstY,right-x,bottom,UI_INK_TITLE);
    int imageHeight=(bottom-y)*32/100;
    if(imageHeight>(right-x)/2)imageHeight=(right-x)/2;
    int minimumBody=(TextMediumLiteralHeight()+UIS(4))*3;
    if(imageHeight>bottom-y-minimumBody-UIS(12))imageHeight=bottom-y-minimumBody-UIS(12);
    if(imageHeight>=24){
    RECT image={x,y+UIS(4),x+(right-x)*48/100,y+UIS(4)+imageHeight};
    BlendRectWin(image.left,image.top,image.right,image.bottom,0x00121F2Cu,1);
    RECT inset={image.left+UIS(4),image.top+UIS(4),image.right-UIS(4),image.bottom-UIS(4)};
    UiDossierPortrait(SPR_ROOM_V2_BASE+theme*3,inset,1);
    int bx=image.right+UIS(8),half=(image.bottom-image.top)/2;
    RECT a={bx,image.top,right,image.top+half-UIS(2)};
    RECT b={bx,image.top+half+UIS(2),right,image.bottom};
    DrawRoomBlueprint(theme,0,a);DrawRoomBlueprint(theme,1,b);
    y=image.bottom+UIS(8);
    }
    int step=TextMediumLiteralHeight()+UIS(4);
    int end=RoomGuideBody(theme,x,y,right-x,y,bottom,0);
    detailScrollMax=end>bottom?(end-bottom+step-1)/step:0;
    if(detailScroll>detailScrollMax)detailScroll=detailScrollMax;
    RoomGuideBody(theme,x,y-detailScroll*step,right-x,y,bottom,1);
    DrawDetailButtons(g);
    RECT firstButton=DetailButtonRect(g,0);
    char hint[96];snprintf(hint,sizeof(hint),"%s",Tr("PGUP / PGDN","上下翻页"));
    UiFitSettingLine((RECT){x,g.panel.bottom-th-UIS(6),firstButton.left-UIS(8),g.panel.bottom-3},hint,UI_INK_DIM,-1);
}
static int EventArchiveBody(const EventDef *event,int x,int y,int width,int top,int bottom,int draw) {
    char facts[128];
    snprintf(facts,sizeof facts,Tr("From floor %d   Clear score +%d","第 %d 层起出现   通过后 +%d 分"),
             event->unlock,event->score);
    y=ArchiveDetailText(facts,x,y,width,top,bottom,UI_INFO,draw)+UIS(9);
    y=ArchiveDetailText(Tr("WHAT CHANGES","事件效果"),x,y,width,top,bottom,event->color,draw);
    y=ArchiveDetailText(Tr(event->descEn,event->descZh),x,y,width,top,bottom,UI_INK,draw)+UIS(8);
    y=ArchiveDetailText(Tr("HOW TO RESPOND","应对方法"),x,y,width,top,bottom,event->color,draw);
    y=ArchiveDetailText(Tr(event->tipEn,event->tipZh),x,y,width,top,bottom,UI_INK,draw)+UIS(8);
    if(event->goldPct){
        snprintf(facts,sizeof facts,Tr("Eligible gold +%d%%, up to the floor limit.","指定来源的金币增加 %d%%，受本层上限限制。"),
                 event->goldPct);
        y=ArchiveDetailText(facts,x,y,width,top,bottom,UI_GOLD,draw);
    }
    return y;
}

static void DrawEventArchive(MenuGeo g) {
    int pad=UIS(10),split=ArchiveSplit(g),right=g.panel.right-pad;
    int x=split+UIS(16),bottom=g.panel.bottom-pad,y=g.firstY;
    int th=TextHeightWin();
    UiPanel9(g.panel.left,g.panel.top,g.panel.right,g.panel.bottom,1);
    DrawTextWin(g.panel.left+pad,g.titleY,Tr("CONTAINMENT ARCHIVE","收容档案"),UI_ACCENT);
    BlendRectWin(split,y-UIS(8),split+1,bottom,UI_EDGE_HOT,.9f);

    for(int i=g.scrollOffset;i<g.count && i<g.scrollOffset+g.maxVisibleRows;i++){
        RECT row=RowRect(g,i);
        const EventDef *event=EventDefinition(i);
        int selected=i==eventSelection;
        if(row.right>split-pad)row.right=split-pad;
        if(selected){
            BlendRectWin(row.left,row.top,row.right,row.bottom,UI_BG_SEL,.96f);
            BlendRectWin(row.left,row.top,row.left+UIS(3),row.bottom,UI_ACCENT,1);
        }
        int width=row.right-row.left-UIS(12);
        char label[96];
        if(event){
            snprintf(label,sizeof label,"%02d  %s",i+1,Tr(event->nameEn,event->nameZh));
            if(TextWidthWin(label)>width)
                snprintf(label,sizeof label,"%02d  %s",i+1,g_lang==LANG_ZH?event->shortZh:event->shortEn);
        }else snprintf(label,sizeof label,"< %s",Tr("BACK","返回"));
        ClampRowText(label,width);
        DrawTextWin(row.left+UIS(6),row.top+(row.bottom-row.top-th)/2,
                    label,selected?UI_ACCENT:UI_INK_DIM);
    }

    const EventDef *event=EventDefinition(eventSelection);
    if(!event)return;
    int width=right-x;
    int titleY=y;
    int titleEnd=UiDossierText(Tr(event->nameEn,event->nameZh),x,titleY,width,bottom,event->color);
    int top=titleEnd+pad;
    BlendRectWin(x,top-UIS(4),right,top-UIS(3),event->color,.55f);
    int step=TextMediumLiteralHeight()+UIS(4);
    int end=EventArchiveBody(event,x,top,width,top,bottom-pad,0);
    int limit=bottom-pad;
    if(end>limit)limit=DetailButtonRect(g,0).top-UIS(4);
    detailScrollMax=end>limit?(end-limit+step-1)/step:0;
    if(detailScroll>detailScrollMax)detailScroll=detailScrollMax;
    EventArchiveBody(event,x,top-detailScroll*step,width,top,limit,1);
    if(detailScrollMax)DrawDetailButtons(g);
}
static void DrawCatalogArchive(MenuGeo g) {
    int pad=UIS(10),split=ArchiveSplit(g),right=g.panel.right-pad;
    int x=split+UIS(16),bottom=g.panel.bottom-pad,y=g.firstY;
    int sel=UiArchiveSelection(), count=UiArchiveEntryCount();
    UiPanel9(g.panel.left,g.panel.top,g.panel.right,g.panel.bottom,1);
    DrawTextWin(g.panel.left+pad,g.titleY,Tr("CONTAINMENT ARCHIVE","收容档案"),UI_ACCENT);
    BlendRectWin(split,y-UIS(8),split+1,bottom,UI_EDGE_HOT,.9f);

    static const char *const supplyEn[6]={"Fuse Core","Battery Cell","Medical Kit","Run Gold","Bank Vault","Wrench Upgrade"};
    static const char *const supplyZh[6]={"保险丝","电池电芯","急救药箱","局内金币","威胁银行","扳手升级"};
    static const char *const supplyBodyEn[6]={
        "Required to restore the exit breaker. Ordinary floors guarantee at least one unlocked fuse.",
        "Restores flashlight power (+35). Also obtained via hand-crank or F3 emergency crank.",
        "Recovers +25 sanity during exploration; does not stack beyond role maximum.",
        "Collected in-run for shop, upgrades and risk multipliers. Settled on extraction or death refund.",
        "Permanent reserve. Choose carry-in tier before starting a run; higher tiers boost reward and threat.",
        "Four tiers (Lv0-Lv3, 100/220/400 gold) upgrading cooldowns, reach, knockback and visual hardware."
    };
    static const char *const supplyBodyZh[6]={
        "用于给配电箱通电开启撤离门。经典楼层保底至少 1 根在未上锁普通箱中。",
        "恢复手电电量（+35），也可通过手摇发电或 F3 应急手摇补充。",
        "探索中恢复 +25 理智，不超过当前角色上限。",
        "局内搜集并用于商店、局内强化与携金风险倍率，撤离或阵亡时按规则结算。",
        "永久储备金库。出发前自选携金档位，高档同步提升收益与威胁。",
        "四级扳手（Lv0-Lv3，100/220/400 金币），全面强化轻击、重击、精准反制与外观。"
    };
    static const char *const storyTitleEn[6]={
        "CH1: B-17 Switch Log","CH1: Repeated All-Clear","CH2: Uncut Witness Reel",
        "CH2: Four Voices Transcript","CH3: Final Evacuation Roster","CH3: Unnamed Survivor Note"
    };
    static const char *const storyTitleZh[6]={
        "第一章：B-17 切换记录","第一章：重复的解除警报","第二章：未剪辑证词原带",
        "第二章：第四人录音文字稿","第三章：最终疏散名册","第三章：无名幸存者记录"
    };

    for(int i=g.scrollOffset;i<g.count && i<g.scrollOffset+g.maxVisibleRows;i++){
        RECT row=RowRect(g,i);
        int selected=(i==sel);
        if(row.right>split-pad)row.right=split-pad;
        if(selected){
            BlendRectWin(row.left,row.top,row.right,row.bottom,UI_BG_SEL,.96f);
            BlendRectWin(row.left,row.top,row.left+UIS(3),row.bottom,UI_ACCENT,1);
        }
        char label[128];
        if(i>=count) snprintf(label,sizeof label,"< %s",Tr("BACK","返回"));
        else if(archiveTab==ARCHIVE_TOOLS) snprintf(label,sizeof label,"%02d  %s",i+1,InventoryName(i));
        else if(archiveTab==ARCHIVE_ROLES) snprintf(label,sizeof label,"%s",ProtocolRoleName(i));
        else if(archiveTab==ARCHIVE_SUPPLIES) snprintf(label,sizeof label,"%02d  %s",i+1,Tr(supplyEn[i],supplyZh[i]));
        else if(archiveTab==ARCHIVE_STORY) snprintf(label,sizeof label,"%02d  %s",i+1,Tr(storyTitleEn[i],storyTitleZh[i]));
        else snprintf(label,sizeof label,"%02d  %s",i+1,!g_achievements[i].unlocked&&kAchDefs[i].hidden?"???":Tr(kAchDefs[i].nameEn,kAchDefs[i].nameZh));
        int available=row.right-row.left-UIS(12);
        int lineH=UiDossierMeasure(label,available);
        UiDossierText(label,row.left+UIS(6),row.top+(row.bottom-row.top-lineH)/2,available,row.bottom,
            selected?UI_INK_TITLE:UI_INK_DIM);
    }
    if(sel<0 || sel>=count) return;
    char body[1536]; body[0]=0;
    const char *title="";
    if(archiveTab==ARCHIVE_TOOLS){
        static const char *en[]={
            "Cast into a side corridor. Leave the lit area before a light hunter arrives.",
            "Aim for a pipe beyond a junction. Move off the line of the echo.",
            "Break sight at a bend. Your footsteps still carry through the smoke.",
            "Cover a narrow approach, then retreat before the pursuer reaches you.",
            "Scan a blind corner before stepping out. Look for webs and false crates.",
            "Set the doll away from your escape route. Leave before it is exposed.",
            "Place a return point first. Start the jump before the hunter closes in."};
        static const char *zh[]={
            "投向岔路深处。光会引来追光鬼，别站在亮处等它。",
            "瞄准拐角另一侧的金属管。回声响起后，从侧路离开。",
            "在转角断开视线。烟能挡住目光，挡不住脚步声。",
            "把黏胶铺在狭窄入口，趁追击者减速时拉开距离。",
            "过盲角前先扫描，留意蛛网和伪装成宝箱的东西。",
            "让人偶在撤退路线以外发声。趁它还没被识破，尽快转移。",
            "先布置返回点，预留启动时间。等怪物贴身再用，可能已经太晚。"};
        const ToolDef *def=sel>=7?ToolDefinition(sel-7):NULL;
        title=InventoryName(sel);
        char quote[96];
        if(sel==6)snprintf(quote,sizeof quote,"%s",Tr("5-15% OF RUN GOLD","按楼层收取随身金币的 5%-15%"));
        else snprintf(quote,sizeof quote,Tr("BASE %d G","基础价 %d 金币"),def?def->price:Tact256ToolPrice(sel));
        snprintf(body,sizeof body,"%s   /   %s\n\n%s\n",Tact256ToolRoleShort(sel),quote,
                 def?Tr(def->detailEn,def->detailZh):Tr(en[sel],zh[sel]));
        static const int rating[]={TACT_RATE_PRIMARY,TACT_RATE_ASSIST,TACT_RATE_RISK};
        static const char *re[]={"BEST AGAINST","SUPPORT","CAUTION"};
        static const char *rz[]={"主要反制","辅助牵制","容易惊动"};
        for(int r=0;r<3;r++){
            int listed=0,unknown=0;
            for(int m=0;m<7;m++){
                if((int)Tact256MatrixRating(sel,m)!=rating[r])continue;
                if(!BestiaryIsSeen(m)){unknown++;continue;}
                size_t l=strlen(body);
                snprintf(body+l,sizeof body-l,"%s%s%s",listed?"":"\n",listed?"":Tr(re[r],rz[r]),
                         listed?"  /  ":"    ");
                l=strlen(body);
                snprintf(body+l,sizeof body-l,"%s",Tr(bestiary[m].nameEn,bestiary[m].nameZh));
                listed++;
            }
            if(unknown){
                size_t l=strlen(body);
                snprintf(body+l,sizeof body-l,"%s%s  +%d %s",listed?"":"\n",listed?"":Tr(re[r],rz[r]),
                         unknown,Tr("UNIDENTIFIED","未识别"));
            }
        }
    }else if(archiveTab==ARCHIVE_ROLES){
        title=ProtocolRoleName(sel);
        snprintf(body,sizeof body,Tr("BASE STATS: SAN %d / BAT %d / STA %d\nABILITY: %s\n\n%s",
                                     "基础三围：理智 %d / 电量 %d / 体力 %d\n主动能力：%s\n\n%s"),
                 ProtocolRoleBase(sel,0),ProtocolRoleBase(sel,1),ProtocolRoleBase(sel,2),
                 ProtocolAbilityName(sel),ProtocolRoleAbility(sel));
    }else if(archiveTab==ARCHIVE_SUPPLIES){
        title=Tr(supplyEn[sel],supplyZh[sel]);
        snprintf(body,sizeof body,"%s",Tr(supplyBodyEn[sel],supplyBodyZh[sel]));
    }else if(archiveTab==ARCHIVE_STORY){
        title=Tr(storyTitleEn[sel],storyTitleZh[sel]);
        int unlocked=(protocolProfile.endings&PROTOCOL_STORY_COMPLETE)!=0 || protocolRun.story>=(sel/2+1);
        if(!unlocked) snprintf(body,sizeof body,"%s",Tr("Play B-17 Story Protocol to uncover this evidence record.","游玩 B-17《失序协议》以解锁此物证与录音记录。"));
        else if(sel==5) snprintf(body,sizeof body,"%s",Sys256StoryEndingRoster());
        else snprintf(body,sizeof body,"%s",Sys256StoryKeyDialogue(sel/2+1));
    }else{
        int hidden=kAchDefs[sel].hidden && !g_achievements[sel].unlocked;
        title=hidden?"???":Tr(kAchDefs[sel].nameEn,kAchDefs[sel].nameZh);
        const char *description=hidden?Tr("HIDDEN CHALLENGE","隐藏挑战"):Tr(kAchDefs[sel].descEn,kAchDefs[sel].descZh);
        snprintf(body,sizeof body,Tr("STATUS: %s\nPROGRESS: %d / %d\nREWARD: +%d GOLD\n\n%s",
                                     "状态：%s\n进度：%d / %d\n奖励：+%d 金币\n\n%s"),
                 g_achievements[sel].unlocked?Tr("UNLOCKED","已解锁"):Tr("LOCKED","未解锁"),
                 g_achievements[sel].progress,g_achievements[sel].target,kAchDefs[sel].reward,description);

    }
    if(archiveTab==ARCHIVE_ROLES && sel>=0 && sel<4){
        int width=(right-x)*40/100,foot=bottom-UiRoleHeight(UI_FONT_BODY)-UIS(9);
        if(foot>y+UIS(48)&&width>UIS(48)){
            SysArchivePreview *v=Sys256ArchivePreviewState();
            previewImage=(RECT){x,y,x+width,foot};
            BlendRectWin(x,y,x+width,foot,0x10181d,1);
            FrameRectWin(x,y,x+width,foot,UI_EDGE,.9f,1);
            for(int k=1;k<10;k++){
                int a=y+(foot-y)*k/10;
                BlendRectWin(x+2,a,x+width-2,a+1,UI_EDGE,.24f);
            }
            OperatorPreview7(sel,previewImage,v->yawDeg-22.f,v->zoom>0?v->zoom:1.f,0,previewAge);
            UiFitSettingLine((RECT){x,foot,x+width,bottom},Tr("Drag to rotate","拖动旋转"),UI_INK_DIM,0);
            x+=width+UIS(12);
        }
    }
    int icon=archiveTab==ARCHIVE_TOOLS?UIS(44):0;
    int inset=icon?icon+UIS(12):0;
    if(icon)EquipStamp(sel,x,y,icon,1);
    int ty=UiDossierText(title,x+inset,y,right-x-inset,bottom,UI_INK_TITLE);
    if(ty<y+icon)ty=y+icon;
    ty+=UIS(9);
    BlendRectWin(x,ty,right,ty+1,UI_EDGE_HOT,.75f);
    ty+=UIS(12);
    int step=TextMediumLiteralHeight()+UIS(4),end=ty+UiDossierMeasure(body,right-x);
    if(end>bottom)bottom=DetailButtonRect(g,0).top-UIS(4);
    detailScrollMax=end>bottom?(end-bottom+step-1)/step:0;
    if(detailScroll>detailScrollMax)detailScroll=detailScrollMax;
    UiDossierScrolled(body,x,ty,right-x,bottom,UI_INK,detailScroll,NULL);
    if(detailScrollMax)DrawDetailButtons(g);
}
void UiDrawArchivePage(MenuGeo g){
    g=UiArchiveGeometry(); /* Hit testing and drawing use the same geometry. */
    if(archiveTab==ARCHIVE_ROOMS)DrawRoomArchive(g);
    else if(archiveTab==ARCHIVE_EVENTS)DrawEventArchive(g);
    else if(archiveTab==ARCHIVE_MONSTERS)DrawMonsterArchive(g);
    else DrawCatalogArchive(g);
    for(int tab=0;tab<ARCHIVE_TAB_COUNT;tab++){
        RECT r=UiArchiveTabRect(g,tab);
        if(UiFieldCombine())UiFieldPlate(r.left,r.top,r.right,r.bottom,tab==archiveTab);
        else {BlendRectWin(r.left,r.top,r.right,r.bottom,tab==archiveTab?UI_BG_SEL:UI_BG_PANEL,1);
            FrameRectWin(r.left,r.top,r.right,r.bottom,UI_EDGE_HOT,.95f,1);}
        char label[96];snprintf(label,sizeof(label),"%s",Sys256ArchiveTabName(tab));
        if(tab==archiveTab)BlendRectWin(r.left,r.bottom-UIS(2),r.right,r.bottom,UI_ACCENT,1);
        UiFontRole role=UiRoleWidth(label,UI_FONT_HEADING)<=r.right-r.left-UIS(8)?UI_FONT_HEADING:UI_FONT_BODY;
        int w=UiRoleWidth(label,role),h=UiRoleHeight(role);
        if(w>r.right-r.left-UIS(6)){role=UI_FONT_META;w=UiRoleWidth(label,role);h=UiRoleHeight(role);}
        if(w<=r.right-r.left-UIS(4))UiRoleText((r.left+r.right-w)/2,(r.top+r.bottom-h)/2,label,
            tab==archiveTab?UI_INK_TITLE:UI_INK_DIM,role);
        else UiFitReadingBlock((RECT){r.left+3,r.top+1,r.right-3,r.bottom-UIS(2)},label,UI_INK_DIM);
    }
}

const char* UiArchiveEntryLabel(int i) {
    static char label[192];
    if (i < 0 || i >= UiArchiveEntryCount()) return Tr("Back","返回");
    if (archiveTab == ARCHIVE_ROOMS) return RoomThemeName(i,g_lang==LANG_ZH);
    if (archiveTab == ARCHIVE_EVENTS) {
        const EventDef *event=EventDefinition(i);
        return event ? Tr(event->nameEn,event->nameZh) : "";
    }
    if (archiveTab != ARCHIVE_MONSTERS)
        snprintf(label,sizeof label,"%s #%02d",Sys256ArchiveTabName(archiveTab),i+1);
    else if (!dossierKnown(i)) return Tr("???   [LOCKED]","???   [未解锁]");
    else snprintf(label,sizeof label,"%s  [%s]",Tr(bestiary[i].nameEn,bestiary[i].nameZh),
                  Tr(bestiary[i].tagEn,bestiary[i].tagZh));
    return label;
}
