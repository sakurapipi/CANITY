#include "hints.h"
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
    return (RECT){x + i * w, y, x + (i + 1) * w - UIS(4), y + TextHeightWin() + UIS(14)};
}
static void Close(void) {
    opened = 0;
    capture = 0;
    LoopClearInputEdges();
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
        if (key == 'J' || key == VK_ESCAPE) {
            Close();
            return 1;
        }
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
        if ((key == VK_RETURN || key == 'B') && !SaveEvolutionCanPersist()) {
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
        if (key == 'B')
            capture = 1;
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
    if (CanityRules256Active() && Tact256WheelOpen()) {
        if (repeat) return 1;
        if (key == VK_ESCAPE || key == 'H') {
            Tact256WheelSetOpen(0);
            uiDirty = 1;
            return 1;
        }
        if (key == VK_LEFT || key == VK_UP) {
            Tact256WheelSetCategory(Tact256WheelCategory() - 1);
            uiDirty = 1;
            return 1;
        }
        if (key == VK_RIGHT || key == VK_DOWN) {
            Tact256WheelSetCategory(Tact256WheelCategory() + 1);
            uiDirty = 1;
            return 1;
        }
        if (key >= '1' && key <= '5') {
            int item = Tact256WheelItemAt(Tact256WheelCategory(), key - '1');
            if (item >= 0 && InventoryCount(item) > 0) {
                throwSelected = item;
                Tact256WheelSetOpen(0);
                uiDirty = 1;
            }
            return 1;
        }
        return 1;
    }
    if (CanityRules256Active() && key == 'H' && !repeat && !opened && hiddenIn<0 && !isCharging && !Tact256PhaseCasting() &&
        !ControlActive() && !exitChoiceOpen && !lockActive && !calibActive && !(isMapOpen && mapFullScreen)) {
        HintCancelAction();
        Tact256WheelSetOpen(1);
        uiDirty = 1;
        return 1;
    }
    if (key == 'J' && !repeat && !ControlActive() && !exitChoiceOpen && !lockActive &&
        !calibActive && !(isMapOpen && mapFullScreen)) {
        HintCancelAction();
        opened = 1;
        selected = throwSelected >= 0 && throwSelected < ITEM_SLOT_COUNT ? throwSelected : 0;
        feedback = "";
        isCharging=0;mouseCharge=0;
        ForceCursor(1);
        LoopClearInputEdges();
        return 1;
    }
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
    static const int actions[]={VK_PRIOR,VK_NEXT,VK_HOME,VK_RETURN,'B','A'};
    for (int i=0;i<6;i++) {
        RECT r=Button(i);
        if (x>=r.left && x<r.right && y>=r.top && y<r.bottom) {
            TacticalInputKey(actions[i],0);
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
        char line[120];
        snprintf(line, sizeof(line), "%d  %s x%d [%s]", i + 1, InventoryName(tactical.quick[i]),
                 InventoryCount(tactical.quick[i]), VkName(tactical.key[i]));
        RECT label={r.left+6,r.top+3,r.right-6,r.bottom-3};
        BlendRectWin(label.left,label.top,label.right,label.bottom,i==quickSlot?UI_BG_SEL:UI_BG_PANEL,1);
        if(UiReadingHeight(line,label.right-label.left,1)>label.bottom-label.top)
            snprintf(line,sizeof line,"%d  x%d [%s]",i+1,InventoryCount(tactical.quick[i]),VkName(tactical.key[i]));
        UiFitReadingBlock(label,line,UI_ACCENT);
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
        capture?Tr("PRESS UNUSED KEY","按未占用键"):Tr("CHANGE KEY / B","设置快捷键"),
        tactical.assistEscape?Tr("ESCAPE: HOLD","挣脱：长按"):Tr("ESCAPE: TAP","挣脱：连按"),
    };
    for(int i=0;i<6;i++) {
        RECT r=Button(i);
        if(field)UiFieldPlate(r.left,r.top,r.right,r.bottom,0);
        else UiPanel(r.left,r.top,r.right,r.bottom,UI_PANEL_NORMAL);
        snprintf(text,sizeof text,"%s",labels[i]);
        UiFitSettingLine((RECT){r.left+6,r.top+2,r.right-6,r.bottom-2},text,UI_ACCENT,0);
    }
    UiFitSettingLine((RECT){left,winH*79/100,right,winH*84/100},feedback,UI_WARN,-1);
    UiFitReadingBlock((RECT){left,winH*85/100,right,winH*95/100},
        Tr("Wheel / keys follow order. Space or tap here to equip. J closes.",
           "滚轮和数字键按此排序。空格或点此选用，J 关闭。"),UI_INK_DIM);
}
