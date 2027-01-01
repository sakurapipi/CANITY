#include "hints.h"
#include "airlock.h"
#include "skills.h"
int SkillMetabolismEnabled(void);
int SkillMetabolismToggle(void);
#include "plat.h"
#include "ui_field_style.h"
#include "world_api.h"
#include "loop_private.h"
#include "save.h"
/* Inventory is a modal with stable IDs. Editing never compacts four bindings. */
#include "common.h"
#include "tactical_tools.h"
#include "config_256.h"
#include "tactical_256.h"
#include "threat_tier.h"
#include "ui.h"
#include "ui_theme.h"
#include "ui_archive.h"
#include "state.h"
#include "loop_api.h"
#include "player_api.h"
#include "present_api.h"
#include "control_effect.h"
#include "calibration.h"
#include "lockbox.h"
#include "lang.h"
static int opened = 0, selected = 0, quickSlot = 0, capture = 0;
static const char *feedback = "";
static int wheelX,wheelY,wheelHeld;
void TacticalWheelPointer(int x,int y,int relative){
    if(!Tact256WheelOpen())return;
    int h=UIS(286);
    if(h>winH*3/4)h=winH*3/4;
    if(h>winW*5/11)h=winW*5/11;
    if(h<60)return;
    int left=(winW-2*h)/2,top=(winH-h)/2,p=h/22,rh=h/7,base=left+h+p,rw=h-2*p;
    if(relative){x+=wheelX;y+=wheelY;}
    wheelX=x=x<left?left:x>left+2*h?left+2*h:x;
    wheelY=y=y<top?top:y>top+h?top+h:y;
    if(x>=base && x<base+rw && y>=top+rh){
        int row=(y-top-rh)/rh;
        if(row<Tact256WheelRowCount(Tact256WheelCategory()))Tact256WheelPick(row,x>=base+rw/2);
    }else if(x<left+h){
        float dx=x-(left+h/2),dy=y-(top+h/2);
        if(dx*dx+dy*dy>h*h*.035f){
            int c=(int)floorf(atan2f(dx,-dy)/1.25663706f+.5f);Tact256WheelSetCategory(c);
        }
    }
    uiDirty=1;
}
void TacticalCancelInputP6(void){wheelHeld=0;capture=0;}
void TacticalWheelRelease(int vk){
    if(vk!=wheelHeld)return;
    wheelHeld=0;
    if(!wheelToggleMode && Tact256WheelOpen()){
        if(PlatFocused()&&!ControlActive() && currentState==STATE_PLAYING)Tact256WheelConfirm();
        else Tact256WheelSetOpen(0);
        uiDirty=1;
    }
}
void TacticalWheelCursor(int *x,int *y){*x=wheelX;*y=wheelY;}

static int PackLineHeight(void){
    int h=TextHeightWin()+UIS(10),cap=winH*49/900;
    if(h>cap && cap>=TextHeightWin()+2)h=cap;
    return h;
}
static RECT PackClose(void){
    return (RECT){winW*82/100,winH*6/100,winW*92/100,winH*13/100};
}
static int Rows(void) {
    int n = (winH * 49 / 100) / PackLineHeight();
    return n < 3 ? 3 : n > 9 ? 9 : n;
}
static int First(void) {
    int n = InventoryPosition(selected) - Rows() / 2;
    if (n < 0)
        n = 0;
    if (n > ITEM_SLOT_COUNT - Rows())
        n = ITEM_SLOT_COUNT - Rows();
    return n;
}
static RECT QuickRect(int i) {
    int x = winW * 8 / 100, w = winW * 84 / 100 / 4, y = winH * 16 / 100;
    return (RECT){x + i * w, y, x + (i + 1) * w - UIS(4), y + TextHeightWin()*2 + UIS(8)};
}
static void Close(void) {
    opened = 0;
    capture = 0;
    LoopFenceStoryInput();
    ForceCursor(0);
    firstMouseMove = 1;
    uiDirty = 1;
}
int TacticalPanelOpen(void) {
    if (currentState != STATE_PLAYING) {
        opened = 0;
        capture = 0;
    }
    return opened;
}
static int KeyAllowed(int key) {
    if (key <= 0 || key >= 256 || key == VK_ESCAPE || key == VK_RETURN || key == VK_SPACE ||
        (key >= VK_F1 && key <= VK_F12) || key <= VK_MBUTTON || key == VK_SHIFT ||
        key == VK_CONTROL || key == VK_MENU || strchr("1234567890ICTB", key) ||
        TacticalQuickKeyConflicts(key))
        return 0;
    for (int i = 0; i < 4; i++)
        if (i != quickSlot && tactical.key[i] == key)
            return 0;
    return 1;
}
void TacticalInputWheel(int steps) {
    int position=InventoryPosition(selected);
    selected=InventoryAt((position+ITEM_SLOT_COUNT+steps%ITEM_SLOT_COUNT)%ITEM_SLOT_COUNT);
    uiDirty=1;
}

