#include "common.h"
#include "help_book.h"
#include "tactical_tools.h"
#include "ui_archive.h"
#include "world_api.h"
#include "skills.h"
#include "bench.h"
#include "ui.h"
#include "ui_theme.h"
#include "lang.h"
#include "present_api.h"
#include "loop_api.h"
#include "state.h"
#include "render.h"
#include "sprites.h"
#include "threat_tier.h"

/* Keep keyboard tab IDs stable; opening the book starts on the first route. */
static int category=1,selection=0;
static int detailOffset,detailMax;
static int pointerX=-1,pointerY=-1;
static char search[64];
typedef struct {
    const char *titleEn, *titleZh, *bodyEn, *bodyZh, *tipEn, *tipZh;
} HelpLesson;

static const HelpLesson controls[] = {
    {"Movement", "移动与观察", "Move and turn to check a route before sprinting. Sprint spends stamina and can give away your position.",
     "先观察路口，再决定是否冲刺。冲刺消耗体力，也更容易暴露位置。",
#ifdef CANITY_WEB
     "On touch screens, move with the left stick and look by dragging on the right.",
     "触屏操作时，左摇杆移动，拖动屏幕右侧转向。"},
#else
     "Move with your assigned keys and turn with the mouse.",
     "使用已绑定的方向键移动，用鼠标转向。"},
