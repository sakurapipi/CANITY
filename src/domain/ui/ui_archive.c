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
static int archiveTab=ARCHIVE_MONSTERS,roomSelection=0,eventSelection=0;
static int extraTabSelection[ARCHIVE_TAB_COUNT]={0};
static int detailScroll=0,detailScrollMax=0;
static int portraitTier=-1;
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
void UiArchiveSelect(int entry){
    if(entry<0 || entry>UiArchiveEntryCount())return;
    if(archiveTab==ARCHIVE_ROOMS){if(roomSelection!=entry){detailScroll=detailScrollMax=0;}roomSelection=entry;}
    else if(archiveTab==ARCHIVE_EVENTS){
        if(eventSelection!=entry)detailScroll=detailScrollMax=0;
        eventSelection=entry;
    }
    else if(archiveTab==ARCHIVE_MONSTERS) bestiarySel=entry;
    else if(archiveTab>=0 && archiveTab<ARCHIVE_TAB_COUNT){
        if(extraTabSelection[archiveTab]!=entry)detailScroll=detailScrollMax=0;
        extraTabSelection[archiveTab]=entry;
    }
    uiDirty=1;
}
void UiArchiveSetTab(int tab){
    if(tab<ARCHIVE_MONSTERS || tab>=ARCHIVE_TAB_COUNT || tab==archiveTab)return;
    Sys256ArchivePreviewLeave();
    archiveTab=tab;detailScroll=detailScrollMax=0;menuScrollOffsets[STATE_BESTIARY]=0;uiDirty=1;
}
void UiArchiveOpen(void){
    portraitTier=-1;
    Sys256ArchivePreviewLeave();
    archiveTab=ARCHIVE_MONSTERS;bestiarySel=0;roomSelection=eventSelection=0;
    memset(extraTabSelection,0,sizeof extraTabSelection);
    detailScroll=detailScrollMax=0;
    menuScrollOffsets[STATE_BESTIARY]=0;uiDirty=1;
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
    if(archiveTab==ARCHIVE_MONSTERS)return;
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
    if(archiveTab==ARCHIVE_MONSTERS || UiArchiveSelection()>=UiArchiveEntryCount() || (archiveTab!=ARCHIVE_ROOMS && !detailScrollMax))return 0;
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
        if(text[fit] && text[fit]!='\n' && text[fit]!=' ') {
            for(int split=fit-1;split>0;split--) {
                if(text[split]==' '){fit=split;break;}
            }
        }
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
    if(portraitTier>=0)return portraitTier;
    return UiThemeTier();
}
static RECT TierRect(MenuGeo g,int i){int left=g.panel.left+(g.panel.right-g.panel.left)*32/100+UIS(16);int w=(g.panel.right-UIS(16)-left)/5;int y=g.firstY+TextMediumLiteralHeight()*2+UIS(16);return (RECT){left+i*w,y,left+(i+1)*w-UIS(3),y+TextMediumLiteralHeight()+UIS(8)};}
int UiArchiveTierKey(int key){if(currentState!=STATE_BESTIARY || archiveTab!=ARCHIVE_MONSTERS)return 0;if(key>='1' && key<='4')portraitTier=key-'1';else if(key=='0')portraitTier=-1;else return 0;uiDirty=1;return 1;}
int UiArchiveTierClick(int x,int y){if(currentState!=STATE_BESTIARY || archiveTab!=ARCHIVE_MONSTERS)return 0;MenuGeo g=UiArchiveGeometry();for(int i=0;i<5;i++){RECT r=TierRect(g,i);if(x>=r.left && x<r.right && y>=r.top && y<r.bottom){portraitTier=i<4?i:-1;uiDirty=1;return 1;}}return 0;}