/* These are panel commands, not synthetic physical key presses: a
 * remapped Backpack key may equal Enter, Insert or a navigation key. */
static int PackCommand(int key){
    if (key == VK_UP || key == VK_DOWN) TacticalInputWheel(key==VK_UP?-1:1);
    if (key==VK_PRIOR || key==VK_NEXT || key==VK_HOME) {
        int position=InventoryPosition(selected);
        int destination=key==VK_HOME?0:position+(key==VK_PRIOR?-1:1);
        if (InventoryReorder(selected,destination))
            feedback=SaveInventoryOrder()?Tr("ORDER SAVED","排序已保存"):
                Tr("ORDER CHANGED FOR THIS SESSION","排序仅在本次运行生效");
    }
    if (key == VK_LEFT)
        quickSlot = (quickSlot + 3) % 4;
    if (key == VK_RIGHT)
        quickSlot = (quickSlot + 1) % 4;
    if ((key == VK_RETURN || key == 0x2D) && !SaveEvolutionCanPersist()) {
        feedback = Tr("SAVE EXTENSION DIRECTORY FULL", "存档扩展目录已满，保留原版存档");
        return 1;
    }
    if (key == VK_RETURN) {
        tactical.quick[quickSlot] = selected;
        feedback = Tr("ITEM BOUND", "物品已绑定");
    }
    if (key == VK_DELETE) {
        tactical.key[quickSlot] = 0;
        feedback = Tr("KEY CLEARED", "快捷键已清除");
    }
    if (key == 0x2D)
        capture = 1;
    if (key == 'M' && SkillOwned(SK_METAB))SkillMetabolismToggle();
    if (key == 'A')
        tactical.assistEscape = !tactical.assistEscape;
    if (key == VK_SPACE) {
        throwSelected = selected;
        Close();
        return 1;
    }
    uiDirty = 1;
    return 1;
}

static int StationOwnsInput(void) {
    return air.phase && !(AirP6External() && air.phase==AIR_READY);
}

static int OpenBackpack(void) {
    if (!ControlActive() && !exitChoiceOpen && !lockActive &&
        !calibActive && !(isMapOpen && mapFullScreen)) {
        HintCancelAction();
        MoneyCancelDrop();opened = 1;
        selected = throwSelected >= 0 && throwSelected < ITEM_SLOT_COUNT ? throwSelected : 0;
        feedback = "";
        isCharging=0;mouseCharge=0;
        ForceCursor(1);
        LoopClearInputEdges();
        return 1;
    }
    return 0;
}

/* View/Back is a controller action, independent of the keyboard binding. */
int TacticalPadBackpack(void) {
    if (currentState != STATE_PLAYING) return 0;
    if (opened) return TacticalInputKey(VK_ESCAPE, 0);
    if (ControlActive() || StationOwnsInput()) return 0;
    if (Tact256WheelOpen()) { Tact256WheelSetOpen(0); uiDirty=1; }
    return OpenBackpack();
}