#endif
    {"Flashlight", "手电与充电", "Toggle your flashlight as needed. If you need to stay unseen, turn it off. Cranking restores power but makes noise.",
     "需要不被发现时把手电关掉。手摇可恢复电量，但会发出声音。",
     "Crank outside a hiding spot. While hidden, use rhythm calibration instead.", "在藏身点外手摇充电；藏好后可用节律校准。"},
    {"Interact", "交互与搜查", "Hold interact at a crate to search it. Locked crates open a puzzle. Use the same action at the powered breaker controls.",
     "靠近补给箱后按住交互键搜查。锁箱会打开解谜面板。带保险丝到配电箱前，用同一个键通电。",
     "Face the crate on the floor plan. A stone can break the lock, but enemies hear it.", "面向补给箱所在方向。投石可砸开锁，响声会引来怪物。"},
    {"Throw and hide", "投掷与藏身", "Select a tool, hold throw and release. Charging the stone makes it fly faster and flatter. On desktop atriums, aim up to throw through the opening. Tap interact to enter or leave cover.",
     "选中道具，按住投掷再松开。蓄力投石飞得更快、更平。桌面多层区可抬头穿过开口向楼上投掷。轻按交互进入或离开藏身点。",
     "Arm a decoy after placing it. Smoke blocks the flashlight beam in its cloud.", "诱饵玩偶放下后还需激活。进入烟团会失去手电照明。"},
    {"Map and shop", "地图与商店", "Open the map to check explored routes. Seal the station to use the workbench. Press Space in cover for rhythm calibration.",
     "打开地图查看已探索路线。在中转站封舱后使用改造台。藏身时按空格打开节律校准。",
     "Calibration: Q W E R. A single click previews a run skill; double-click buys it.", "校准使用 Q W E R。局内技能单击查看，双击购买。"},
};
static const HelpLesson fieldGuide[] = {
    {"First route", "开局路线", "Find cover and locate a return path before searching the floor. Keep one safe option between loot stops.",
     "先找到藏身点并记住退路，再依次搜查。搜下一处之前，确认身后还有安全路线。",
     "New Player Tutorial opens a guided course. Choose Free Practice for the arena.", "新手教程提供交互课程。选择自由训练可进入训练场。"},
    {"Read the threat", "识别威胁", "Watch the current threat color. Bank withdrawal and carried gold pressure can raise the next floor's tier.",
     "留意当前威胁颜色。银行取款和携带金币会影响下层威胁档位。",
     "Blue, violet, amber, blood red. Read discovered entries separately in the Codex.", "冷蓝、蓝紫、琥珀黄、血红。已发现的条目在图鉴单独查阅。"},
    {"Break pursuit", "甩掉追击", "Break line of sight at a corner before hiding. Keep shots and throws away from your escape route.",
     "绕过墙角断开视线后再藏身。不要把道具投到自己的退路上。",
     "Switch tools in the backpack. A thrown decoy must be armed before it calls.", "在背包切换工具。放下诱饵玩偶后还要激活，它才会发声。"},
    {"Power the exit", "接通出口", "Search for the required fuses. Power the breaker, then reach the lit exit.",
     "搜齐所需保险丝，再接通配电箱，最后走到点亮的出口。",
     "West open: shop, retreat or hide in the northeast booth. Lose pursuers before entering cover. Pull the west lever to seal.",
     "西门开放时可补给或折返，摆脱近身追兵后可躲进东北检修柜。拉下西门旁的压杆封舱。"},
    {"Bank and modes", "结算与模式", "After equalization, use the south counter. Hold interact at the west door to extract when available. Use the east lever to descend.",
     "均压清场后可在南侧充电或存金。允许撤离时面向西门长按交互，继续深入则拉东门压杆。",
     "Today's challenge only advances on today's Daily Run map.", "今日挑战只在当天的每日挑战地图推进。"},
    {"Stairs and sound","楼梯与声音",
     "Look up through an opening to throw a stone. Solid floors muffle running. The metal stairs are louder than the dark stairs.",
     "从开口抬头投石。楼板会降低跑步声。金属楼梯比暗色楼梯更响。",
     "Flat view uses marked stair doors. Both routes take time. Enemies keep moving while you climb.",
     "平面视角从标记的楼梯门通过。上下楼需要时间，怪物仍会行动。"},
    {"Wrist and map","腕表与地图",
     "Hold the wrist key for the target floor and distance. Tap twice for auto. Left and right on the full map show explored floors.",
     "长按抬腕键查看目标楼层和距离，双击回到自动。打开大地图后按左右查看已探索楼层。",
     "Gamepad: press left stick for the map, D-pad left/right to browse. Hold right stick for the wrist.",
     "手柄按下左摇杆打开地图，方向键左右换层。按住右摇杆查看腕表。"},
    {"Last ascent","最后上楼",
     "02/06: trace each cable. Release at 72-92%. Early pressure fades. Overload draws pursuit. After three latches, follow your wrist to the main.",
     "02、06 区沿三色电缆找分闸，06 每层一路。按住交互，在 72-92% 松开。过早会回落，过载会引怪。三路锁定后抬腕找总闸。",
     "Hold through warmup, release at 76-90%. Sprint + interact fits one fuse for less noise and 73-93%. In 08 power 2F, exit 3F. Bank every fifth endless exit.",
     "暖机后在 76-90% 松开。冲刺键加交互可装保险丝减噪，范围放宽至 73-93%。08 区二楼通电、三楼撤离。无尽模式每五关可结算。"},
    {"Optional service","可选巡检",
     "Read the map header. Amber corners mark the explored target. Use the named fixture and latch the listed relay in either order. You can always skip this job.",
     "打开地图查看巡检单，探索后用琥珀色角标标出目标。操作指定设施，如有分闸要求，两项可按任意顺序完成。跳过不影响撤离。",
     "Equalize for up to 10 battery and 5 base sanity once. On the last floor you get them immediately. Service eases surges, flood noise and whispers.",
     "封舱均压后补给一次，最多补电 10、基础理智 5，末层即时发放。完成后可减轻增压噪声、涉水冲刺声或低语影响。"},
    {"Remote service","远程巡检",
     "A stone can hit a chain, pipe or idle clock. A decoy can trigger a remote broadcast. Wait for the speaker to sound.",
     "石头可以敲响铁链、金属管或启动空闲的机械钟。诱饵能触发紧急广播，远端喇叭响起才算完成。",
     "A cabinet needs real work. A stone only makes noise. Push the cart yourself and finish the shelf shift before leaving.",
     "投石击中电柜只会制造噪声，需要亲手检修。矿车要亲手推到移动，撬动货架时要等它移开。"},
};

/* Survival techniques are equipment- and route-focused; the Codex
   alone can show encounters, identities, forms and specific counters. */
static const HelpLesson safety[]={
    {"Low profile","避免暴露",
     "Walk by default. Save stamina for a short sprint to a corner or cover.",
     "平时用走路，留下一段体力，在需要脱身时冲到墙角或掩体。",
     "Check the way back before you stop to search.",
     "停下搜查前，先看清回去的路。"},
    {"Use a decoy","使用诱饵",
     "Throw a decoy away from your route. After it lands, arm it before you leave.",
     "把诱饵投向远离退路的位置，等落地后激活，再沿退路离开。",
     "Use the Arm Placed Decoy binding to activate it. If you move on before it lands, it does not trigger on its own.",
     "使用激活诱饵绑定键；落地后不会自行启动。"},
    {"Reset in cover","藏身后整备",
     "Use cover to pause and plan your next move, not as a substitute for a clear escape route.",
     "藏好后先确定下一步，不能只靠藏身点。",
     "Open the map to review explored routes before moving on.",
     "打开地图，查看已经走过的路线，再继续行动。"}
};

static const char *tabEn[]={"CONTROLS","ROUTES","SKILLS","SURVIVAL","TOOLS"};
static const char *tabZh[]={"基础操作","探索手册","局外技能","求生技巧","局内工具"};