static void DrawMonsterArchive(MenuGeo g) {
    int th = TextHeightWin(), pad = UIS(16);
    int split = g.panel.left + (g.panel.right-g.panel.left)*32/100;
    int x = split+pad, right = g.panel.right-pad;
    UiPanel9(g.panel.left,g.panel.top,g.panel.right,g.panel.bottom,0);
    DrawTextWin(g.panel.left+pad,g.titleY,Tr("CONTAINMENT ARCHIVE","收容档案"),UI_ACCENT);
    char text[160];
    snprintf(text,sizeof(text),Tr("ACTIVE %d / %d","现行 %d / %d"),BestiaryCountSeen(bestiarySeen),BestiaryActiveCount());
    DrawTextWin(right-TextWidthWin(text),g.titleY,text,UI_ACCENT);
    BlendRectWin(split,g.firstY-UIS(8),split+1,g.panel.bottom-pad,UI_EDGE,.9f);
    for (int id=g.scrollOffset; id<=BESTIARY_COUNT && id<g.scrollOffset+g.maxVisibleRows; id++) {
        RECT row = RowRect(g,id);
        int selected = bestiarySel == id;
        if (selected) BlendRectWin(row.left,row.top,row.right,row.bottom,UI_BG_SEL,.95f);
        if (id == BESTIARY_COUNT) snprintf(text,sizeof(text),"< %s",Tr("BACK","返回"));
        else if (!BestiaryIsActive(id)) snprintf(text,sizeof(text),"%02d  %s",id+1,Tr("ARCHIVED","旧版记录"));
        else snprintf(text,sizeof(text),"%02d  %s",id+1,BestiaryIsSeen(id) ? Tr(bestiary[id].nameEn,bestiary[id].nameZh) : "???");
        ClampRowText(text,row.right-row.left-UIS(12));
        DrawTextWin(row.left+UIS(6),row.top+(row.bottom-row.top-th)/2,text,selected?UI_ACCENT:UI_INK_DIM);
    }
    int id = bestiarySel;
    if (id < 0 || id >= BESTIARY_COUNT) {
        UiDossierText(Tr("Return to the main menu. Your archive is kept.","返回主菜单。已发现的档案会保留。"),x,g.firstY,right-x,g.panel.bottom-pad,UI_INK_DIM);
        return;
    }
    const BestiaryEntry* entry = &bestiary[id];
    int seen = BestiaryIsSeen(id), stage = BestiaryStage(id), active = BestiaryIsActive(id);
    char heading[160];
    if (seen) {
        if (CanityRules256Active())
            snprintf(heading, sizeof heading, "%s · %s", Sys256DossierCode(id),
                     (id==BST_ID_HUNTER)?Tr("SOUND HUNTERS / THREE FORMS","听声鬼 / 三种形态"):Tr(entry->nameEn,entry->nameZh));
        else
            snprintf(heading, sizeof heading, "%s",
                     (id==BST_ID_HUNTER)?Tr("SOUND HUNTERS / THREE FORMS","听声鬼 / 三种形态"):Tr(entry->nameEn,entry->nameZh));
    } else {
        snprintf(heading, sizeof heading, "%s", Tr("UNIDENTIFIED","未知生物"));
    }
    int y = UiDossierText(heading,x,g.firstY,right-x,g.panel.bottom-pad,UI_INK_TITLE);
    snprintf(text,sizeof(text),"%s / %s",active ? Tr("ACTIVE","现行") : Tr("ARCHIVED","旧版记录"),seen?Tr(entry->tagEn,entry->tagZh):"???");
    y = UiDossierText(text,x,y,right-x,g.panel.bottom-pad,UI_INK_DIM);
    int threatTier=DisplayTier();
    const char* tierNames[5]={"1 / I","2 / II","3 / III","4 / IV",Tr("AUTO","自动")};
    for(int t=0;t<5;t++){RECT r=TierRect(g,t);UiPanel(r.left,r.top,r.right,r.bottom,(t==portraitTier || (t==4 && portraitTier<0))?UI_PANEL_HOT:UI_PANEL_NORMAL);DrawTextSmallLiteralWin(r.left+UIS(5),r.top+UIS(4),tierNames[t],t<4?ThreatTierColor(t):UI_INK);}
    RECT tierRow=TierRect(g,0);if(y<tierRow.bottom+UIS(7))y=tierRow.bottom+UIS(7);
    int bottom = g.panel.bottom-th-pad;
    int imageSize = (right-x)*46/100;
    if (imageSize > (bottom-y)*42/100) imageSize = (bottom-y)*42/100;
    if (imageSize < 12) return;
    RECT image = {x,y+UIS(6),x+imageSize,y+UIS(6)+imageSize};
    BlendRectWin(image.left,image.top,image.right,image.bottom,UiFieldCombine()?UI_BG_PANEL:UI_BG_ROW,1.0f);
    if(UiFieldCombine()) {
        int dx=(image.right-image.left)/6,dy=(image.bottom-image.top)/6;
        if(dx>1 && dy>1)for(int i=1;i<6;i++){
            int gx=image.left+i*dx,gy=image.top+i*dy;
            BlendRectWin(gx,image.top,gx+1,image.bottom,UI_FIELD_EDGE,.25f);
            BlendRectWin(image.left,gy,image.right,gy+1,UI_FIELD_EDGE,.25f);
        }
    }
    FrameRectWin(image.left,image.top,image.right,image.bottom,UI_EDGE,.9f,1);
    RECT inset = {image.left+UIS(5),image.top+UIS(5),image.right-UIS(5),image.bottom-UIS(5)};
    /* Never draw an undiscovered identifier-specific mesh, even as a silhouette. */
    if(!seen) {
        DrawEvolutionPortrait(id,0,threatTier,inset,0);
    } else if(id==BST_ID_HUNTER) {
        int width=(inset.right-inset.left)/3;
        for(int variant=0;variant<3;variant++) {
            RECT portrait={inset.left+variant*width,inset.top,inset.left+(variant+1)*width,inset.bottom};
            DrawEvolutionPortrait(BST_ID_HUNTER,variant,threatTier,portrait,seen);
        }
    } else DrawEvolutionPortrait(id,0,threatTier,inset,seen);
    int sx = image.right+UIS(10), sy = image.top, sw = right-sx;
    snprintf(text,sizeof(text),Tr("RESEARCH %d / 3","认知 %d / 3"),stage);
    sy = UiDossierText(text,sx,sy,sw,image.bottom,UI_ACCENT);
    snprintf(text,sizeof(text),Tr("PREVIEW ONLY: %s","仅预览：%s"),ThreatTierLabel(threatTier));
    sy=UiDossierText(text,sx,sy,sw,image.bottom,ThreatTierColor(threatTier));
    if (seen) {
        snprintf(text,sizeof(text),Tr("RISK %d / 5","危险 %d / 5"),BestiaryDanger(id));
        sy = UiDossierText(text,sx,sy,sw,image.bottom,0x00DB997Du);
        snprintf(text,sizeof(text),Tr("ESCAPES %d","逃脱 %d"),bestiaryEscapes[id]);
        sy = UiDossierText(text,sx,sy,sw,image.bottom,0x0095B5BCu);
        snprintf(text,sizeof(text),Tr("CAUGHT %d","被抓 %d"),bestiaryCaught[id]);
        sy = UiDossierText(text,sx,sy,sw,image.bottom,0x0095B5BCu);
    }
    y = image.bottom+UIS(10);
    if (!active) {
        UiDossierText(Tr("Legacy record. This creature no longer spawns and is excluded from completion.","历史记录：当前版本不生成，不计入现行全图鉴。"),x,y,right-x,bottom,UI_INK_DIM);
    } else if (!seen) {
        UiDossierText(Tr("Encounter this creature in a run to identify its portrait and behavior.","在局内遭遇后，解锁肖像与身份。研究逐层积累，逃脱能加速揭示。"),x,y,right-x,bottom,UI_INK_DIM);
    } else {
        int half = y + (bottom-y)/2;
        y = UiDossierText(Tr("BEHAVIOR","行为"),x,y,right-x,half,UI_ACCENT);
        UiDossierText(EvolutionGuideText(id,threatTier),x,y,right-x,half,0x00B6C7D1u);
        y = UiDossierText(Tr("COUNTERMEASURE","对策"),x,half+UIS(4),right-x,bottom,UI_ACCENT);
        UiDossierText(stage>=BST_COUNTER?Tr(entry->counterEn,entry->counterZh):Tr("Study across 5 floors or escape three times.","累计遭遇五层，或逃脱三次后揭示。"),x,y,right-x,bottom,0x00B6C7D1u);
    }
    char hint[128];snprintf(hint,sizeof(hint),"%s",Tr("1-4: FORM / 0: LIVE / LEFT-RIGHT: CATEGORY","一至四键预览形态，零键跟随当前档；左右分类"));
    UiTrimSmallText(hint,right-x);DrawTextSmallWin(x,bottom,hint,0x006E8497u);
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
    y=ArchiveDetailText(Tr("EFFECT / COST","效果与代价"),x,y,width,top,bottom,UI_ACCENT,draw);
    y=ArchiveDetailText(RoomThemeGuideEffect(theme),x,y,width,top,bottom,UI_INK,draw)+UIS(6);
    y=ArchiveDetailText(Tr("PREPARE / ACTIVATE","准备与启动"),x,y,width,top,bottom,UI_ACCENT,draw);
    y=ArchiveDetailText(RoomThemeGuideControl(theme,0),x,y,width,top,bottom,UI_INK,draw);
    y=ArchiveDetailText(RoomThemeGuideControl(theme,1),x,y,width,top,bottom,UI_INK,draw);
    y=ArchiveDetailText(Tr("Then hold INTERACT at the special hatch. Controls never charge or grant supplies.",
                       "完成准备后，在特殊舱门长按交互。控制台本身不扣费，也不发放补给。"),x,y,width,top,bottom,UI_INK_DIM,draw)+UIS(6);
    y=ArchiveDetailText(Tr("RISK / COUNTERPLAY","风险与应对"),x,y,width,top,bottom,0x00DB997Du,draw);
    return ArchiveDetailText(g_lang==LANG_ZH?riskZh[theme]:riskEn[theme],x,y,width,top,bottom,UI_INK,draw);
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
    UiTrimSmallText(hint,firstButton.left-x-UIS(8));
    if(firstButton.left-x>UIS(24))DrawTextSmallWin(x,g.panel.bottom-th-UIS(6),hint,UI_INK_DIM);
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
    int x=split+UIS(16),bottom=g.panel.bottom-pad,y=g.firstY,th=TextHeightWin();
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
        else if(archiveTab==ARCHIVE_ROLES) snprintf(label,sizeof label,"%02d  %s",i+1,ProtocolRoleName(i));
        else if(archiveTab==ARCHIVE_SUPPLIES) snprintf(label,sizeof label,"%02d  %s",i+1,Tr(supplyEn[i],supplyZh[i]));
        else if(archiveTab==ARCHIVE_STORY) snprintf(label,sizeof label,"%02d  %s",i+1,Tr(storyTitleEn[i],storyTitleZh[i]));
        else snprintf(label,sizeof label,"%02d  %s",i+1,g_achievements[i].unlocked?g_achievements[i].name:(kAchDefs[i].hidden?"???":g_achievements[i].name));
        ClampRowText(label,row.right-row.left-UIS(12));
        DrawTextWin(row.left+UIS(6),row.top+(row.bottom-row.top-th)/2,label,selected?UI_ACCENT:UI_INK_DIM);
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
        title=g_achievements[sel].unlocked?g_achievements[sel].name:(kAchDefs[sel].hidden?"???":g_achievements[sel].name);
        snprintf(body,sizeof body,Tr("STATUS: %s\nPROGRESS: %d / %d\nREWARD: +%d GOLD",
                                     "状态：%s\n进度：%d / %d\n奖励：+%d 金币"),
                 g_achievements[sel].unlocked?Tr("UNLOCKED","已解锁"):Tr("LOCKED","未解锁"),
                 g_achievements[sel].progress,g_achievements[sel].target,kAchDefs[sel].reward);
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
        UiTrimSmallText(label,r.right-r.left-UIS(6));
        int sh = (TextHeightWin() * 3) / 4;
        if (sh < 8) sh = 8;
        DrawTextSmallWin(r.left+UIS(3),r.top+(r.bottom-r.top-sh)/2,label,tab==archiveTab?UI_ACCENT:UI_INK_DIM);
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
    else if (!BestiaryIsSeen(i)) return Tr("???   [LOCKED]","???   [未解锁]");
    else snprintf(label,sizeof label,"%s  [%s]",Tr(bestiary[i].nameEn,bestiary[i].nameZh),
                  Tr(bestiary[i].tagEn,bestiary[i].tagZh));
    return label;
}