int TacticalInputKey(int key, int repeat) {
    if (currentState != STATE_PLAYING)
        return 0;
    if (opened) {
        if (repeat)
            return 1;
        if (capture) {
            if (key == VK_ESCAPE)
                capture = 0;
            else if (KeyAllowed(key)) {
                tactical.key[quickSlot] = key;
                capture = 0;
                feedback = Tr("KEY SAVED", "快捷键已保存");
            } else
                feedback = Tr("KEY ALREADY RESERVED", "此键已被占用");
            uiDirty = 1;
            return 1;
        }
        if (key == g_bindings[ACT_BACKPACK] || key == VK_ESCAPE) {
            Close();
            return 1;
        }
        return PackCommand(key);
    }
    if (StationOwnsInput()) return 0;
    const int wheelKey=g_bindings[ACT_WHEEL];
    if (CanityRules256Active() && Tact256WheelOpen()) {
        if(key>VK_NUMPAD0 && key<=VK_NUMPAD0+5)key='0'+key-VK_NUMPAD0;
        if(Tact256WheelExpired()){Tact256WheelSetOpen(0);uiDirty=1;if(key==VK_ESCAPE||key==wheelKey)return 1;}
        else if(key==VK_ESCAPE || key==g_bindings[ACT_PAUSE]){
            Tact256WheelSetOpen(0);isCharging=0;mouseCharge=0;uiDirty=1;return 1;
        }else if(key==wheelKey){
            if(!repeat && wheelToggleMode && !wheelHeld)Tact256WheelConfirm();
            return 1;
        }else if(ControlActive() || key==g_bindings[ACT_BACKPACK] || key==g_bindings[ACT_DODGE] ||
                 key==g_bindings[ACT_CANCEL_CHARGE] || key==g_bindings[ACT_THROW] ||
                 key==g_bindings[ACT_PHASE_TELE] || key==g_bindings[ACT_SWING] ||
                 key==g_bindings[ACT_DECOY] || key==g_bindings[ACT_INTERACT]){
            Tact256WheelSetOpen(0);uiDirty=1;
            if(key!=g_bindings[ACT_BACKPACK] || ControlActive())return 0; /* original one physical edge, never synthesize */
        }else{
            if(!repeat){
                if(key==VK_LEFT || key==VK_UP)Tact256WheelSetCategory(Tact256WheelCategory()-1);
                else if(key==VK_RIGHT || key==VK_DOWN)Tact256WheelSetCategory(Tact256WheelCategory()+1);
                else if(key>='1' && key<='5'){
                    LoopConsumeKeyUntilUp(key);
                    Tact256WheelPick(key-'1',-1);
                    if(wheelToggleMode && Tact256WheelPending()>=0 && Tact256WheelCell(Tact256WheelCategory(),key-'1',1)<0)Tact256WheelConfirm();
                }
                uiDirty=1;
            }
            return 1;
        }
    }
    if (CanityRules256Active() && key==wheelKey && key && !repeat && !wheelHeld && !opened && hiddenIn<0 &&
        !isCharging && !Tact256PhaseCasting() && !ControlActive() && !exitChoiceOpen &&
        !lockActive && !calibActive && !(isMapOpen && mapFullScreen)){
        MoneyCancelDrop();wheelHeld=key;Tact256WheelSetOpen(1);
        if(Tact256WheelOpen()){
            HintCancelAction();wheelX=winW/2;wheelY=winH/2;
         }else{
            static char cooldown[128];
            snprintf(cooldown,sizeof cooldown,Tr("WHEEL IN %.1fs / SCROLL TO EQUIP","轮盘 %.1f 秒后可用 / 滚轮可切换"),ceilf(Tact256WheelReadyIn()*10.f)/10.f);
            pickupMsg=cooldown;pickupMsgTimer=.55f;
        }
        uiDirty=1;return 1;
    }
    if (key && key == g_bindings[ACT_BACKPACK] && !repeat)
        return OpenBackpack();
    if (!repeat && !TacticalQuickKeyConflicts(key))
        for (int i = 0; i < 4; i++)
            if (tactical.key[i] > 0 && tactical.key[i] == key) {
                throwSelected = tactical.quick[i];
                uiDirty = 1;
                return 1;
            }
    return 0;
}
static RECT Button(int i) {
    int x = winW * 65 / 100, y = winH * (34 + i * 7) / 100;
    return (RECT){x, y, winW * 90 / 100, y + UiReadHeight() + UIS(10)};
}
int TacticalInputClick(int x, int y) {
    if (!TacticalPanelOpen())
        return 0;
    RECT close=PackClose();
    if (y>=close.top && y<close.bottom && x>=close.left && x<close.right) {
        Close();
        return 1;
    }
    for (int i = 0; i < 4; i++) {
        RECT r = QuickRect(i);
        if (x >= r.left && x < r.right && y >= r.top && y < r.bottom) {
            quickSlot = i;
            return 1;
        }
    }
    int top = winH * 27 / 100, line = PackLineHeight(), row = (y - top) / line;
    if (x >= winW * 8 / 100 && x < winW * 60 / 100 && y >= top && row < Rows()) {
        selected = InventoryAt(First()+row);
        uiDirty=1;
        return 1;
    }
    static const int actions[]={VK_PRIOR,VK_NEXT,VK_HOME,VK_RETURN,0x2D,'A','M'};
    for (int i=0;i<6+!!SkillOwned(SK_METAB);i++) {
        RECT r=Button(i);
        if (x>=r.left && x<r.right && y>=r.top && y<r.bottom) {
            if(capture){
                if(i==4)capture=0; /* explicit pointer cancellation during capture */
                uiDirty=1;return 1;
            }
            PackCommand(actions[i]);
            return 1;
        }
    }
    if (y >= winH * 85 / 100) {
        throwSelected = selected;
        Close();
    }
    uiDirty = 1;
    return 1;
}
void TacticalDrawPanel(void) {
    if (!TacticalPanelOpen())
        return;
    const int field=UiFieldCombine();
    if(field){
        BlendRectWin(0,0,winW,winH,UI_FIELD_BG,.52f);
        UiFieldPlate(winW*5/100,winH*4/100,winW*95/100,winH*96/100,1);
    }else BlendRectWin(0,0,winW,winH,UI_BG_PANEL,.98f);
    int left = winW * 8 / 100, right = winW * 92 / 100;
    DrawTextWin(left, winH * 7 / 100, Tr("TACTICAL INVENTORY", "战术背包"), UI_INK_TITLE);
    RECT close=PackClose();
    FrameRectWin(close.left,close.top,close.right,close.bottom,UI_EDGE_HOT,1,2);
    UiFitSettingLine(close,Tr("CLOSE","关闭"),UI_ACCENT,0);
    for (int i = 0; i < 4; i++) {
        RECT r = QuickRect(i);
        if(field)UiFieldPlate(r.left,r.top,r.right,r.bottom,i==quickSlot);
        else UiPanel(r.left,r.top,r.right,r.bottom,i==quickSlot?UI_PANEL_HOT:UI_PANEL_NORMAL);
        char item[112], key[48];
        snprintf(item,sizeof item,"%d  %s x%d",i+1,InventoryName(tactical.quick[i]),InventoryCount(tactical.quick[i]));
        snprintf(key,sizeof key,"[%s]",VkName(tactical.key[i]));
        RECT label={r.left+6,r.top+3,r.right-6,r.bottom-3};
        BlendRectWin(label.left,label.top,label.right,label.bottom,i==quickSlot?UI_BG_SEL:UI_BG_PANEL,1);
        int mid=label.top+(label.bottom-label.top)/2;
        UiFitSettingLine((RECT){label.left,label.top,label.right,mid},item,UI_ACCENT,0);
        UiFitSettingLine((RECT){label.left,mid,label.right,label.bottom},key,UI_INK_DIM,0);
    }
    int top = winH * 27 / 100, lineH = PackLineHeight(), first = First();
    char text[180];
    for (int row = 0; row < Rows(); row++) {
        int position=first+row,item=InventoryAt(position),y=top+row*lineH;
        snprintf(text,sizeof text,"%02d  %s  x%d",position+1,InventoryName(item),InventoryCount(item));
        if (item == selected)
            BlendRectWin(left, y, winW * 60 / 100, y + lineH, UI_BG_SEL, 1);
        UiFitSettingLine((RECT){left+UIS(8),y+2,winW*60/100-4,y+lineH-2},text,
                         item==selected?UI_ACCENT:UI_INK,-1);
    }
    if(Rows()<ITEM_SLOT_COUNT){
        int bx=winW*61/100,track=Rows()*lineH;
        BlendRectWin(bx,top,bx+4,top+track,UI_EDGE,1);
        BlendRectWin(bx,top+track*first/ITEM_SLOT_COUNT,bx+4,top+track*(first+Rows())/ITEM_SLOT_COUNT,UI_ACCENT,1);
    }
    int x = winW * 65 / 100, y = top;
    snprintf(text,sizeof text,"%s  x%d",InventoryName(selected),InventoryCount(selected));
    UiFitSettingLine((RECT){x,y,right,Button(0).top-3},text,UI_INK,-1);
    const char *labels[]={
        Tr("MOVE UP / PGUP","上移"),Tr("MOVE DOWN / PGDN","下移"),
        Tr("PRIORITIZE / HOME","设为第一优先"),Tr("BIND / ENTER","绑定到快捷槽"),
        capture?Tr("PRESS UNUSED KEY","按未占用键"):Tr("CHANGE KEY / INS","设置快捷键 / INS"),
        tactical.assistEscape?Tr("ESCAPE: HOLD","挣脱：长按"):Tr("ESCAPE: TAP","挣脱：连按"),
        SkillMetabolismEnabled()?Tr("M: METABOLISM ON","M：代谢已开"):Tr("M: METABOLISM OFF","M：代谢已关"),
    };
    for(int i=0;i<6+!!SkillOwned(SK_METAB);i++) {
        RECT r=Button(i);
        if(field)UiFieldPlate(r.left,r.top,r.right,r.bottom,0);
        else UiPanel(r.left,r.top,r.right,r.bottom,UI_PANEL_NORMAL);
        snprintf(text,sizeof text,"%s",labels[i]);
        UiFitSettingLine((RECT){r.left+6,r.top+2,r.right-6,r.bottom-2},text,UI_ACCENT,0);
    }
    UiFitSettingLine((RECT){left,winH*79/100,right,winH*84/100},feedback,UI_WARN,-1);
    UiFitReadingBlock((RECT){left,winH*85/100,right,winH*95/100},
        Tr("Wheel / keys follow order. Space or tap to equip. Esc closes.",
           "滚轮和数字键按此排序。空格或点此选用，Esc 关闭。"),UI_INK_DIM);
}