static int Count(void) {
    if (category==1) return (int)(sizeof fieldGuide/sizeof fieldGuide[0]);
    if (category==2) return SKILL_PLAYER_COUNT-!SkillIsPlayerFacing(SK_GHOST_FORM);
    if (category==3) return (int)(sizeof safety/sizeof safety[0]);
    if (category==4) return TOOL_COUNT+BENCH_COUNT+INRUN_COUNT;
    return (int)(sizeof controls/sizeof controls[0]);
}
static int PlayerId(int ordinal) {
    for (int id=0;id<SKILL_COUNT;id++)
        if (SkillIsPlayerFacing(id) && ordinal--==0) return id;
    return 25;
}

static const char *EntryTitle(int row) {
    if (category==2) return SkillDisplayName(PlayerId(row));
    if (category==4) {
        if (row<TOOL_COUNT) {
            return InventoryName(TOOL_FIRST_ITEM+row);
        }
        row-=TOOL_COUNT;
        return row<BENCH_COUNT?Tr(benchNodes[row].name,benchNodes[row].nameZh):
            Tr(inRunDefs[row-BENCH_COUNT].name,inRunDefs[row-BENCH_COUNT].nameZh);
    }
    const HelpLesson *lesson=category==3?safety+row:category==1?fieldGuide+row:controls+row;
    return Tr(lesson->titleEn,lesson->titleZh);
}

/* Layout and pointer targets share the logical canvas. Win32 converts
   absolute client pixels from the presented rectangle exactly once. */
typedef struct { int left,right,top,bottom,nav,tabs,tabH,rowY,rowH,rows,first,scale,note; RECT back,up,down; } HelpLayout;
static int Min(int a,int b){return a<b?a:b;}
static int Max(int a,int b){return a>b?a:b;}
static int S(int n){return Max(1,Min(n*winH/720,n*winW/1120));}
static int FontH(int scale){return (FONT_H*scale*winH+renderH-1)/renderH;}
static int Width(const char *s,int scale){return ((TextSmallLiteralWidth(s)-2)*scale*winW+renderW-1)/renderW;}
static int Inside(RECT r,int x,int y){return x>=r.left && x<r.right && y>=r.top && y<r.bottom;}
static HelpLayout Layout(void){
    HelpLayout l={0};
    l.scale=Min(4,Max(renderW>=600?2:1,(renderH+300)/360));
    l.note=Max(1,l.scale-1);
    l.left=S(22);l.right=winW-l.left;
    l.tabs=S(68);l.tabH=S(42);l.top=l.tabs+l.tabH+S(10);l.bottom=winH-S(57);
    l.nav=l.left+(l.right-l.left)*(winW<800?27:30)/100;
    l.rowY=l.top+Max(S(43),FontH(l.note)+S(16));
    l.rowH=Max(S(49),FontH(l.note)+S(15));
    l.rows=Max(1,(l.bottom-l.rowY-S(4))/l.rowH);
    l.first=Max(0,Min(Count()-l.rows,selection-l.rows/2));
    l.back=(RECT){l.right-Max(S(122),Width(Tr("ESC BACK","ESC 返回"),l.note)+S(12)),S(12),l.right,l.tabs-S(8)};
    l.down=(RECT){l.right-S(118),l.bottom+S(5),l.right,winH-S(7)};
    l.up=(RECT){l.down.left-S(126),l.down.top,l.down.left-S(8),l.down.bottom};
    return l;
}
static RECT TabRect(HelpLayout l,int i){
    int span=l.right-l.left;
    return (RECT){l.left+span*i/5,l.tabs,l.left+span*(i+1)/5-S(3),l.tabs+l.tabH};
}
static RECT EntryRect(HelpLayout l,int i){
    int y=l.rowY+i*l.rowH;
    return (RECT){l.left+S(6),y,l.nav-S(12),y+l.rowH-S(3)};
}
static RECT SearchRect(HelpLayout l){
    int y=l.top+S(9);
    return (RECT){l.nav+S(20),y,l.right-S(16),y+FontH(l.note)+S(9)};
}
static int Hover(RECT r){return Inside(r,pointerX,pointerY);}
void HelpBookMouseMove(int x,int y){
    if(pointerX!=x || pointerY!=y){pointerX=x;pointerY=y;uiDirty=1;}
}
static void ResetDetail(void){detailOffset=detailMax=0;}
void HelpBookOpen(void){
    prevState=currentState;currentState=STATE_HELP;
    category=1;selection=0;search[0]=0;ResetDetail();HelpBookMouseMove(-1,-1);
    ForceCursor(1);uiDirty=1;
}
int HelpBookEntryCount(void){return Count();}
const char *HelpBookEntryLabel(int row){return row>=0 && row<Count()?EntryTitle(row):"";}
int HelpBookSearching(void) { return category==2; }

void HelpBookClearSearch(void) {
    search[0]=0;
    selection=0;ResetDetail();
    uiDirty=1;
}

static void SyncSkillSearch(void) {
    if(!search[0]){selection=0;return;}
    int found=SkillFindByName(search);
    for(int i=0;i<SKILL_PLAYER_COUNT;i++)if(PlayerId(i)==found){selection=i;return;}
}

static void Scroll(int delta){
    detailOffset=Max(0,Min(detailMax,detailOffset+delta));uiDirty=1;
}
void HelpBookWheel(int direction,int x,int y){
    HelpLayout l=Layout();HelpBookMouseMove(x,y);
    if(!direction || x<l.left || x>=l.right || y<l.top || y>=l.bottom)return;
    if(x>=l.nav)Scroll(direction);
    else if(x<l.nav-S(7))HelpBookKey(direction>0?VK_DOWN:VK_UP);
}

void HelpBookKey(int key) {
    if(key==VK_PRIOR || key==VK_NEXT){Scroll(key==VK_NEXT?1:-1);return;}
    if(key!=VK_TAB && key!=VK_LEFT && key!=VK_RIGHT && key!=VK_UP && key!=VK_DOWN &&
       key!=VK_ESCAPE && !(key>='1' && key<='5') && !(category==2 && key==VK_BACK))return;
    ResetDetail();
    if(key>='1' && key<='5'){category=key-'1';selection=0;search[0]=0;}
    else if(key==VK_ESCAPE){HelpBookMouseMove(-1,-1);currentState=prevState==STATE_PAUSED?STATE_PAUSED:STATE_MAIN_MENU;uiDirty=1;return;}
    if(key==VK_TAB || key==VK_RIGHT || key==VK_LEFT) {
        category=(category+(key==VK_LEFT?4:1))%5;selection=0;search[0]=0;
    } else if(key==VK_UP || key==VK_DOWN)selection=(selection+Count()+(key==VK_UP?-1:1))%Count();
    else if(category==2 && key==VK_BACK) {size_t n=strlen(search);if(n){n--;while(n>0 && ((unsigned char)search[n]&0xC0)==0x80)n--;search[n]=0;SyncSkillSearch();}}
    uiDirty=1;
}
void HelpBookText(unsigned codepoint) {
    if(currentState!=STATE_HELP || category!=2 || codepoint<32 || (codepoint>='1' && codepoint<='5') || codepoint>0x10FFFF || (codepoint>=0xD800 && codepoint<=0xDFFF))return;
    if(codepoint>='a' && codepoint<='z')codepoint-=32;
    char text[4];int n=0;
    if(codepoint<128)text[n++]=(char)codepoint;
    else if(codepoint<2048){text[n++]=(char)(0xC0|(codepoint>>6));text[n++]=(char)(0x80|(codepoint&63));}
    else if(codepoint<65536){text[n++]=(char)(0xE0|(codepoint>>12));text[n++]=(char)(0x80|((codepoint>>6)&63));text[n++]=(char)(0x80|(codepoint&63));}
    else {text[n++]=(char)(0xF0|(codepoint>>18));text[n++]=(char)(0x80|((codepoint>>12)&63));text[n++]=(char)(0x80|((codepoint>>6)&63));text[n++]=(char)(0x80|(codepoint&63));}
    size_t used=strlen(search);if(used+n>=sizeof(search))return;
    memcpy(search+used,text,(size_t)n);search[used+n]=0;
    SyncSkillSearch();ResetDetail();
    uiDirty=1;
}
/* Each plate uses the same cached, transparent game sprite as the archive.
   The numbers denote reading order, not item slots or location on a map. */
typedef struct { int id; const char *en,*zh; } Plate;
static const Plate lessons[2][sizeof fieldGuide/sizeof fieldGuide[0]][3]={
 {
  {{SPR_PROP_TRASH,"Find cover","找藏身点"},{SPR_PROP_CRATE,"Loot stop","补给点"},{-1,0,0}},
  {{SPR_ITEM_FLARE,"Light source","光源"},{SPR_PROP_CONSOLE_PANEL,"Calibration","节律校准"},{-1,0,0}},
  {{SPR_PROP_CRATE,"Crate","箱子"},{SPR_PROP_CRATE_LOCKED,"Locked","锁箱"},{SPR_PROP_BREAKER,"Breaker","配电箱"}},
  {{SPR_ITEM_SLING,"Stone","投石"},{SPR_ITEM_DECOY,"Decoy","诱饵玩偶"},{SPR_PROP_TRASH,"Cover","藏身点"}},
  {{SPR_PROP_TRASH,"Hide","藏身"},{SPR_PROP_CONSOLE_PANEL,"Calibrate","校准"},{-1,0,0}}
 },{
  {{SPR_PROP_TRASH,"Cover","藏身点"},{SPR_PROP_CRATE,"Search","搜箱"},{SPR_PROP_BREAKER,"Power","通电"}},
  {{-1,0,0},{-1,0,0},{-1,0,0}},
  {{SPR_PROP_TRASH,"Break sight","绕开视线"},{SPR_ITEM_DECOY,"Distract","引开"},{SPR_PROP_CRATE,"Plan escape","计划退路"}},
  {{SPR_PROP_CRATE,"Search","搜箱"},{SPR_PROP_BREAKER_ON,"Power","通电"},{SPR_PROP_EXIT_OPEN,"Exit","出口"}},
  {{SPR_PROP_EXIT_OPEN,"Exit","出口"},{SPR_PROP_SAFE,"Bank","银行"},{-1,0,0}},
  {{SPR_ITEM_SLING,"Throw upward","向上投石"},{SPR_PROP_TRASH,"Break sight","离开视线"},{-1,0,0}},
  {{SPR_PROP_CRATE,"Check distance","确认距离"},{SPR_PROP_EXIT_OPEN,"Check floor","核对楼层"},{-1,0,0}},
  {{SPR_PROP_CRATE,"Find fuses","寻找保险丝"},{SPR_PROP_BREAKER_ON,"2F Power","二楼复电"},{SPR_PROP_EXIT_OPEN,"3F Exit","三楼撤离"}},
  {{SPR_PROP_CONSOLE_PANEL,"Service","巡检"},{SPR_PROP_BREAKER_ON,"Relay","分闸"},{SPR_PROP_SAFE,"Seal","封舱"}},
  {{SPR_ITEM_SLING,"Stone","投石"},{SPR_ITEM_DECOY,"Decoy","诱饵"},{SPR_PROP_CONSOLE_PANEL,"Speaker","广播"}}
 }};
static void Label(RECT r,const char *s,int scale,unsigned col,int align){
    const int w=r.right-r.left,h=r.bottom-r.top;
    if(w<=0 || h<=0 || !s)return;
    while(scale>1 && (Width(s,scale)>w || FontH(scale)>h))scale--;
    if(FontH(scale)>h)return;
    char trimmed[256];
    if(Width(s,scale)>w){
        snprintf(trimmed,sizeof trimmed,"%s",s);
        size_t n=strlen(trimmed);
        while(n){
            n--;while(n && ((unsigned char)trimmed[n]&0xc0)==0x80)n--;
            trimmed[n]=0;
            if(Width(trimmed,scale)+Width("..",scale)<=w && n+3<=sizeof trimmed){
                strcat(trimmed,"..");break;
            }
        }
        s=trimmed;
    }
    int x=align<0?r.left:align>0?r.right-Width(s,scale):r.left+(w-Width(s,scale))/2;
    UiDrawLiteralAtScale(x,r.top+(h-FontH(scale))/2,s,col,scale);
}
static int DrawPlates(HelpLayout l,int x,int y,int right,int h){
    Plate p[4];int count=0,tiers=category==1 && selection==1;
    if(tiers){
        static const char * const en[]={"I / Blue","II / Violet","III / Amber","IV / Red"};
        static const char * const zh[]={"I / 冷蓝","II / 蓝紫","III / 琥珀","IV / 血红"};
        for(int i=0;i<4;i++)p[count++]=(Plate){-1,en[i],zh[i]};
    }else if(category<2 && (unsigned)selection<sizeof lessons[0]/sizeof lessons[0][0]){
        for(int i=0;i<3 && lessons[category][selection][i].id>=0;i++)
            p[count++]=lessons[category][selection][i];
    }else if(category==3){
        static const Plate action[]={
            {SPR_PROP_TRASH,"Cover","藏身点"},
            {SPR_DECOY_FOLDED,"Decoy","诱饵玩偶"},
            {SPR_PROP_TRASH,"Cover","藏身点"}
        };
        p[count++]=action[selection];
    }else if(category==4 && selection<TOOL_COUNT){
        p[count++]=(Plate){SPR_TOOL_BASE+selection,ToolDefinition(selection)->en,ToolDefinition(selection)->zh};
    }
    if(!count)return y;
    for(int i=0;i<count;i++){
        int left=x+(right-x)*i/count,end=x+(right-x)*(i+1)/count-(i+1<count?S(7):0);
        RECT rc={left,y,end,y+h};
        BlendRectWin(left,y,end,rc.bottom,UI_BG_ROW,1);
        FrameRectWin(left,y,end,rc.bottom,UI_EDGE,.85f,1);
        int cap=Max(S(27),FontH(l.note)+S(4));
        RECT art={left+S(5),y+S(5),end-S(5),rc.bottom-cap-S(3)};
        if(tiers){
            int mw=Min((art.right-art.left)*2/3,S(85));
            for(int j=0;j<=i;j++){
                int a=(art.left+art.right-mw)/2+mw*j/4;
                BlendRectWin(a,art.bottom-(art.bottom-art.top)*(j+1)/4,a+Max(1,mw/4-S(2)),art.bottom,ThreatTierColor(i),1);
            }
        }else UiDossierPortrait(p[i].id,art,1);
        RECT caption={left+S(2),rc.bottom-cap,end-S(2),rc.bottom};
        Label(caption,Tr(p[i].en,p[i].zh),l.note,UI_INK,0);
        if(count>1 && !tiers){
            char n[4];snprintf(n,sizeof n,"%02u",(unsigned)i+1);
            RECT badge={left+S(4),y+S(3),left+S(42),y+S(29)};
            Label(badge,n,l.note,UI_ACCENT,-1);
        }
    }
    return y+h+S(10);
}

/* Full-text line flow. Measure and paint are the same traversal; resizes and
   translations can change the number of lines without losing the last one. */
typedef struct {int x,y,w,scale,note,step,limit,offset,index,draw;} Flow;
static void FlowLine(Flow *f,const char *s,unsigned col,int scale){
    int row=f->index++-f->offset;
    if(f->draw && row>=0 && row<f->limit)
        UiDrawLiteralAtScale(f->x,f->y+row*f->step+(FontH(f->scale)-FontH(scale))/2,s,col,scale);
}
static void Wrap(Flow *f,const char *s,unsigned col,int scale){
    while(s && *s){
        while(*s==' ')s++;
        if(!*s)break;
        if(*s=='\n'){s++;FlowLine(f,"",col,scale);continue;}
        char line[256];int n=0;
        const char *p=s;
        while(*p && *p!='\n'){
            const char *next=p;CjkDecodeOne(&next);
            int bytes=(int)(next-p);
            if(n+bytes>=(int)sizeof line)break;
            memcpy(line+n,p,(size_t)bytes);line[n+bytes]=0;
            if(Width(line,scale)>f->w && n>0)break;
            n+=bytes;p=next;
        }
        n=UiWrapBytes(s,n);
        if(n<=0)break;
        line[n]=0;FlowLine(f,line,col,scale);s+=n;
        while(*s==' ')s++;
        if(*s=='\n')s++;
    }
}
static void Section(Flow *f,const char *en,const char *zh,const char *body){
    Wrap(f,Tr(en,zh),UI_ACCENT,f->note);
    Wrap(f,body,UI_INK,f->scale);
}
static const char *Key(int action){return VkName(g_bindings[action]);}
/* Effects may still be studied in their native skill/tool interface.
   When a description identifies a creature, show a neutral reminder here
   rather than broadening its target group or turning it into a guide entry. */
static const char *GuideEffect(const char *body){
    static const char *const restricted[]={
        "hunter","Hunter","scavenger","Scavenger","mimic","Mimic",
        "light beast","Light Beast","Warden","warden","Collector","collector",
        "听声鬼","追光鬼","追光怪","缚丝蛛","拾荒者","清道夫","守门人","宝箱怪"
    };
    for(size_t i=0;i<sizeof restricted/sizeof restricted[0];i++)if(strstr(body,restricted[i]))
        return Tr("This effect has target restrictions. Read its card in the skill or equipment menu.",
                  "此效果有目标限制，请在对应的技能或装备菜单查看。");
    return body;
}
static void Article(Flow *f){
    char line[512];
    if(category==2){
        Section(f,"EFFECT","技能效果",GuideEffect(SkillDisplayDescription(PlayerId(selection))));return;
    }
    if(category==4){
        int row=selection;
        const char *body;
        if(row==TOOL_REVEAL)body=Tr("Dust one nearby crate for 8s. Dust is a visual check only, not protection or an extra reward.",
                                  "给附近一个箱体附尘8秒。仅供观察，不提供保护或额外奖励。");
        else if(row<TOOL_COUNT)body=ToolDetail(row);
        else if((row-=TOOL_COUNT)<BENCH_COUNT)body=Tr(benchNodes[row].desc,benchNodes[row].descZh);
        else {row-=BENCH_COUNT;body=Tr(inRunDefs[row].desc,inRunDefs[row].descZh);}
        Section(f,"EFFECT","效果",GuideEffect(body));return;
    }
    const HelpLesson *a=category==3?safety+selection:category==1?fieldGuide+selection:controls+selection;
    if(category==1 && selection==0){
        snprintf(line,sizeof line,Tr("1. Find cover. Tap %s to enter or leave.\n2. Hold %s at a crate to search for fuses.\n3. Bring the fuses to the breaker, then reach the lit exit.",
                                    "1. 先找藏身点。轻按 %s 进出。\n2. 在箱子前按住 %s，搜集保险丝。\n3. 带保险丝到配电箱通电，再走到亮起的出口。"),Key(ACT_INTERACT),Key(ACT_INTERACT));
        Section(f,"YOUR FIRST FLOOR","第一层路线",line);
        Section(f,"BEFORE YOU MOVE","行动之前",Tr(a->bodyEn,a->bodyZh));
        snprintf(line,sizeof line,Tr("Wrist: %s   Backpack: %s","抬腕：%s   背包：%s"),Key(ACT_WRIST),Key(ACT_BACKPACK));
        Section(f,"YOUR KEYS","当前按键",line);
    }else{
        Section(f,"WHAT TO DO","行动要点",Tr(a->bodyEn,a->bodyZh));
        if(category==0){
            const char *fmtEn,*fmtZh;int a1,a2;
            switch(selection){
            case 0:a1=ACT_MOVE_FWD;a2=ACT_SPRINT;fmtEn="Move: %s   Sprint: %s";fmtZh="前进：%s   冲刺：%s";break;
            case 1:a1=ACT_FLASHLIGHT;a2=ACT_CRANK;fmtEn="Light: %s   Hold to crank: %s";fmtZh="手电：%s   按住充电：%s";break;
            case 2:a1=a2=ACT_INTERACT;fmtEn="Hold %s to search. Tap %s at cover to hide.";fmtZh="按住 %s 搜查。在藏身点轻按 %s 藏好。";break;
            case 3:a1=ACT_THROW;a2=ACT_ARM_DECOY;fmtEn="Throw: %s   Arm decoy: %s";fmtZh="投掷：%s   激活诱饵：%s";break;
            default:a1=ACT_MAP;a2=ACT_UPGRADE;fmtEn="Map: %s   Workbench: %s";fmtZh="地图：%s   改造台：%s";break;
            }
            snprintf(line,sizeof line,Tr(fmtEn,fmtZh),Key(a1),Key(a2));
            Section(f,"YOUR KEYS","当前按键",line);
        }
    }
    Section(f,"FIELD TIP","实战提示",Tr(a->tipEn,a->tipZh));
}

static void DrawDetail(HelpLayout l){
    int x=l.nav+S(20),right=l.right-S(16),w=right-x;
    int y=l.top+S(9),end=l.bottom-S(9),step=FontH(l.scale)+S(5);
    if(category==2){
        RECT searchBox=SearchRect(l);
        UiRow(searchBox.left,searchBox.top,searchBox.right,searchBox.bottom,Hover(searchBox)?UI_ROW_HOVER:UI_ROW_NORMAL,1);
        char q[96];snprintf(q,sizeof q,Tr("SEARCH: %s","搜索：%s"),search[0]?search:Tr("type a skill name","输入技能名"));
        RECT label=searchBox;label.left+=S(7);label.right-=S(7);
        Label(label,q,l.note,UI_INFO,-1);y=searchBox.bottom+S(7);
        if(search[0] && SkillFindByName(search)<0){
            Label((RECT){x,y,right,y+FontH(l.scale)+S(4)},Tr("NO MATCHING SKILL","未找到匹配技能"),l.scale,UI_WARN,-1);
            ResetDetail();return;
        }
    }
    const char *title=EntryTitle(selection);
    int titleH=FontH(l.scale)+S(9);
    Label((RECT){x,y,right,y+titleH},title,l.scale,UI_INK_TITLE,-1);
    y+=titleH+S(5);
    BlendRectWin(x,y,right,y+Max(1,S(2)),UI_EDGE,1);
    y+=S(7);
    int plateH=Min(S(165),end-y-step*2-S(10));
    if(plateH>=FontH(l.note)+S(22))y=DrawPlates(l,x,y,right,plateH);
    Flow f={x,y,w,l.scale,l.note,step,Max(1,(end-y+S(5))/step),0,0,0};
    Article(&f);
    detailMax=Max(0,f.index-f.limit);detailOffset=Min(detailOffset,detailMax);
    f.draw=1;f.index=0;f.offset=detailOffset;
    Article(&f);
}
void HelpBookDraw(void){
    if(!pixels || renderW<=0 || renderH<=0 || winW<=0 || winH<=0)return;
    HelpLayout l=Layout();
    BlendRectWin(0,0,winW,winH,UI_BG_PANEL,1);
    BlendRectWin(l.left,S(15),l.left+S(5),l.tabs-S(10),UI_ACCENT,1);
    Label((RECT){l.left+S(16),S(6),l.back.left-S(7),l.tabs-S(4)},Tr("SURVIVAL GUIDE","生存指南"),l.scale,UI_INK_TITLE,-1);
    UiRow(l.back.left,l.back.top,l.back.right,l.back.bottom,Hover(l.back)?UI_ROW_HOVER:UI_ROW_NORMAL,1);
    Label(l.back,Tr("ESC BACK","ESC 返回"),l.note,UI_ACCENT,0);
    for(int i=0;i<5;i++){
        RECT r=TabRect(l,i);int a=r.left,b=r.right;
        UiRow(a,r.top,b,r.bottom,i==category?UI_ROW_SEL:Hover(r)?UI_ROW_HOVER:UI_ROW_NORMAL,1);
        char name[64];snprintf(name,sizeof name,"%d  %s",i+1,Tr(tabEn[i],tabZh[i]));
        Label((RECT){a+S(4),l.tabs,b-S(4),l.tabs+l.tabH},name,l.note,i==category?UI_INK_TITLE:UI_INK,0);
        if(i==category)BlendRectWin(a,l.tabs+l.tabH-S(3),b,l.tabs+l.tabH,UI_ACCENT,1);
    }
    UiPanel9(l.left,l.top,l.nav-S(7),l.bottom,0);
    UiPanel9(l.nav,l.top,l.right,l.bottom,0);
    char index[80];snprintf(index,sizeof index,Tr("INDEX  %02d/%02d","目录  %02d/%02d"),selection+1,Count());
    Label((RECT){l.left+S(12),l.top,l.nav-S(12),l.rowY},index,l.note,UI_INFO,-1);
    for(int i=0;i<l.rows && l.first+i<Count();i++){
        int row=l.first+i;RECT r=EntryRect(l,i);int y=r.top,a=r.left,b=r.right;
        UiRow(a,y,b,r.bottom,row==selection?UI_ROW_SEL:Hover(r)?UI_ROW_HOVER:UI_ROW_NORMAL,1);
        if(row==selection)BlendRectWin(a,y,a+S(4),y+l.rowH-S(3),UI_ACCENT,1);
        Label((RECT){a+S(10),y,b-S(3),y+l.rowH-S(3)},EntryTitle(row),l.scale, row==selection?UI_INK_TITLE:UI_INK,-1);
    }
    DrawDetail(l);
    const char *foot=category==2?Tr("Type a skill name to search","输入技能名搜索"):Tr("Left/right: tab   Up/down: entry","左右键选分类，上下键选条目");
    int buttons=detailMax>0;
    Label((RECT){l.left,l.up.top,buttons?l.up.left-S(6):l.right,l.up.bottom},foot,l.note,UI_INK_DIM,-1);
    if(buttons){
        UiRow(l.up.left,l.up.top,l.up.right,l.up.bottom,detailOffset>0?(Hover(l.up)?UI_ROW_HOVER:UI_ROW_NORMAL):UI_ROW_DISABLED,1);
        UiRow(l.down.left,l.down.top,l.down.right,l.down.bottom,detailOffset<detailMax?(Hover(l.down)?UI_ROW_HOVER:UI_ROW_NORMAL):UI_ROW_DISABLED,1);
        Label(l.up,Tr("PgUp  ^","上翻  ^"),l.note,detailOffset>0?UI_INK:UI_INK_DIM,0);
        Label(l.down,Tr("PgDn  v","下翻  v"),l.note,detailOffset<detailMax?UI_INK:UI_INK_DIM,0);
    }
}
void HelpBookClick(int x,int y){
    HelpLayout l=Layout();HelpBookMouseMove(x,y);
    if(Inside(l.back,x,y)){HelpBookKey(VK_ESCAPE);return;}
    if(detailOffset>0 && Inside(l.up,x,y)){Scroll(-1);return;}
    if(detailOffset<detailMax && Inside(l.down,x,y)){Scroll(1);return;}
    if(category==2 && Inside(SearchRect(l),x,y))return;
    for(int i=0;i<5;i++)if(Inside(TabRect(l,i),x,y)){HelpBookKey('1'+i);return;}
    for(int i=0;i<l.rows && l.first+i<Count();i++)if(Inside(EntryRect(l,i),x,y)){
        selection=l.first+i;
        search[0]=0;
        ResetDetail();uiDirty=1;return;
    }
}
