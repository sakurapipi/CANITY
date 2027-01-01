#include "network/peer_bridge.h"
/* CANITY 2.6.0 Connection (C3 Online + C2 LAN)
 * Black-violet industrial multiplayer UI (mouse + keyboard + EN/ZH).
 * LAN and Online share the exact same Create Settings, Lobby, Role Picker, and Details pages. */

#include "domain/ui/ui_multiplayer.h"
#include "network/net_lan.h"
#include "coop/coop_session.h"
#include "plat.h"
#include "network/net_online.h"
#include "coop/coop_pressure.h"
#include "common.h"
#include "state.h"
#include "loop_api.h"
#include "lang.h"
#include "ui.h"
#include "ui_menu.h"
#include "ui_text.h"
#include "ui_theme.h"
#include "protocol.h"
#include "archive_preview.h"
#include "network/net_transport.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#include "threat_tier.h"
#include "present_api.h"

/* Distinct black-violet industrial palette for Multiplayer (C2/C3). */
#define MP_BG_DEEP    0x000A0712u
#define MP_BG_PANEL   0x00130E20u
#define MP_BG_CARD    0x001C152Eu
#define MP_BG_SEL     0x002D214Cu
#define MP_BG_HOVER   0x00241A3Cu
#define MP_BG_LOCKED  0x00110D19u
#define MP_EDGE       0x00584182u
#define MP_EDGE_HOT   0x00B38CFFu
#define MP_EDGE_DIM   0x0034274Fu
#define MP_ACCENT     0x00C8ADFFu
#define MP_INK        0x00EAE4F7u
#define MP_INK_DIM    0x009B8EB8u
#define MP_INK_TITLE  0x00F6F2FFu

typedef enum {
    MP_TRANS_LAN    = 0,
    MP_TRANS_ONLINE = 1
} MpTransportMode;

typedef enum {
    MP_PAGE_HUB     = 0,
    MP_PAGE_LAN     = 1,
    MP_PAGE_ONLINE  = 2,
    MP_PAGE_CREATE  = 3,
    MP_PAGE_LOBBY   = 4,
    MP_PAGE_ROLE    = 5,
    MP_PAGE_DETAILS = 6, MP_PAGE_FRIEND
} MpPage;

typedef enum {
    MP_FIELD_NONE       = 0,
    MP_FIELD_NAME       = 1,
    MP_FIELD_IP         = 2,
    MP_FIELD_JOIN_PASS  = 3,
    MP_FIELD_ROOM_NAME  = 4,
    MP_FIELD_ROOM_PASS  = 5,
    MP_FIELD_DIR_ADDR   = 6,
    MP_FIELD_ROOM_CODE  = 7,
    MP_FIELD_ONLINE_PW  = 8
} MpEditField;

typedef enum {
    MP_ACT_NONE = 0,
    MP_ACT_BACK,
    MP_ACT_OPEN_LAN,
    MP_ACT_OPEN_ONLINE,
    MP_ACT_RECONNECT_LAN,
    MP_ACT_RECONNECT_ONLINE,
    MP_ACT_EDIT_NAME,
    /* LAN actions */
    MP_ACT_OPEN_CREATE,
    MP_ACT_REFRESH_LAN,
    MP_ACT_SELECT_ROOM,
    MP_ACT_EDIT_IP,
    MP_ACT_EDIT_JOIN_PASS,
    MP_ACT_DIRECT_JOIN,
    /* Online directory actions */
    MP_ACT_EDIT_DIR_ADDR,
    MP_ACT_CONNECT_DIR,
    MP_ACT_ONLINE_CREATE,
    MP_ACT_ONLINE_REFRESH,
    MP_ACT_FILTER_REGION,
    MP_ACT_FILTER_PING,
    MP_ACT_FILTER_MODE,
    MP_ACT_FILTER_TIER,
    MP_ACT_FILTER_SLOT,
    MP_ACT_SELECT_ONLINE_ROOM,
    MP_ACT_EDIT_ROOM_CODE,
    MP_ACT_EDIT_ONLINE_PW,
    MP_ACT_ONLINE_JOIN_CODE,
    /* Shared Create / Edit Rules */
    MP_ACT_MODE_NORMAL,
    MP_ACT_MODE_ENDLESS,
    MP_ACT_SET_TIER,
    MP_ACT_SET_MAXP,
    MP_ACT_TOGGLE_CREATE_PUBLIC,
    MP_ACT_CYCLE_CREATE_REGION,
    MP_ACT_EDIT_ROOM_NAME,
    MP_ACT_EDIT_ROOM_PASS,
    MP_ACT_CONFIRM_CREATE,
    /* Shared Lobby */
    MP_ACT_LOBBY_ROLE,
    MP_ACT_LOBBY_STAKE,
    MP_ACT_LOBBY_READY,
    MP_ACT_LOBBY_START,
    MP_ACT_LOBBY_RULES,
    MP_ACT_LOBBY_PUBLIC,
    MP_ACT_LOBBY_DETAILS,
    MP_ACT_LOBBY_LEAVE,
    /* Role picker & Details */
    MP_ACT_PICK_ROLE,
    MP_ACT_ROLE_CONFIRM,
    MP_ACT_ROLE_CANCEL,
    MP_ACT_DETAILS_CLOSE,
    MP_ACT_RESTORE_LAN_HOST, MP_ACT_FRIEND, MP_ACT_FYES, MP_ACT_FNO, MP_ACT_FJOIN, MP_ACT_FRESUME, MP_ACT_FRESTORE, MP_ACT_FPASTE, MP_ACT_KEY, MP_ACT_COPY, MP_ACT_ADAPTER, MP_ACT_PASTE
} MpActionId;

#define MP_MAX_HITS 56

typedef struct {
    RECT       r;
    MpActionId act;
    int        param;
    int        disabled;
} MpHitBox;

typedef struct {
    MpPage          page;
    MpTransportMode trans;
    MpEditField     activeField;
    int             createEditMode; /* 0 = creating new room, 1 = editing rules from lobby */
    int             hoverIndex;
    int             focusIndex;

    /* Create / Edit Rules draft (Section 02 defaults: Normal, Tier II, max 4, Online private) */
    CoopMode        draftMode;
    CoopTier        draftTier;
    int             draftMaxPlayers;
    int             draftPublic;
    NetOnlineRegion draftRegion;
    char            draftRoomName[NET_NAME_MAX];
    char            draftRoomPass[NET_PASS_MAX];
    int             endlessBannerOpen;

    /* LAN browser state */
    int             selectedRoom;
    int             roomScroll;
    char            directIp[32];
    char            joinPass[NET_PASS_MAX];

    /* Online browser + 5-way filter state */
    int             selectedOnlineRoom;
    int             onlineScroll;
    NetOnlineRegion filterRegion;
    int             filterPingIdx; /* 0=any, 1=80ms, 2=150ms, 3=250ms */
    int             filterMode;    /* 0=all, 1=normal, 2=endless */
    int             filterTier;    /* 0=all, 1..4=I..IV */
    int             filterOnlySlot;
    char            joinRoomCode[NET_ONLINE_CODE_BUF];
    char            joinOnlinePass[NET_PASS_MAX];

    /* Dedicated Role Picker draft */
    int             roleDraft;

    /* Frame hitboxes */
    MpHitBox        hits[MP_MAX_HITS];
    int             hitCount;
} MpUiState;

static MpUiState g_mp;
static void FriendPreview(int role,RECT area,float angle,float size,int action,float t){
#ifdef CANITY_CREW2
    extern int CrewPortrait(int,RECT,float,float);
    if(CrewPortrait(role,area,angle,t))return;
#endif
    OperatorPreview7(role,area,angle,size,action,t);
}
static int friendWaiting,friendSent,friendReturn;

static const int kPingLimits[4] = { 0, 80, 150, 250 };

static const char *RoleCoopEffectEn(int role) {
    switch (role) {
    case 0: return "Coop Aura: Allies within 8 tiles spend 15% less sprint stamina for 4s.";
    case 1: return "Coop Aura: Optional power transfer (-30 own battery -> +25 ally battery).";
    case 2: return "Coop Aura: Decoy echoes consenting ally footsteps & marks targets 3s.";
    case 3: return "Coop Aura: Guard shields 1 ally behind you & reduces revive time 25%.";
    default: return "";
    }
}

static const char *RoleCoopEffectZh(int role) {
    switch (role) {
    case 0: return "协作效果：8 格内队友 4 秒冲刺体力消耗降低 15%。";
    case 1: return "协作效果：可选向队友供电（扣自身 30 电量，转给队友 25 电量，共用冷却）。";
    case 2: return "协作效果：替身可复现队友脚步声，并标记已确认目标 3 秒。";
    case 3: return "协作效果：有效防御保护身后 2 格一名队友一次，救援耗时降低 25%。";
    default: return "";
    }
}

static const char *TierShortLabel(CoopTier t) {
    switch (t) {
    case COOP_TIER_1: return Tr("I / BLUE",   "I / 冷蓝");
    case COOP_TIER_2: return Tr("II / VIOLET","II / 蓝紫");
    case COOP_TIER_3: return Tr("III / AMBER","III / 琥珀");
    case COOP_TIER_4: return Tr("IV / BLOOD", "IV / 血红");
    default: return "II";
    }
}

static int IsOnlineContext(void) {
    if (NetOnlineInRoom()) return 1;
    if (g_mp.page == MP_PAGE_ONLINE) return 1;
    if ((g_mp.page == MP_PAGE_CREATE || g_mp.page == MP_PAGE_LOBBY ||
         g_mp.page == MP_PAGE_ROLE || g_mp.page == MP_PAGE_DETAILS) &&
        g_mp.trans == MP_TRANS_ONLINE) {
        return 1;
    }
    return 0;
}

static void SyncPageWithNetwork(void) {
    NetOnlineState onSt = NetOnlineGetState();
    NetLanPhase lanPh = NetLanGetPhase();

    if (onSt == ONLINE_STATE_LOBBY || onSt == ONLINE_STATE_VERIFYING) {
        g_mp.trans = MP_TRANS_ONLINE;
        if (g_mp.page == MP_PAGE_HUB || g_mp.page == MP_PAGE_ONLINE ||
            (g_mp.page == MP_PAGE_CREATE && (!g_mp.createEditMode || !NetOnlineIsManager() ||
                                               onSt != ONLINE_STATE_LOBBY))) {
            g_mp.page = MP_PAGE_LOBBY;
            g_mp.activeField = MP_FIELD_NONE;
            g_mp.focusIndex = 0;
        }
        return;
    }

    if (lanPh == NET_PHASE_LOBBY || lanPh == NET_PHASE_VERIFYING) {
        g_mp.trans = MP_TRANS_LAN;
        if (g_mp.page == MP_PAGE_HUB || g_mp.page==MP_PAGE_FRIEND || g_mp.page == MP_PAGE_LAN ||
            (g_mp.page == MP_PAGE_CREATE && g_mp.createEditMode &&
             (NetLanGetRole() != NET_ROLE_HOST || lanPh != NET_PHASE_LOBBY))) {
            g_mp.page = MP_PAGE_LOBBY;
            g_mp.activeField = MP_FIELD_NONE;
            g_mp.focusIndex = 0;
        }
        return;
    }

    /* Dropped back out of room -> return to matching browser page */
    if (g_mp.page == MP_PAGE_LOBBY || g_mp.page == MP_PAGE_ROLE || g_mp.page == MP_PAGE_DETAILS ||
        (g_mp.page == MP_PAGE_CREATE && g_mp.createEditMode)) {
        g_mp.activeField = MP_FIELD_NONE;
        g_mp.focusIndex = 0;
        if (g_mp.trans == MP_TRANS_ONLINE) {
            g_mp.page = MP_PAGE_ONLINE;
        } else {
            if(FriendMode())g_mp.page=MP_PAGE_FRIEND;
            else {g_mp.page = MP_PAGE_LAN;NetLanDiscoverStart();}
        }
    }
}

static int AddHit(RECT r, MpActionId act, int param, int disabled) {
    if (g_mp.hitCount >= MP_MAX_HITS) return -1;
    int idx = g_mp.hitCount++;
    g_mp.hits[idx].r = r;
    g_mp.hits[idx].act = act;
    g_mp.hits[idx].param = param;
    g_mp.hits[idx].disabled = disabled;
    return idx;
}

static int IsHitHighlighted(int idx) {
    return idx >= 0 && (idx == g_mp.hoverIndex || idx == g_mp.focusIndex);
}

static void DrawMpFrame(RECT r, int hot) {
    BlendRectWin(r.left, r.top, r.right, r.bottom, MP_BG_PANEL, 0.96f);
    FrameRectWin(r.left, r.top, r.right, r.bottom, hot ? MP_EDGE_HOT : MP_EDGE, 0.95f, hot ? 2 : 1);

}

static int DrawMpButton(RECT r, const char *label, MpActionId act, int param,
                        int selected, int disabled, unsigned int customAccent) {
    int idx = AddHit(r, act, param, disabled);
    int hot = !disabled && IsHitHighlighted(idx);
    unsigned int bg = disabled ? MP_BG_LOCKED : (selected ? MP_BG_SEL : (hot ? MP_BG_HOVER : MP_BG_CARD));
    unsigned int edge = disabled ? MP_EDGE_DIM : (hot ? MP_EDGE_HOT : (selected ? (customAccent ? customAccent : MP_ACCENT) : MP_EDGE));
    unsigned int ink = disabled ? MP_INK_DIM : (selected || hot ? (customAccent ? customAccent : MP_INK_TITLE) : MP_INK);
    BlendRectWin(r.left, r.top, r.right, r.bottom, bg, 0.96f);
    FrameRectWin(r.left, r.top, r.right, r.bottom, edge, 0.95f, (selected || hot) ? 2 : 1);
    RECT inner = { r.left + UIS(6), r.top + UIS(2), r.right - UIS(6), r.bottom - UIS(2) };
    UiFitSettingLine(inner, label, ink, 0);
    return idx;
}

static int DrawMpInputBox(RECT r, const char *caption, const char *value, const char *placeholder,
                          MpEditField field, MpActionId act, int masked) {
    int idx = AddHit(r, act, 0, 0);
    int editing = (g_mp.activeField == field);
    int hot = editing || IsHitHighlighted(idx);
    BlendRectWin(r.left, r.top, r.right, r.bottom, editing ? MP_BG_SEL : MP_BG_CARD, 0.98f);
    FrameRectWin(r.left, r.top, r.right, r.bottom, editing ? MP_EDGE_HOT : (hot ? MP_ACCENT : MP_EDGE), 0.98f, editing ? 2 : 1);
    int mid = r.top + (r.bottom - r.top) * 38 / 100;
    RECT capR = { r.left + UIS(8), r.top + UIS(2), r.right - UIS(8), mid };
    RECT valR = { r.left + UIS(8), mid, r.right - UIS(8), r.bottom - UIS(2) };
    UiFitSettingLine(capR, caption, editing ? MP_ACCENT : MP_INK_DIM, -1);

    if(masked && (!value || !*value) && field!=MP_FIELD_ROOM_PASS)placeholder=Tr("Optional","留空即可");
    char disp[64];
    if (value && value[0]) {
        if (masked) {
            size_t len = strlen(value);
            if (len > 20) len = 20;
            for (size_t i = 0; i < len; i++) disp[i] = '*';
            disp[len] = '\0';
        } else {
            snprintf(disp, sizeof(disp), "%s%s", value, editing ? "_" : "");
        }
        UiFitSettingLine(valR, disp, MP_INK_TITLE, -1);
    } else {
        snprintf(disp, sizeof(disp), "%s%s", editing ? "_" : "", editing ? "" : (placeholder ? placeholder : ""));
        UiFitSettingLine(valR, disp, editing ? MP_ACCENT : MP_INK_DIM, -1);
    }
    return idx;
}

static void DrawHeaderAndStatus(const char *titleEn, const char *titleZh, int showBack) {
    int m = UIS(18);
    int online = IsOnlineContext();
    BlendRectWin(0, 0, winW, winH, MP_BG_DEEP, 1.0f);
    BlendRectWin(0, 0, winW, UIS(4), online ? UI_OK : MP_EDGE_HOT, 0.90f);

    int topY = UIS(14);
    int btnH = UIS(34);
    if (showBack) {
        RECT backR = { m, topY, m + UIS(120), topY + btnH };
        DrawMpButton(backR, Tr("BACK [ESC]", "返回 [ESC]"), MP_ACT_BACK, 0, 0, 0, 0);
    }

    RECT titleR = { m + UIS(135), topY, winW - m - UIS(240), topY + btnH };
    UiFitSettingLine(titleR, Tr(titleEn, titleZh), MP_INK_TITLE, 0);

    /* Right pill: strictly separated bank display (Online ledger vs LAN profile) */
    char bankTxt[72];
    if (online) {
        if (NetOnlineIsAuthenticated() || NetOnlineInRoom()) {
            snprintf(bankTxt, sizeof(bankTxt), Tr("ONLINE BANK: %dG", "公网银行：%dG"), NetOnlineServerBankGold());
        } else {
            snprintf(bankTxt, sizeof(bankTxt), "%s", Tr("ONLINE: OFFLINE", "公网：未认证"));
        }
    } else {
        snprintf(bankTxt, sizeof(bankTxt), FriendMode()?Tr("FRIENDS: %dG","好友房余额：%dG"):Tr("LAN BANK: %dG", "局域网银行：%dG"), NetLanGetProfile()->bankGold);
    }
    RECT bankR = { winW - m - UIS(230), topY, winW - m, topY + btnH };
    BlendRectWin(bankR.left, bankR.top, bankR.right, bankR.bottom, MP_BG_CARD, 0.95f);
    FrameRectWin(bankR.left, bankR.top, bankR.right, bankR.bottom, UI_GOLD, 0.80f, 1);
    UiFitSettingLine(bankR, bankTxt, UI_GOLD, 0);

    UiSectionRuleSpan(m, winW - m, topY + btnH + UIS(8));

    /* Bottom status banner */
    const char *st = online ? NetOnlineStatusText(g_lang == LANG_ZH) : NetLanStatusText(g_lang == LANG_ZH);
    int isErr = online ? NetOnlineStatusIsError() : NetLanStatusIsError();
    if ((!st || !st[0]) && g_mp.page == MP_PAGE_HUB) {
        st = NetOnlineStatusText(g_lang == LANG_ZH);
        isErr = NetOnlineStatusIsError();
        if (!st || !st[0]) {
            st = NetLanStatusText(g_lang == LANG_ZH);
            isErr = NetLanStatusIsError();
        }
    }
    if (st && st[0]) {
        RECT stR = { m, winH - UIS(34), winW - m, winH - UIS(8) };
        BlendRectWin(stR.left, stR.top, stR.right, stR.bottom,
                     isErr ? 0x002B1018u : MP_BG_CARD, 0.95f);
        FrameRectWin(stR.left, stR.top, stR.right, stR.bottom,
                     isErr ? UI_DANGER : MP_ACCENT, 0.90f, 1);
        RECT stIn = { stR.left + UIS(10), stR.top + UIS(2), stR.right - UIS(10), stR.bottom - UIS(2) };
        UiFitSettingLine(stIn, st, isErr ? UI_DANGER : MP_ACCENT, -1);
    }
}

/* ==================== 1. MULTIPLAYER HUB PAGE ==================== */
static int captureKey=-1, lanAdapter;
static unsigned copiedUntil;
static void CopyInvite(void){
    char addresses[8][32];int n=NetLanAddresses(addresses,8);
    if((!n&&!FriendMode()) || NetLanGetRole()!=NET_ROLE_HOST || !OpenClipboard(g_hwnd))return;
    HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,80);
    if(h){
        char *dst=GlobalLock(h);
        if(dst){
            if(FriendMode()){dst[0]=0;PeerInfo(2,dst,80);}else snprintf(dst,80,"CANITY-LAN/1/%s:%u",addresses[lanAdapter%n],(unsigned)NetLanGetHostPort());
            GlobalUnlock(h);
            if(EmptyClipboard() && SetClipboardData(CF_TEXT,h)){copiedUntil=NetNowMs()+2200;h=NULL;}
        }
        if(h)GlobalFree(h);
    }
    CloseClipboard();
}
static void PasteInvite(void){
    if(!OpenClipboard(g_hwnd))return;
    HANDLE h=GetClipboardData(CF_TEXT);
    const char *text=h?GlobalLock(h):NULL;
    if(text){
        if(!strncmp(text,"CANITY-LAN/1/",13))text+=13;
        size_t n=strspn(text,"0123456789.:");
        if(n && n<sizeof g_mp.directIp && !text[n+strspn(text+n," \t\r\n")]){
            if(strlen(g_mp.directIp)!=n || memcmp(g_mp.directIp,text,n))g_mp.joinPass[0]=0;
            memcpy(g_mp.directIp,text,n);g_mp.directIp[n]=0;
            g_mp.activeField=MP_FIELD_IP;
        }
        GlobalUnlock(h);
    }
    CloseClipboard();
    uiDirty=1;
}
#include "friend_room.inc"
static void DrawHubPage(void) {
    DrawHeaderAndStatus("MULTIPLAYER  /  CONNECTION 2.6", "多人游戏  /  合作联机", 1);
    int m = UIS(28);
    int top = UIS(74);
    int bot = winH - UIS(48);
    int splitX = winW * 54 / 100;

    RECT leftP = { m, top, splitX - UIS(10), bot };
    RECT rightP = { splitX + UIS(10), top, winW - m, bot };
    DrawMpFrame(leftP, 1);
    DrawMpFrame(rightP, 0);

    int pad = UIS(16);
    int x0 = leftP.left + pad, x1 = leftP.right - pad;
    int y = leftP.top + pad;
    int cardH = UIS(42);
    int gap = UIS(8);
    DrawMpButton((RECT){x0,y,x1,y+cardH},Tr("Internet / Friends","互联网好友房"),MP_ACT_FRIEND,0,1,0,MP_ACCENT);
    y+=cardH+gap;

    DrawMpButton((RECT){x0,y,x1,y+cardH},Tr("Host on this network","创建局域网房间"),MP_ACT_OPEN_CREATE,0,1,0,MP_ACCENT);
    y+=cardH+gap;
    /* LAN entry (works offline without login) */
    RECT lanR = { x0, y, x1, y + cardH };
    DrawMpButton(lanR, Tr("Find a LAN room",
                          "查找局域网房间"),
                 MP_ACT_OPEN_LAN, 0, 0, 0, MP_ACCENT);
    y += cardH + gap;

    /* Online entry (Unlocked in C3!) */
    RECT onR = { x0, y, x1, y + cardH };
    DrawMpButton(onR, Tr("Advanced  /  Dedicated servers",
                         "高级  /  独立专服"),
                 MP_ACT_OPEN_ONLINE, 0, 1, 0, UI_OK);
    y += cardH + gap;

    /* Conditional Reconnect buttons (ONLY shown when a recoverable seat exists) */
    if (NetOnlineCanReconnect()) {
        const OnlineClientIdentity *oid = NetOnlineGetIdentity();
        char recLbl[128];
        snprintf(recLbl, sizeof(recLbl),
                 Tr("RECONNECT ONLINE SEAT  [%s] (%s)", "重新连接公网席位  [%s]（%s）"),
                 oid->resume.roomCode[0] ? oid->resume.roomCode : "ONLINE",
                 oid->resume.roomName[0] ? oid->resume.roomName : oid->resume.gameAddr);
        RECT recR = { x0, y, x1, y + UIS(54) };
        DrawMpButton(recR, recLbl, MP_ACT_RECONNECT_ONLINE, 0, 0, 0, UI_OK);
        y += UIS(54) + gap;
    }
    if (NetLanCanReconnect()) {
        const CoopLanProfile *prof = NetLanGetProfile();
        char recLbl[128];
        snprintf(recLbl, sizeof(recLbl),
                 Tr("RECONNECT LAN SEAT  (%s @ %s)", "重新连接局域网席位  （%s @ %s）"),
                 prof->resume.roomName[0] ? prof->resume.roomName : "LAN",
                 prof->resume.hostAddr);
        RECT recR = { x0, y, x1, y + UIS(54) };
        DrawMpButton(recR, recLbl, MP_ACT_RECONNECT_LAN, 0, 0, 0, UI_WARN);
        y += UIS(54) + gap;
    }

    /* Callsign input (shared display name for LAN & Online auth) */
    const CoopLanProfile *prof = NetLanGetProfile();
    RECT nameR = { x0, leftP.bottom - pad - UIS(54), x1, leftP.bottom - pad };
    DrawMpInputBox(nameR, Tr("OPERATOR CALLSIGN (CLICK TO EDIT)", "联机昵称（点击编辑）"),
                   prof->playerName, "OPERATOR", MP_FIELD_NAME, MP_ACT_EDIT_NAME, 0);

    /* Right summary dossier */
    int rx = rightP.left + pad, rw = (rightP.right - rightP.left) - pad * 2;
    int ry = rightP.top + pad;
    UiFitSettingLine((RECT){ rx, ry, rx + rw, ry + UIS(26) },
                     Tr("CO-OP CONTROLS", "联机操作"),
                     MP_ACCENT, -1);
    ry += UIS(32);

    const char *names[]={
        Tr("Rescue","扶起队友"),Tr("Drag / release","拖拽或放下"),Tr("Seal consent","同意封舱"),
        Tr("Recall / confirm","召回出资或确认"),Tr("Lock for 8 s","临时关门 8 秒"),Tr("Talk","按住说话"),
        Tr("Mute","静音"),Tr("Continue","继续深入"),Tr("Hold to extract","长按撤离")};
    int gapY=(rightP.bottom-pad-ry-UIS(50))/CK_TOTAL;
    for(int i=0;i<CK_TOTAL;i++){
        char label[144];snprintf(label,sizeof label,"%s     [ %s ]",names[i],captureKey==i?"...":CoopKeyLabel(i));
        DrawMpButton((RECT){rx,ry,rx+rw,ry+gapY-UIS(3)},label,MP_ACT_KEY,i,captureKey==i,0,MP_ACCENT);
        ry+=gapY;
    }
    UiFitSettingLine((RECT){rx,ry,rx+rw,ry+UIS(38)},Tr("Click to rebind  /  Esc to cancel","点击修改按键   Esc 取消"),MP_INK_DIM,0);
}

/* ==================== 2. LAN BROWSER PAGE ==================== */
static void DrawLanPage(void) {
    DrawHeaderAndStatus("LAN  /  ROOM BROWSER & DIRECT JOIN", "局域网  /  房间发现与直连", 1);
    int m = UIS(24);
    int top = UIS(68);
    int barH = UIS(38);

    RECT createR = { m, top, m + UIS(220), top + barH };
    RECT refreshR = { createR.right + UIS(12), top, createR.right + UIS(156), top + barH };
    DrawMpButton(createR, Tr("+ CREATE LAN ROOM", "+ 创建局域网房间"), MP_ACT_OPEN_CREATE, 0, 1, 0, MP_ACCENT);
    DrawMpButton(refreshR, Tr("REFRESH [F5]", "刷新列表 [F5]"), MP_ACT_REFRESH_LAN, 0, 0, 0, UI_INFO);

    const char *ipInfo=Tr("Select a room to join","点选房间即可加入");
    if (NetLanCanRestoreHostFloor())
        DrawMpButton((RECT){refreshR.right+UIS(12),top,winW-m,top+barH},Tr("RESUME HOST FLOOR","房主续开上次楼层"),MP_ACT_RESTORE_LAN_HOST,0,0,0,UI_WARN);
    else
    UiFitSettingLine((RECT){ refreshR.right + UIS(14), top, winW - m, top + barH }, ipInfo, MP_INK_DIM, 1);

    int listTop = top + barH + UIS(12);
    int listBot = winH - UIS(122);
    RECT listP = { m, listTop, winW - m, listBot };
    DrawMpFrame(listP, 0);

    RECT hdrR = { listP.left + UIS(10), listP.top + UIS(6), listP.right - UIS(10), listP.top + UIS(34) };
    BlendRectWin(hdrR.left, hdrR.top, hdrR.right, hdrR.bottom, MP_BG_CARD, 0.95f);
    UiFitSettingLine(hdrR,
                     Tr("ROOM  |  HOST  |  MODE  |  TIER  |  PLAYERS  |  VER  |  LOCK  |  PING",
                        "房间名  |  主机  |  模式  |  档位  |  人数  |  版本  |  密码  |  延迟"),
                     MP_ACCENT, -1);

    int rowTop = hdrR.bottom + UIS(6);
    int rowH = UIS(38);
    int visible = (listP.bottom - UIS(8) - rowTop) / rowH;
    if (visible < 1) visible = 1;
    int count = NetLanRoomCount();
    if (g_mp.roomScroll > count - visible) g_mp.roomScroll = count - visible;
    if (g_mp.roomScroll < 0) g_mp.roomScroll = 0;

    if (count == 0) {
        UiFitSettingLine((RECT){ listP.left + UIS(16), rowTop + UIS(18), listP.right - UIS(16), rowTop + UIS(54) },
                         Tr("Finding rooms... You can also paste an invite.",
                            "正在查找同一网络的房间，也可以粘贴房主邀请。"),
                         MP_INK_DIM, 0);
    } else {
        for (int v = 0; v < visible && (g_mp.roomScroll + v) < count; v++) {
            int i = g_mp.roomScroll + v;
            const NetLanDiscoveredRoom *rm = NetLanRoomAt(i);
            if (!rm) continue;
            RECT rr = { listP.left + UIS(10), rowTop + v * rowH, listP.right - UIS(10), rowTop + (v + 1) * rowH - UIS(4) };
            char line[220];
            snprintf(line, sizeof(line),
                     "%s  |  %s  |  %s  |  %s  |  %d/%d  |  %s  |  %s  |  %dms",
                     rm->roomName, rm->hostName,
                     rm->mode == COOP_MODE_ENDLESS ? Tr("ENDLESS", "无尽") : Tr("NORMAL", "普通"),
                     TierShortLabel(rm->tier),
                     rm->playerCount, rm->maxPlayers,
                     rm->versionMatch ? Tr("OK", "匹配") : Tr("DIFF", "异版"),
                     rm->hasPassword ? Tr("[PWD]", "[密码]") : Tr("OPEN", "公开"),
                     rm->pingMs);
            unsigned int col = !rm->versionMatch ? UI_DANGER : (rm->inMatch ? UI_WARN : MP_ACCENT);
            DrawMpButton(rr, line, MP_ACT_SELECT_ROOM, i, i == g_mp.selectedRoom, 0, col);
        }
    }

    int dirTop = listBot + UIS(10);
    int dirBot = winH - UIS(46);
    int dirW = winW - m * 2;
    int ipW = dirW * 44 / 100;
    int pwW = dirW * 32 / 100;
    RECT ipR = { m, dirTop, m + ipW, dirBot };
    RECT pwR = { ipR.right + UIS(10), dirTop, ipR.right + UIS(10) + pwW, dirBot };
    RECT joinR = { pwR.right + UIS(10), dirTop, winW - m, dirBot };

    ipR.right-=UIS(100);
    DrawMpButton((RECT){ipR.right+UIS(4),dirTop,ipR.right+UIS(100),dirBot},Tr("Paste","粘贴"),MP_ACT_PASTE,0,0,0,MP_ACCENT);
    DrawMpInputBox(ipR, Tr("Invitation or IP","邀请或 IP 地址"),
                   g_mp.directIp, Tr("Ctrl+V","按 Ctrl+V 粘贴"), MP_FIELD_IP, MP_ACT_EDIT_IP, 0);
    DrawMpInputBox(pwR, Tr("ROOM PASSWORD (OPTIONAL)", "房间密码（无密码留空）"),
                   g_mp.joinPass, Tr("None", "无"), MP_FIELD_JOIN_PASS, MP_ACT_EDIT_JOIN_PASS, 1);
    DrawMpButton(joinR, Tr("JOIN ROOM [ENTER]", "直连加入 [回车]"),
                 MP_ACT_DIRECT_JOIN, 0, 1, 0, UI_OK);
}

/* ==================== 3. ONLINE DIRECTORY & ROOM CODE PAGE (C3) ==================== */
static void DrawOnlinePage(void) {
    DrawHeaderAndStatus("ONLINE  /  DIRECTORY, ROOM CODE & DEDICATED SERVERS",
                        "公网联机  /  区域目录、房间码与公开房间", 1);
    int m = UIS(22);
    int top = UIS(66);
    int auth = NetOnlineIsAuthenticated();
    const OnlineClientIdentity *oid = NetOnlineGetIdentity();

    /* Row 1: Directory server address + Auth status + Create / Refresh */
    int row1H = UIS(42);
    int dirW = (winW - m * 2) * 34 / 100;
    RECT dirR = { m, top, m + dirW, top + row1H };
    RECT connR = { dirR.right + UIS(8), top, dirR.right + UIS(136), top + row1H };
    RECT createR = { connR.right + UIS(10), top, connR.right + UIS(216), top + row1H };
    RECT refR = { createR.right + UIS(8), top, winW - m, top + row1H };

    DrawMpInputBox(dirR, Tr("DIRECTORY SERVER (IP:PORT)", "区域目录服务器地址"),
                   oid->directoryAddr, "127.0.0.1:26300", MP_FIELD_DIR_ADDR, MP_ACT_EDIT_DIR_ADDR, 0);
    DrawMpButton(connR, auth ? Tr("RE-AUTH", "已认证") : Tr("CONNECT", "连接认证"),
                 MP_ACT_CONNECT_DIR, 0, auth, 0, auth ? UI_OK : UI_WARN);
    DrawMpButton(createR, Tr("+ CREATE ONLINE ROOM", "+ 创建公网房（默认私密）"),
                 MP_ACT_ONLINE_CREATE, 0, 1, !auth, UI_OK);
    DrawMpButton(refR, Tr("REFRESH PUBLIC [F5]", "刷新公开房 [F5]"),
                 MP_ACT_ONLINE_REFRESH, 0, 0, !auth, UI_INFO);

    /* Row 2: 5-Way Public Room Filter Bar (Region / Ping / Mode / Tier / Open Slots) */
    int fTop = top + row1H + UIS(8);
    int fH = UIS(32);
    int fGap = UIS(6);
    int fW = (winW - m * 2 - fGap * 4) / 5;
    char fLbl[64];

    snprintf(fLbl, sizeof(fLbl), Tr("REGION: %s", "地区：%s"),
             NetOnlineRegionLabel(g_mp.filterRegion, g_lang == LANG_ZH));
    DrawMpButton((RECT){ m, fTop, m + fW, fTop + fH }, fLbl, MP_ACT_FILTER_REGION, 0,
                 g_mp.filterRegion != NET_REGION_ALL, 0, MP_ACCENT);

    if (kPingLimits[g_mp.filterPingIdx] == 0) snprintf(fLbl, sizeof(fLbl), "%s", Tr("PING: ANY", "延迟：不限"));
    else snprintf(fLbl, sizeof(fLbl), Tr("PING: <%dms", "延迟：<%dms"), kPingLimits[g_mp.filterPingIdx]);
    DrawMpButton((RECT){ m + (fW + fGap), fTop, m + fW * 2 + fGap, fTop + fH }, fLbl, MP_ACT_FILTER_PING, 0,
                 g_mp.filterPingIdx > 0, 0, MP_ACCENT);

    const char *mNamesEn[3] = { "ALL", "NORMAL", "ENDLESS" };
    const char *mNamesZh[3] = { "全部", "普通", "无尽" };
    snprintf(fLbl, sizeof(fLbl), Tr("MODE: %s", "模式：%s"),
             g_lang == LANG_ZH ? mNamesZh[g_mp.filterMode] : mNamesEn[g_mp.filterMode]);
    DrawMpButton((RECT){ m + (fW + fGap) * 2, fTop, m + fW * 3 + fGap * 2, fTop + fH }, fLbl, MP_ACT_FILTER_MODE, 0,
                 g_mp.filterMode != 0, 0, MP_ACCENT);

    if (g_mp.filterTier == 0) snprintf(fLbl, sizeof(fLbl), "%s", Tr("TIER: ALL", "档位：全部"));
    else snprintf(fLbl, sizeof(fLbl), Tr("TIER: %s", "档位：%s"), TierShortLabel((CoopTier)(g_mp.filterTier - 1)));
    DrawMpButton((RECT){ m + (fW + fGap) * 3, fTop, m + fW * 4 + fGap * 3, fTop + fH }, fLbl, MP_ACT_FILTER_TIER, 0,
                 g_mp.filterTier != 0, 0, g_mp.filterTier ? ThreatTierColor(g_mp.filterTier - 1) : MP_ACCENT);

    snprintf(fLbl, sizeof(fLbl), "%s",
             g_mp.filterOnlySlot ? Tr("SLOTS: OPEN ONLY", "空位：仅看有空位")
                                 : Tr("SLOTS: SHOW ALL", "空位：显示全部"));
    DrawMpButton((RECT){ m + (fW + fGap) * 4, fTop, winW - m, fTop + fH }, fLbl, MP_ACT_FILTER_SLOT, 0,
                 g_mp.filterOnlySlot, 0, UI_OK);

    /* Public Room Browser Table */
    int listTop = fTop + fH + UIS(8);
    int listBot = winH - UIS(120);
    RECT listP = { m, listTop, winW - m, listBot };
    DrawMpFrame(listP, 0);

    RECT hdrR = { listP.left + UIS(10), listP.top + UIS(6), listP.right - UIS(10), listP.top + UIS(32) };
    BlendRectWin(hdrR.left, hdrR.top, hdrR.right, hdrR.bottom, MP_BG_CARD, 0.95f);
    UiFitSettingLine(hdrR,
                     Tr("ROOM  |  CODE  |  REGION  |  MODE  |  TIER  |  PLAYERS  |  PING  |  ACCESS",
                        "公开房间  |  房间码  |  地区  |  模式  |  档位  |  人数  |  延迟  |  状态"),
                     UI_OK, -1);

    int rowTop = hdrR.bottom + UIS(6);
    int rowH = UIS(36);
    int visible = (listP.bottom - UIS(8) - rowTop) / rowH;
    if (visible < 1) visible = 1;
    int count = NetOnlineListCount();
    if (g_mp.onlineScroll > count - visible) g_mp.onlineScroll = count - visible;
    if (g_mp.onlineScroll < 0) g_mp.onlineScroll = 0;

    if (!auth) {
        UiFitSettingLine((RECT){ listP.left + UIS(16), rowTop + UIS(18), listP.right - UIS(16), rowTop + UIS(54) },
                         Tr("Not connected to Online Directory. Click CONNECT above (Single-player & LAN work offline).",
                            "尚未连接公网区域目录。点击上方连接认证（公网离线时单机与局域网照常可用）。"),
                         MP_INK_DIM, 0);
    } else if (count == 0) {
        UiFitSettingLine((RECT){ listP.left + UIS(16), rowTop + UIS(18), listP.right - UIS(16), rowTop + UIS(54) },
                         Tr("No public rooms match filters. Rooms default to Private - join by Room Code below or Create one.",
                            "暂无符合筛选条件的公开房间。公网房默认不公开，可在下方输入 6 位房间码加入或创建新房。"),
                         MP_INK_DIM, 0);
    } else {
        for (int v = 0; v < visible && (g_mp.onlineScroll + v) < count; v++) {
            int i = g_mp.onlineScroll + v;
            const NetOnlineListedRoom *rm = NetOnlineListAt(i);
            if (!rm) continue;
            RECT rr = { listP.left + UIS(10), rowTop + v * rowH, listP.right - UIS(10), rowTop + (v + 1) * rowH - UIS(4) };
            char line[220];
            snprintf(line, sizeof(line),
                     "%s  |  %s  |  %s  |  %s  |  %s  |  %d/%d  |  %dms  |  %s",
                     rm->info.roomName, rm->info.roomCode,
                     NetOnlineRegionCode((NetOnlineRegion)rm->info.region),
                     rm->info.mode == COOP_MODE_ENDLESS ? Tr("ENDLESS", "无尽") : Tr("NORMAL", "普通"),
                     TierShortLabel((CoopTier)rm->info.tier),
                     (int)rm->info.playerCount, (int)rm->info.maxPlayers,
                     rm->pingMs,
                     rm->info.inMatch ? Tr("IN MATCH", "对局中")
                                      : (rm->info.hasPassword ? Tr("[PWD]", "[密码]") : Tr("OPEN", "公开")));
            unsigned int col = !rm->versionMatch ? UI_DANGER : (rm->info.inMatch ? UI_WARN : UI_OK);
            DrawMpButton(rr, line, MP_ACT_SELECT_ONLINE_ROOM, i, i == g_mp.selectedOnlineRoom, 0, col);
        }
    }

    /* Bottom Room Code Join Strip */
    int codeTop = listBot + UIS(10);
    int codeBot = winH - UIS(46);
    int totalW = winW - m * 2;
    int cW = totalW * 34 / 100;
    int pwW = totalW * 34 / 100;
    RECT codeR = { m, codeTop, m + cW, codeBot };
    RECT pwR = { codeR.right + UIS(10), codeTop, codeR.right + UIS(10) + pwW, codeBot };
    RECT joinR = { pwR.right + UIS(10), codeTop, winW - m, codeBot };

    DrawMpInputBox(codeR, Tr("6-CHAR ROOM CODE (PRIVATE / PUBLIC)", "输入 6 位房间码（私密/公开通用）"),
                   g_mp.joinRoomCode, "A7K9M2", MP_FIELD_ROOM_CODE, MP_ACT_EDIT_ROOM_CODE, 0);
    DrawMpInputBox(pwR, Tr("PRIVATE PASSWORD (IF REQUIRED)", "私密口令（无口令留空）"),
                   g_mp.joinOnlinePass, Tr("None", "无"), MP_FIELD_ONLINE_PW, MP_ACT_EDIT_ONLINE_PW, 1);
    DrawMpButton(joinR, Tr("JOIN BY CODE [ENTER]", "按房间码加入 [回车]"),
                 MP_ACT_ONLINE_JOIN_CODE, 0, 1, !auth, UI_OK);
}

/* ==================== 4. SHARED CREATE / EDIT RULES PAGE ==================== */
static void DrawCreatePage(void) {
    int online = (g_mp.trans == MP_TRANS_ONLINE);
    DrawHeaderAndStatus(g_mp.createEditMode ? "ROOM RULES  /  EDIT"
                                            : (online ? "CREATE ONLINE DEDICATED ROOM" : FriendMode()?"CREATE FRIEND ROOM":"CREATE LAN ROOM"),
                        g_mp.createEditMode ? "修改房间公共规则（清空全队准备）"
                                            : (online ? "创建公网专服房间（默认不公开）" : FriendMode()?"创建好友房":"创建局域网房间"), 1);
    int m = UIS(24);
    int top = UIS(68);
    int bot = winH - UIS(46);
    int splitX = winW * 60 / 100;

    RECT leftP = { m, top, splitX - UIS(10), bot };
    RECT rightP = { splitX + UIS(10), top, winW - m, bot };
    DrawMpFrame(leftP, 1);
    DrawMpFrame(rightP, 0);

    int pad = UIS(14);
    int x0 = leftP.left + pad, x1 = leftP.right - pad;
    int w = x1 - x0;
    int y = leftP.top + pad;

    /* 1. Mode cards */
    UiFitSettingLine((RECT){ x0, y, x1, y + UIS(20) }, Tr("1. GAME MODE", "1. 游戏模式"), MP_ACCENT, -1);
    y += UIS(22);
    int cardW = (w - UIS(10)) / 2;
    int modeH = UIS(48);
    DrawMpButton((RECT){ x0, y, x0 + cardW, y + modeH },
                 Tr("NORMAL (8 FLOORS)", "普通模式（8 层撤离）"),
                 MP_ACT_MODE_NORMAL, 0, g_mp.draftMode == COOP_MODE_NORMAL, 0, UI_OK);
    DrawMpButton((RECT){ x0 + cardW + UIS(10), y, x1, y + modeH },
                 Tr("ENDLESS (5F NODES)", "无尽模式（每 5 层节点）"),
                 MP_ACT_MODE_ENDLESS, 0, g_mp.draftMode == COOP_MODE_ENDLESS, 0, UI_WARN);
    y += modeH + UIS(8);

    if (g_mp.endlessBannerOpen && g_mp.draftMode == COOP_MODE_ENDLESS) {
        RECT warnR = { x0, y, x1, y + UIS(26) };
        BlendRectWin(warnR.left, warnR.top, warnR.right, warnR.bottom, 0x002B1F10u, 0.96f);
        FrameRectWin(warnR.left, warnR.top, warnR.right, warnR.bottom, UI_WARN, 0.95f, 1);
        UiFitSettingLine(warnR,
                         Tr("Endless Notice: Continuous depth scaling; extract or push deeper every 5 floors.",
                            "无尽提示：深度独立加压，第 5/10/15... 层可选择兑现离队或继续！"),
                         UI_WARN, 0);
        y += UIS(30);
    }

    /* 2. Locked Tier I-IV */
    UiFitSettingLine((RECT){ x0, y, x1, y + UIS(20) }, Tr("2. LOCKED THREAT TIER (DEFAULT II)", "2. 锁定威胁档位（默认 II 档）"), MP_ACCENT, -1);
    y += UIS(22);
    int tierW = (w - UIS(24)) / 4;
    int tierH = UIS(40);
    for (int t = 0; t < COOP_TIER_COUNT; t++) {
        RECT tr = { x0 + t * (tierW + UIS(8)), y, x0 + t * (tierW + UIS(8)) + tierW, y + tierH };
        DrawMpButton(tr, ((const char*[]){"I","II","III","IV"})[t], MP_ACT_SET_TIER, t,
                     (int)g_mp.draftTier == t, 0, ThreatTierColor(t));
    }
    y += tierH + UIS(10);

    /* 3. Max players 2 / 3 / 4 */
    UiFitSettingLine((RECT){ x0, y, x1, y + UIS(20) }, Tr("3. SQUAD CAPACITY (2 - 4)", "3. 人数上限（2 - 4 人）"), MP_ACCENT, -1);
    y += UIS(22);
    int capW = (w - UIS(16)) / 3;
    int capH = UIS(36);
    for (int p = 2; p <= 4; p++) {
        int i = p - 2;
        char lbl[32];
        snprintf(lbl, sizeof(lbl), Tr("%d PLAYERS", "%d 人小队"), p);
        RECT pr = { x0 + i * (capW + UIS(8)), y, x0 + i * (capW + UIS(8)) + capW, y + capH };
        int capLocked=0;
        if(g_mp.createEditMode) {
            const NetRosterSync *rs=online?&NetOnlineGetRoster()->base:NetLanGetRoster();
            for(int seat=p;seat<COOP_MAX_PLAYERS;seat++)
                if(rs->seats[seat].active && rs->seats[seat].seat!=COOP_SEAT_EMPTY) capLocked=1;
        }
        DrawMpButton(pr, lbl, MP_ACT_SET_MAXP, p, g_mp.draftMaxPlayers == p, capLocked, MP_ACCENT);
    }
    y += capH + UIS(10);

    /* 4. Online-specific visibility (Default Private) + Region */
    if (online && !g_mp.createEditMode) {
        int visH = UIS(36);
        char regLbl[64];
        snprintf(regLbl, sizeof(regLbl), Tr("REGION: %s", "专服地区：%s"),
                 NetOnlineRegionLabel(g_mp.draftRegion, g_lang == LANG_ZH));
        DrawMpButton((RECT){ x0, y, x0 + cardW, y + visH },
                     g_mp.draftPublic ? Tr("VISIBILITY: PUBLIC LIST", "公开状态：公开列表可见")
                                      : Tr("VISIBILITY: PRIVATE (DEFAULT)", "公开状态：默认私密（仅房间码）"),
                     MP_ACT_TOGGLE_CREATE_PUBLIC, 0, g_mp.draftPublic, 0, g_mp.draftPublic ? UI_OK : MP_ACCENT);
        DrawMpButton((RECT){ x0 + cardW + UIS(10), y, x1, y + visH },
                     regLbl, MP_ACT_CYCLE_CREATE_REGION, 0, 0, 0, UI_INFO);
        y += visH + UIS(10);
    }

    /* Room name & optional password */
    int inpH = UIS(46);
    DrawMpInputBox((RECT){ x0, y, x0 + cardW, y + inpH }, Tr("ROOM NAME", "房间名称"),
                   g_mp.draftRoomName, online ? "CANITY ONLINE" : "CANITY LAN",
                   MP_FIELD_ROOM_NAME, MP_ACT_EDIT_ROOM_NAME, 0);
    if(FriendMode())UiFitSettingLine((RECT){x0+cardW+UIS(10),y,x1,y+inpH},Tr("Private / Approval required","私密房间 · 逐人批准"),MP_ACCENT,0);
    else DrawMpInputBox((RECT){ x0 + cardW + UIS(10), y, x1, y + inpH }, Tr("PASSWORD (OPTIONAL)", "房间密码（可选）"),
                   g_mp.draftRoomPass, g_mp.createEditMode ? Tr("Blank: keep current", "留空保持原密码") : Tr("Leave empty","留空则无密码"),
                   MP_FIELD_ROOM_PASS, MP_ACT_EDIT_ROOM_PASS, 1);

    /* Right summary panel */
    int rx = rightP.left + pad, rw = (rightP.right - rightP.left) - pad * 2;
    int ry = rightP.top + pad;
    CoopTierSpec spec = CoopGetTierSpec(g_mp.draftTier);
    CoopPartyBudget bud = CoopGetPartyBudget(g_mp.draftMaxPlayers);

    UiFitSettingLine((RECT){ rx, ry, rx + rw, ry + UIS(24) },
                     Tr("RISK & REWARD SUMMARY", "风险与收益摘要"), MP_ACCENT, -1);
    ry += UIS(30);

    char lines[6][140];
    snprintf(lines[0], sizeof(lines[0]), Tr("Path: %s  |  Mode: %s", "连接：%s  |  模式：%s"),
             online ? Tr("Online Dedicated", "公网独立专服") : Tr("LAN Listen Host", "局域网监听主机"),
             g_mp.draftMode == COOP_MODE_ENDLESS ? Tr("Endless (5F)", "无尽（5层节点）") : Tr("Normal (8F)", "普通（8层）"));
    snprintf(lines[1], sizeof(lines[1]), Tr("Locked Tier: %s  (P: %.2f - %.2f / 18)",
                                            "锁定档位：%s（压力 %.2f - %.2f / 18）"),
             TierShortLabel(g_mp.draftTier),
             (double)spec.lowerFixed1000 / 1000.0,
             (double)(spec.lowerFixed1000 + (spec.upperFixed1000 - spec.lowerFixed1000) * 9 / 10) / 1000.0);
    snprintf(lines[2], sizeof(lines[2]), Tr("Extract Net Mul: x%.2f  |  Defeat Refund: %d%%",
                                            "撤离净收益：x%.2f  |  失败未花本金返还：%d%%"),
             (double)spec.extractMulFixed1000 / 1000.0, spec.deathRefundPct);
    snprintf(lines[3], sizeof(lines[3]), Tr("Gold Pool: x%.2f  |  Supplies: x%.2f  |  Chasers: %d",
                                            "公共金币池：x%.2f  |  补给：x%.2f  |  追击上限：%d"),
             (double)bud.goldPoolMulFixed1000 / 1000.0, (double)bud.supplyMulFixed1000 / 1000.0, bud.activeChaserCap);
    snprintf(lines[4], sizeof(lines[4]), "%s",
             online
             ? Tr("Dedicated Server: Leaving migrates manager; room never closes. Ledger is server-side.",
                  "专服托管：创房者离开自动转移管理权，不会关房；余额与结算由服务端权威记录。")
             : Tr("LAN Host: Runs inside host process; host exit saves safe checkpoint locally.",
                  "局域网主机：由房主进程权威演算；房主退出时自动保存最近安全点。"));
    snprintf(lines[5], sizeof(lines[5]), "%s",
             g_mp.createEditMode
             ? Tr("Saving rules clears all ready flags & bumps configVersion.", "保存规则将清空全队准备并递增规则版本号。")
             : Tr("Start: 2-4 players all ready -> 5s countdown + map digest verify.", "开局：2-4人全准备后启动 5 秒倒计时并校验地图摘要。"));

    for (int i = 0; i < 6; i++) {
        unsigned int col = (i == 1) ? ThreatTierColor((int)g_mp.draftTier) :
                           (i == 2) ? UI_GOLD : (i == 5 ? UI_WARN : MP_INK);
        UiFitSettingLine((RECT){ rx, ry, rx + rw, ry + UIS(34) }, lines[i], col,-1);
        ry += UIS(40);
    }

    RECT okR = { rx, rightP.bottom - pad - UIS(48), rx + rw, rightP.bottom - pad };
    DrawMpButton(okR,
                 g_mp.createEditMode ? Tr("APPLY RULES [ENTER]", "保存规则并返回 [回车]")
                                     : (online ? Tr("ALLOCATE ONLINE ROOM [ENTER]", "创建公网专服房 [回车]")
                                               : FriendMode()?Tr("CREATE INVITE [ENTER]","生成邀请码 [回车]"):Tr("HOST LAN LOBBY [ENTER]", "创建局域网准备室 [回车]")),
                 MP_ACT_CONFIRM_CREATE, 0, 1, 0, UI_OK);
}

/* ==================== 5. SHARED LOBBY PAGE (LAN + ONLINE) ==================== */
static void DrawLobbyPage(void) {
    int online = (g_mp.trans == MP_TRANS_ONLINE) || NetOnlineInRoom();
    const NetOnlineRoster *ors = NetOnlineGetRoster();
    const NetRosterSync *rs = online ? &ors->base : NetLanGetRoster();
    int isManager = online ? NetOnlineIsManager() : (NetLanGetRole() == NET_ROLE_HOST);
    int localPid = online ? NetOnlineGetLocalPid() : NetLanGetLocalPid();
    int myBank = online ? NetOnlineServerBankGold() : NetLanGetProfile()->bankGold;
    int verifying = online ? (NetOnlineGetState() == ONLINE_STATE_VERIFYING)
                           : (NetLanGetPhase() == NET_PHASE_VERIFYING);

    DrawHeaderAndStatus(online ? "ONLINE COOP LOBBY  /  DEDICATED SERVER" : "LAN COOP LOBBY  /  PREPARATION",
                        online ? "公网准备室（独立专服托管）" : "局域网准备室", 0);

    int m = UIS(20);
    int top = UIS(66);

    /* Room Info Banner (Shows 6-char Room Code + Region + Visibility in Online mode) */
    int infoH = UIS(36);
    RECT infoR = { m, top, winW - m, top + infoH };
    BlendRectWin(infoR.left, infoR.top, infoR.right, infoR.bottom, MP_BG_CARD, 0.96f);
    FrameRectWin(infoR.left, infoR.top, infoR.right, infoR.bottom, online ? UI_OK : MP_EDGE, 0.95f, 1);

    char hdrLine[240];
    if (online) {
        snprintf(hdrLine, sizeof(hdrLine),
                 Tr("CODE: %s  |  %s  |  %s  |  %s  |  %s  |  PING %dms  |  CFG v%u",
                    "房间码：%s  |  %s  |  %s  |  %s  |  %s  |  延迟 %dms  |  规则 v%u"),
                 ors->roomCode[0] ? ors->roomCode : "------",
                 rs->roomName[0] ? rs->roomName : "ONLINE",
                 NetOnlineRegionCode((NetOnlineRegion)ors->region),
                 ors->isPublic ? Tr("PUBLIC", "公开") : Tr("PRIVATE", "私密"),
                 rs->mode == COOP_MODE_ENDLESS ? Tr("ENDLESS", "无尽") : Tr("NORMAL 8F", "普通 8层"),
                 NetOnlineLastRttMs(),
                 (unsigned int)rs->configVersion);
    } else if(FriendMode()){
        FriendHeader(&infoR,hdrLine,sizeof hdrLine);
    } else if (NetLanGetRole() == NET_ROLE_HOST) {
        char ips[8][32];int n=NetLanAddresses(ips,8);
        int x=infoR.right-UIS(158);
        DrawMpButton((RECT){x,infoR.top,infoR.right,infoR.bottom},
            (int)(copiedUntil-NetNowMs())>0?Tr("Copied","已复制"):Tr("Copy invite","复制邀请"),
            MP_ACT_COPY,0,0,!n,MP_ACCENT);
        infoR.right=x-UIS(10);
        if(n>1){
            x=infoR.right-UIS(170);
            DrawMpButton((RECT){x,infoR.top,infoR.right,infoR.bottom},ips[lanAdapter%n],MP_ACT_ADAPTER,0,0,0,UI_OK);
            infoR.right=x-UIS(10);
        }
        snprintf(hdrLine,sizeof hdrLine,"%s   /   %s   /   %s",rs->roomName,
            rs->mode==COOP_MODE_ENDLESS?Tr("Endless","无尽"):Tr("Normal","普通"),
            n>1?Tr("Click IP to switch","点击地址切换网卡"):n?Tr("Share with LAN friends","邀请同网络的朋友"):Tr("No LAN address","未找到局域网地址"));
    } else {
        snprintf(hdrLine, sizeof(hdrLine),
                 Tr("LAN ROOM: %s  |  CLIENT (PING %dms)  |  %s  |  %s  |  CFG v%u",
                    "局域网房：%s  |  客户端（延迟 %dms） |  %s  |  %s  |  规则 v%u"),
                 rs->roomName[0] ? rs->roomName : "LAN",
                 NetLanLastRttMs(),
                 rs->mode == COOP_MODE_ENDLESS ? Tr("ENDLESS", "无尽") : Tr("NORMAL 8F", "普通 8层"),
                 rs->hasPassword ? Tr("PASSWORD", "有密码") : Tr("OPEN", "公开"),
                 (unsigned int)rs->configVersion);
    }
    UiFitSettingLine((RECT){ infoR.left + UIS(10), infoR.top + UIS(2), infoR.right - UIS(10), infoR.bottom - UIS(2) },
                     hdrLine, MP_INK_TITLE, -1);

    /* 4 Physical Character Portrait Stands */
    int stageTop = infoR.bottom + UIS(12);
    int stageH = winH * 41 / 100;
    if (stageH < UIS(175)) stageH = UIS(175);
    int gap = UIS(12);
    int standW = (winW - m * 2 - gap * 3) / 4;
    int mgrPid = online ? ors->managerPid : rs->hostPid;

    for (int i = 0; i < COOP_MAX_PLAYERS; i++) {
        RECT sr = { m + i * (standW + gap), stageTop, m + i * (standW + gap) + standW, stageTop + stageH };
        const NetRosterSeat *s = &rs->seats[i];
        int slotLocked = (i >= (int)rs->maxPlayers);
        int isMe = (i == localPid);
        int occupied = (!slotLocked && s->active && s->seat != COOP_SEAT_EMPTY);

        unsigned int bg = slotLocked ? MP_BG_LOCKED : (isMe ? MP_BG_SEL : MP_BG_PANEL);
        unsigned int edge = slotLocked ? MP_EDGE_DIM :
                            (occupied && s->ready ? UI_OK : (isMe ? MP_EDGE_HOT : MP_EDGE));
        BlendRectWin(sr.left, sr.top, sr.right, sr.bottom, bg, 0.96f);
        FrameRectWin(sr.left, sr.top, sr.right, sr.bottom, edge, 0.95f, (isMe || (occupied && s->ready)) ? 2 : 1);
        UiCornerMarks(sr.left, sr.top, sr.right, sr.bottom);

        char topTag[72];
        if (slotLocked) {
            snprintf(topTag, sizeof(topTag), Tr("SLOT %d  [CLOSED]", "席位 %d  [未开放]"), i + 1);
        } else if (!occupied) {
            snprintf(topTag, sizeof(topTag), Tr("SLOT %d  [EMPTY]", "席位 %d  [空位]"), i + 1);
        } else {
            snprintf(topTag, sizeof(topTag), "#%d %s%s%s", i + 1,
                     s->name[0] ? s->name : "AGENT",
                     i == mgrPid ? (online ? Tr(" [MGR]", " [管理]") : Tr(" [HOST]", " [主机]")) : "",
                     isMe ? Tr(" (YOU)", " (你)") : "");
        }
        UiFitSettingLine((RECT){ sr.left + UIS(6), sr.top + UIS(6), sr.right - UIS(6), sr.top + UIS(28) },
                         topTag, occupied ? MP_INK_TITLE : MP_INK_DIM, 0);

        int pCenterY = sr.top + stageH * 43 / 100;
        if (occupied) {
            int h = (sr.bottom - UIS(76)) - (sr.top + UIS(28));
            if (h > sr.right - sr.left - UIS(14)) h = sr.right - sr.left - UIS(14);
            int cx = (sr.left + sr.right) / 2;
            int cy = (sr.top + UIS(28) + sr.bottom - UIS(76)) / 2;
            if (h >= 4) FriendPreview((int)(s->role & 3u),
                (RECT){cx-h/2,cy-h/2,cx+h/2,cy+h/2}, -22.f,.94f,0,0.f);
        } else {
            UiFitSettingLine((RECT){ sr.left + UIS(16), pCenterY - UIS(14), sr.right - UIS(16), pCenterY + UIS(14) },
                             slotLocked ? "---" : Tr("WAITING...", "等待加入..."), MP_INK_DIM, 0);
        }

        if (occupied) {
            char roleLine[64], stakeLine[64], stateLine[64];
            snprintf(roleLine, sizeof(roleLine), "%s", ProtocolRoleName((int)(s->role & 3u)));
            snprintf(stakeLine, sizeof(stakeLine), Tr("STAKE: %dG", "携带本金：%dG"),
                     CoopPrincipalForIndex((int)s->principalIndex));
            unsigned int stCol = MP_INK_DIM;
            if (s->seat == COOP_SEAT_DISCONNECTED) {
                snprintf(stateLine, sizeof(stateLine), Tr("OFFLINE (%.0fs)", "掉线保留 (%.0fs)"),
                         (double)s->disconnectRemainS);
                stCol = UI_WARN;
            } else if (s->ready) {
                snprintf(stateLine, sizeof(stateLine), "%s", Tr("READY", "已准备"));
                stCol = UI_OK;
            } else {
                snprintf(stateLine, sizeof(stateLine), "%s", Tr("NOT READY", "未准备"));
                stCol = UI_WARN;
            }

            UiFitSettingLine((RECT){ sr.left + UIS(6), sr.bottom - UIS(74), sr.right - UIS(6), sr.bottom - UIS(52) },
                             roleLine, MP_ACCENT, 0);
            UiFitSettingLine((RECT){ sr.left + UIS(6), sr.bottom - UIS(50), sr.right - UIS(6), sr.bottom - UIS(30) },
                             stakeLine, UI_GOLD, 0);
            RECT badge = { sr.left + UIS(10), sr.bottom - UIS(28), sr.right - UIS(10), sr.bottom - UIS(6) };
            BlendRectWin(badge.left, badge.top, badge.right, badge.bottom, MP_BG_CARD, 0.95f);
            FrameRectWin(badge.left, badge.top, badge.right, badge.bottom, stCol, 0.95f, 1);
            UiFitSettingLine(badge, stateLine, stCol, 0);
        }
    }

    /* Locked Tier + Pressure Gauge (P / 18) */
    int metTop = stageTop + stageH + UIS(10);
    int metH = UIS(44);
    RECT metR = { m, metTop, winW - m, metTop + metH };
    BlendRectWin(metR.left, metR.top, metR.right, metR.bottom, MP_BG_PANEL, 0.96f);
    FrameRectWin(metR.left, metR.top, metR.right, metR.bottom, ThreatTierColor((int)rs->tier), 0.95f, 1);

    float pVal = (float)rs->pressureFixed1000 / 1000.0f;
    float pFrac = pVal / 18.0f;
    if (pFrac < 0.0f) pFrac = 0.0f;
    if (pFrac > 1.0f) pFrac = 1.0f;
    char pTxt[140];
    snprintf(pTxt, sizeof(pTxt),
             Tr("LOCKED TIER: %s   |   PRESSURE: %.2f / 18   (INTRA-TIER ONLY)",
                "锁定档位：%s   |   综合压力：%.2f / 18   （仅档内微调，绝不跨档）"),
             TierShortLabel((CoopTier)rs->tier), (double)pVal);
    UiFitSettingLine((RECT){ metR.left + UIS(12), metR.top + UIS(4), metR.right - UIS(12), metR.top + UIS(22) },
                     pTxt, ThreatTierColor((int)rs->tier), -1);
    UiBar(metR.left + UIS(12), metR.top + UIS(27), (metR.right - metR.left) - UIS(24), UIS(10),
          pFrac, (int)rs->tier >= 3 ? UI_BAR_DANGER : ((int)rs->tier == 2 ? UI_BAR_WARN : UI_BAR_NORMAL),
          ThreatTierColor((int)rs->tier));

    /* Countdown / Verify Banner */
    int ctrlTop = metR.bottom + UIS(8);
    if (rs->countdownActive || verifying) {
        RECT cdR = { m, ctrlTop, winW - m, ctrlTop + UIS(28) };
        BlendRectWin(cdR.left, cdR.top, cdR.right, cdR.bottom, 0x00261742u, 0.98f);
        FrameRectWin(cdR.left, cdR.top, cdR.right, cdR.bottom, UI_WARN, 0.98f, 2);
        char cdTxt[96];
        if (verifying) {
            snprintf(cdTxt, sizeof(cdTxt), "%s",
                     Tr("VERIFYING FLOOR DIGEST & SERVER LEDGER BEFORE CHARGING...",
                        "正在全队校验地图摘要与账本（通过后才扣款）..."));
        } else {
            snprintf(cdTxt, sizeof(cdTxt),
                     Tr("LAUNCHING IN %.1f s ... (UNREADY OR LEAVE ABORTS)",
                        "即将开始：%.1f 秒 ...（取消准备或离开立即中止）"),
                     (double)rs->countdownSec);
        }
        UiFitSettingLine(cdR, cdTxt, UI_WARN, 0);
        ctrlTop = cdR.bottom + UIS(8);
    }

    /* Row 1: Stake chips (0 / 150 / 350 / 650 / 1000 / 1500G) */
    int stakeRowH = UIS(34);
    int curStakeIdx = (localPid >= 0 && localPid < COOP_MAX_PLAYERS)
                      ? (int)rs->seats[localPid].principalIndex
                      : (online ? NetOnlineGetIdentity()->preferredPrincipal : NetLanGetProfile()->preferredPrincipal);
    int lblW = UIS(130);
    UiFitSettingLine((RECT){ m, ctrlTop, m + lblW, ctrlTop + stakeRowH },
                     Tr("BRING PRINCIPAL:", "携带本金档位："), UI_GOLD, -1);
    int chipGap = UIS(6);
    int chipW = (winW - m * 2 - lblW - chipGap * 5) / 6;
    for (int k = 0; k < 6; k++) {
        int amt = CoopPrincipalForIndex(k);
        char cLbl[24];
        snprintf(cLbl, sizeof(cLbl), "%dG", amt);
        RECT cr = { m + lblW + k * (chipW + chipGap), ctrlTop,
                    m + lblW + k * (chipW + chipGap) + chipW, ctrlTop + stakeRowH };
        DrawMpButton(cr, cLbl, MP_ACT_LOBBY_STAKE, k, k == curStakeIdx, amt > myBank, UI_GOLD);
    }

    /* Row 2: Main lobby actions */
    int actTop = ctrlTop + stakeRowH + UIS(8);
    int actH = UIS(40);
    int btnCount = 4 + (isManager ? 2 : 0) + (online && isManager ? 1 : 0);
    int btnGap = UIS(6);
    int btnW = (winW - m * 2 - btnGap * (btnCount - 1)) / btnCount;
    int bx = m;

    DrawMpButton((RECT){ bx, actTop, bx + btnW, actTop + actH },
                 Tr("CHOOSE ROLE", "选择角色"), MP_ACT_LOBBY_ROLE, 0, 0, 0, MP_ACCENT);
    bx += btnW + btnGap;

    int amReady = (localPid >= 0 && localPid < COOP_MAX_PLAYERS && rs->seats[localPid].ready);
    DrawMpButton((RECT){ bx, actTop, bx + btnW, actTop + actH },
                 amReady ? Tr("CANCEL READY", "取消准备") : Tr("READY UP", "准备"),
                 MP_ACT_LOBBY_READY, 0, amReady, 0, amReady ? UI_WARN : UI_OK);
    bx += btnW + btnGap;

    if (isManager) {
        DrawMpButton((RECT){ bx, actTop, bx + btnW, actTop + actH },
                     Tr("EDIT RULES", "修改规则"), MP_ACT_LOBBY_RULES, 0, 0,
                     rs->countdownActive, MP_ACCENT);
        bx += btnW + btnGap;

        if (online) {
            DrawMpButton((RECT){ bx, actTop, bx + btnW, actTop + actH },
                         ors->isPublic ? Tr("SET PRIVATE", "改为私密") : Tr("SET PUBLIC", "设为公开"),
                         MP_ACT_LOBBY_PUBLIC, 0, ors->isPublic, rs->countdownActive, UI_INFO);
            bx += btnW + btnGap;
        }

        DrawMpButton((RECT){ bx, actTop, bx + btnW, actTop + actH },
                     rs->countdownActive ? Tr("ABORT START", "中止倒计时") : Tr("START (5s)", "开始 (5秒)"),
                     MP_ACT_LOBBY_START, rs->countdownActive ? 0 : 1,
                     rs->countdownActive, 0, rs->countdownActive ? UI_DANGER : UI_OK);
        bx += btnW + btnGap;
    }

    DrawMpButton((RECT){ bx, actTop, bx + btnW, actTop + actH },
                 Tr("DETAILS", "规则详情"), MP_ACT_LOBBY_DETAILS, 0, 0, 0, UI_INFO);
    bx += btnW + btnGap;

    DrawMpButton((RECT){ bx, actTop, winW - m, actTop + actH },
                 Tr("LEAVE ROOM", "离开房间"), MP_ACT_LOBBY_LEAVE, 0, 0, 0, UI_DANGER);
}

/* ==================== 6. DEDICATED ROLE PICKER PAGE ==================== */
/* Pure presentation. Each role demonstrates its own silhouette/effect without
 * invoking gameplay skills, spending resources, or mutating roster state. */
static void DrawRoleDemo(RECT stage,int role,uint32_t ms) {
    int h=(int)(stage.bottom-stage.top)-UIS(12), w=(int)(stage.right-stage.left)-UIS(12);
    int size=h<w?h:w, cx=(stage.left+stage.right)/2, cy=(stage.top+stage.bottom)/2;
    if(size<12) return;
    float t=(float)(ms%2400u)/2400.f;
    RECT avatar={cx-size/2,cy-size/2,cx+size/2,cy+size/2};
    if(role==2) {
        int offset=(int)((.06f+.18f*t)*size);
        RECT echo={avatar.left+offset,avatar.top,avatar.right+offset,avatar.bottom};
        if(echo.right<=stage.right) {
            FriendPreview(role,echo,-30.f,.87f,0,t*2.4f);
            BlendRectWin(echo.left,echo.top,echo.right,echo.bottom,MP_BG_DEEP,.64f);
        }
    }
    FriendPreview(role,avatar,-22.f,.90f,0,t*2.4f);
    if(role==0 || role==1) {
        /* Instinct ripples at the feet; Mason's overload forms an electric cage. */
        int radius=(int)((.11f+.33f*t)*size);
        int y=role?cy:cy+size*35/100; unsigned tint=role?0x66baffu:0xd8b476u;
        for(int i=0;i<40;i++) {
            float a=(float)i*.15707963f;
            int xx=cx+(int)(cosf(a)*radius), yy=y+(int)(sinf(a)*radius*(role?.78f:.22f));
            if(xx>=stage.left+2 && xx<stage.right-2 && yy>=stage.top+2 && yy<stage.bottom-2)
                BlendRectWin(xx-1,yy-1,xx+2,yy+2,tint,.9f-.5f*t);
        }
    } else if(role==3) {
        /* A guarded front panel brightens, absorbs impact, then fades. */
        int q=size/5, x=cx+size/9;
        BlendRectWin(x-q/2,cy-q,x+q/2,cy+q,0x3d88bdu,.17f+.26f*(1.f-t));
        FrameRectWin(x-q/2,cy-q,x+q/2,cy+q,0x8ddcfeu,.85f-.45f*t,2);
    }
}
static void DrawRolePickerPage(void) {
    DrawHeaderAndStatus("CHOOSE ROLE  /  ALL 00-03 FREE TRIAL", "选择联机角色  /  00-03 全部免费开放试用", 1);
    int m = UIS(24);
    int top = UIS(68);
    int bot = winH - UIS(46);
    int splitX = winW * 42 / 100;

    RECT leftP = { m, top, splitX - UIS(10), bot };
    RECT rightP = { splitX + UIS(10), top, winW - m, bot };
    DrawMpFrame(leftP, 0);
    DrawMpFrame(rightP, 1);

    int pad = UIS(14);
    int y = leftP.top + pad;
    int cardH = (leftP.bottom - leftP.top - pad * 2 - UIS(30)) / 4;
    if (cardH < UIS(54)) cardH = UIS(54);

    for (int r = 0; r < 4; r++) {
        RECT cr = { leftP.left + pad, y, leftP.right - pad, y + cardH };
        char lbl[96];
        snprintf(lbl, sizeof(lbl), "%s   [%s]",
                 ProtocolRoleName(r), Tr("TRIAL OPEN", "直接可用"));
        DrawMpButton(cr, lbl, MP_ACT_PICK_ROLE, r, g_mp.roleDraft == r, 0, MP_ACCENT);
        y += cardH + UIS(10);
    }

    int rx = rightP.left + pad, rw = (rightP.right - rightP.left) - pad * 2;
    int ry = rightP.top + pad;
    int role = g_mp.roleDraft & 3;

    int previewH = (rightP.bottom - rightP.top) * 34 / 100;
    RECT stageR = { rx, ry, rx + rw, ry + previewH };
    BlendRectWin(stageR.left, stageR.top, stageR.right, stageR.bottom, MP_BG_DEEP, 0.96f);
    FrameRectWin(stageR.left, stageR.top, stageR.right, stageR.bottom, MP_EDGE_HOT, 0.90f, 1);
    DrawRoleDemo(stageR,role,NetNowMs());
    ry = stageR.bottom + UIS(12);

    char head[96];
    snprintf(head, sizeof(head), "%s  -  %s", ProtocolRoleName(role),
             Tr("COOP FREE TRIAL (NO GOLD COST)", "联机免费试用（切换不扣金币）"));
    UiFitSettingLine((RECT){ rx, ry, rx + rw, ry + UIS(24) }, head, MP_ACCENT, -1);
    ry += UIS(28);

    char resLine[128];
    snprintf(resLine, sizeof(resLine),
             Tr("BASE RESOURCES:   SANITY %d   |   BATTERY %d   |   STAMINA %d",
                "基础资源：  理智 %d   |   电量 %d   |   体力 %d"),
             ProtocolRoleBase(role, 0), ProtocolRoleBase(role, 1), ProtocolRoleBase(role, 2));
    RECT resR = { rx, ry, rx + rw, ry + UIS(28) };
    BlendRectWin(resR.left, resR.top, resR.right, resR.bottom, MP_BG_CARD, 0.95f);
    UiFitSettingLine(resR, resLine, UI_INFO, 0);
    ry += UIS(34);

    char actLine[220];
    snprintf(actLine, sizeof(actLine), Tr("ACTIVE SKILL [%s]: %s", "主动技能【%s】：%s"),
             ProtocolAbilityName(role), role==1?Tr("5s barrier / 15 power / 38s cooldown","防线持续 5 秒，消耗 15 电量，冷却 38 秒"):ProtocolRoleAbility(role));
    UiFitReadingBlock((RECT){ rx, ry, rx + rw, ry + UIS(46) }, actLine, MP_INK_TITLE);
    ry += UIS(50);

    UiFitReadingBlock((RECT){ rx, ry, rx + rw, ry + UIS(42) },
                      Tr(RoleCoopEffectEn(role), RoleCoopEffectZh(role)), UI_OK);

    int btnH = UIS(44);
    int btnW = (rw - UIS(12)) / 2;
    DrawMpButton((RECT){ rx, rightP.bottom - pad - btnH, rx + btnW, rightP.bottom - pad },
                 Tr("CONFIRM ROLE [ENTER]", "确认角色 [回车]"), MP_ACT_ROLE_CONFIRM, 0, 1, 0, UI_OK);
    DrawMpButton((RECT){ rx + btnW + UIS(12), rightP.bottom - pad - btnH, rx + rw, rightP.bottom - pad },
                 Tr("CANCEL [ESC]", "取消返回 [ESC]"), MP_ACT_ROLE_CANCEL, 0, 0, 0, UI_WARN);
}

/* ==================== 7. RULE DETAILS OVERLAY ==================== */
static void DrawDetailsOverlay(void) {
    DrawLobbyPage();
    g_mp.hitCount = 0;

    BlendRectWin(0, 0, winW, winH, 0x0005030Au, 0.84f);
    int px = winW * 10 / 100, py = winH * 8 / 100;
    RECT box = { px, py, winW - px, winH - py };
    DrawMpFrame(box, 1);

    int pad = UIS(18);
    int x = box.left + pad, w = (box.right - box.left) - pad * 2;
    int y = box.top + pad;

    UiFitSettingLine((RECT){ x, y, x + w, y + UIS(26) },
                     Tr("COOP RULES, TIER & DEDICATED SERVER DETAILS", "联机规则、档位与专服说明"), MP_ACCENT, 0);
    y += UIS(32);
    UiSectionRuleSpan(x, x + w, y);
    y += UIS(10);

    const char *rows[] = {
        Tr("TIER I (BLUE)   : P 0.00-3.60  | Extract x1.00 | Defeat Refund 40% unspent principal",
           "档位 I（冷蓝）  ：压力 0.00-3.60  | 撤离净收益 x1.00 | 失败返还 40% 未花本金"),
        Tr("TIER II (VIOLET): P 4.00-7.60  | Extract x1.12 | Defeat Refund 32% unspent principal",
           "档位 II（蓝紫） ：压力 4.00-7.60  | 撤离净收益 x1.12 | 失败返还 32% 未花本金"),
        Tr("TIER III (AMBER): P 8.00-12.50 | Extract x1.30 | Defeat Refund 24% unspent principal",
           "档位 III（琥珀）：压力 8.00-12.50 | 撤离净收益 x1.30 | 失败返还 24% 未花本金"),
        Tr("TIER IV (BLOOD) : P 13.0-17.50 | Extract x1.50 | Defeat Refund 15% unspent principal",
           "档位 IV（血红） ：压力 13.0-17.50 | 撤离净收益 x1.50 | 失败返还 15% 未花本金"),
        Tr("- Pressure: P = L + 0.90*(H - L)*T (server fixed-point). Stake never jumps room tier.",
           "- 档内压力：P = L + 0.90*(H - L)*T（服务端定点值），带入金币绝不跨档。"),
        Tr("- Online Dedicated: Creator leaving migrates manager; server keeps room & ledger safe.",
           "- 公网专服：房主离开自动移交管理权不关房；余额与回执由公网账本权威维护，禁带离线资产。"),
        Tr("- Map Verification: Clients verify content & floor FNV-1a digest before debiting gold.",
           "- 开局校验：全队完成内容版本与地图摘要校验后才扣款；失败零扣款退回准备室。"),
        Tr("- Disconnect: Seat reserved 120s for reconnect; LAN host exit saves local checkpoint.",
           "- 断线重连：席位保留 120 秒支持原席重连；LAN 房主退出保存本地安全点。")
    };

    for (int i = 0; i < 8; i++) {
        unsigned int col = (i < 4) ? ThreatTierColor(i) : MP_INK;
        UiFitReadingBlock((RECT){ x, y, x + w, y + UIS(28) }, rows[i], col);
        y += UIS(30);
    }

    RECT closeR = { (box.left + box.right) / 2 - UIS(110), box.bottom - pad - UIS(40),
                    (box.left + box.right) / 2 + UIS(110), box.bottom - pad };
    DrawMpButton(closeR, Tr("CLOSE [ESC]", "关闭详情 [ESC]"), MP_ACT_DETAILS_CLOSE, 0, 1, 0, MP_ACCENT);
}

/* ==================== ACTION DISPATCH ==================== */
static void TriggerOnlineRefresh(void) {
    NetOnlineRefreshPublicList(g_mp.filterRegion, g_mp.filterMode, g_mp.filterTier,
                               kPingLimits[g_mp.filterPingIdx], g_mp.filterOnlySlot);
}

static void OpenCreateScreen(MpTransportMode trans, int editMode) {
    g_mp.trans = trans;
    g_mp.createEditMode = editMode;
    g_mp.draftRoomPass[0] = 0; /* Never carry a password across rooms. */
    if (editMode) {
        const NetRosterSync *rs = (trans == MP_TRANS_ONLINE) ? &NetOnlineGetRoster()->base : NetLanGetRoster();
        g_mp.draftMode = (CoopMode)rs->mode;
        g_mp.draftTier = (CoopTier)rs->tier;
        g_mp.draftMaxPlayers = rs->maxPlayers ? rs->maxPlayers : 4;
        g_mp.draftPublic = (trans == MP_TRANS_ONLINE) ? NetOnlineGetRoster()->isPublic : 0;
        g_mp.draftRegion = (trans == MP_TRANS_ONLINE) ? (NetOnlineRegion)NetOnlineGetRoster()->region : NET_REGION_CN_EAST;
        snprintf(g_mp.draftRoomName, sizeof(g_mp.draftRoomName), "%s", rs->roomName);
    } else {
        /* Section 02 defaults: Normal, Tier II, max 4 players, Online default private. */
        g_mp.draftMode = COOP_MODE_NORMAL;
        g_mp.draftTier = COOP_TIER_2;
        g_mp.draftMaxPlayers = 4;
        g_mp.draftPublic = 0;
        g_mp.draftRegion = (NetOnlineRegion)NetOnlineGetIdentity()->preferredRegion;
        if (g_mp.draftRegion < NET_REGION_CN_EAST || g_mp.draftRegion >= NET_REGION_COUNT) {
            g_mp.draftRegion = NET_REGION_CN_EAST;
        }
        snprintf(g_mp.draftRoomName, sizeof(g_mp.draftRoomName),
                 trans == MP_TRANS_ONLINE ? "%.20s-ONLINE" : FriendMode()?"%.20s-FRIENDS":"%.22s-LAN",
                 NetLanGetProfile()->playerName);
    }
    g_mp.endlessBannerOpen = 0;
    g_mp.activeField = MP_FIELD_NONE;
    g_mp.page = MP_PAGE_CREATE;
    g_mp.focusIndex = 0;
    uiDirty = 1;
}

static void ExecuteAction(MpActionId act, int param) {
    int online = (g_mp.trans == MP_TRANS_ONLINE) || NetOnlineInRoom();
    switch (act) {
    case MP_ACT_FRIEND:
        NetLanDiscoverStop();FriendProfile(1);if(!FriendMode())break;g_mp.trans=MP_TRANS_LAN;
        g_mp.page=MP_PAGE_FRIEND;g_mp.activeField=MP_FIELD_NONE;g_mp.joinRoomCode[0]=0;
        g_mp.focusIndex=0;uiDirty=1;break;
    case MP_ACT_FPASTE: PasteFriend();break;
    case MP_ACT_FRESTORE:
        if(!friendWaiting && NetLanRestoreHostFloor()){
            friendWaiting=PeerStart("",NetLanGetProfile()->playerName,NetContentVersionHash(),NetLanGetRoster()->maxPlayers);
            if(!friendWaiting)ExitFriend();
        }
        break;
    case MP_ACT_FRESUME:
        if(!friendWaiting && NetLanCanReconnect() && strlen(g_mp.joinRoomCode)==6){
            const CoopLanProfile *prof=NetLanGetProfile();
            friendWaiting=PeerResume(g_mp.joinRoomCode,prof->playerName,NetContentVersionHash(),
                                     prof->resume.tokenLo,prof->resume.tokenHi);
            friendReturn=1;g_mp.activeField=MP_FIELD_NONE;uiDirty=1;
        }break;
    case MP_ACT_FJOIN:
        if(!friendWaiting && strlen(g_mp.joinRoomCode)==6){
            friendWaiting=PeerStart(g_mp.joinRoomCode,NetLanGetProfile()->playerName,NetContentVersionHash(),0);
            g_mp.activeField=MP_FIELD_NONE;uiDirty=1;
        }break;
    case MP_ACT_FYES: case MP_ACT_FNO:
        PeerControl(param,act==MP_ACT_FYES,NetLanGetRoster()->maxPlayers,NetLanGetPhase()!=NET_PHASE_LOBBY);
        break;
    case MP_ACT_KEY: captureKey=param;g_mp.activeField=MP_FIELD_NONE;uiDirty=1;break;
    case MP_ACT_ADAPTER: lanAdapter++;uiDirty=1;break;
    case MP_ACT_COPY: CopyInvite();uiDirty=1;break;
    case MP_ACT_PASTE: PasteInvite();break;
    case MP_ACT_BACK:
        if(g_mp.page==MP_PAGE_FRIEND){ExitFriend();break;}
        g_mp.activeField = MP_FIELD_NONE;
        if (g_mp.page == MP_PAGE_HUB) {
            UiMultiplayerCloseToMainMenu();
        } else if (g_mp.page == MP_PAGE_LAN) {
            NetLanDiscoverStop();
            g_mp.page = MP_PAGE_HUB;
            g_mp.focusIndex = 0;
        } else if (g_mp.page == MP_PAGE_ONLINE) {
            g_mp.page = MP_PAGE_HUB;
            g_mp.focusIndex = 0;
        } else if (g_mp.page == MP_PAGE_CREATE) {
            if (g_mp.createEditMode) g_mp.page = MP_PAGE_LOBBY;
            else if(FriendMode())g_mp.page=MP_PAGE_FRIEND;
            else if (g_mp.trans == MP_TRANS_ONLINE) g_mp.page = MP_PAGE_ONLINE;
            else { g_mp.page = MP_PAGE_LAN; NetLanDiscoverStart(); }
            g_mp.focusIndex = 0;
        } else if (g_mp.page == MP_PAGE_ROLE || g_mp.page == MP_PAGE_DETAILS) {
            g_mp.page = MP_PAGE_LOBBY;
            g_mp.focusIndex = 0;
        }
        uiDirty = 1;
        break;

    case MP_ACT_OPEN_LAN:
        g_mp.trans = MP_TRANS_LAN;
        g_mp.activeField = MP_FIELD_NONE;
        g_mp.page = MP_PAGE_LAN;
        g_mp.focusIndex = 0;
        NetLanClearStatus();
        NetLanDiscoverStart();
        uiDirty = 1;
        break;

    case MP_ACT_OPEN_ONLINE:
        g_mp.trans = MP_TRANS_ONLINE;
        g_mp.activeField = MP_FIELD_NONE;
        g_mp.page = MP_PAGE_ONLINE;
        g_mp.focusIndex = 0;
        NetOnlineClearStatus();
        if (!NetOnlineIsAuthenticated()) {
            NetOnlineConnectDirectory(NetOnlineGetIdentity()->directoryAddr);
        } else {
            TriggerOnlineRefresh();
        }
        uiDirty = 1;
        break;

    case MP_ACT_RESTORE_LAN_HOST:
        if(NetLanRestoreHostFloor())g_mp.trans=MP_TRANS_LAN;
        uiDirty=1;
        break;
    case MP_ACT_RECONNECT_LAN:
        g_mp.trans = MP_TRANS_LAN;
        NetLanReconnect();
        uiDirty = 1;
        break;

    case MP_ACT_RECONNECT_ONLINE:
        g_mp.trans = MP_TRANS_ONLINE;
        NetOnlineReconnect();
        uiDirty = 1;
        break;

    case MP_ACT_EDIT_NAME:      g_mp.activeField = MP_FIELD_NAME; uiDirty = 1; break;
    case MP_ACT_OPEN_CREATE:    OpenCreateScreen(MP_TRANS_LAN, 0); break;
    case MP_ACT_ONLINE_CREATE:  OpenCreateScreen(MP_TRANS_ONLINE, 0); break;
    case MP_ACT_REFRESH_LAN:    NetLanDiscoverRefresh(); uiDirty = 1; break;
    case MP_ACT_ONLINE_REFRESH: TriggerOnlineRefresh(); uiDirty = 1; break;
    case MP_ACT_EDIT_DIR_ADDR:  g_mp.activeField = MP_FIELD_DIR_ADDR; uiDirty = 1; break;
    case MP_ACT_CONNECT_DIR:
        g_mp.activeField = MP_FIELD_NONE;
        NetOnlineConnectDirectory(NetOnlineGetIdentity()->directoryAddr);
        uiDirty = 1;
        break;

    case MP_ACT_FILTER_REGION:
        g_mp.filterRegion = (NetOnlineRegion)((g_mp.filterRegion + 1) % NET_REGION_COUNT);
        TriggerOnlineRefresh();
        uiDirty = 1;
        break;
    case MP_ACT_FILTER_PING:
        g_mp.filterPingIdx = (g_mp.filterPingIdx + 1) % 4;
        TriggerOnlineRefresh();
        uiDirty = 1;
        break;
    case MP_ACT_FILTER_MODE:
        g_mp.filterMode = (g_mp.filterMode + 1) % 3;
        TriggerOnlineRefresh();
        uiDirty = 1;
        break;
    case MP_ACT_FILTER_TIER:
        g_mp.filterTier = (g_mp.filterTier + 1) % 5;
        TriggerOnlineRefresh();
        uiDirty = 1;
        break;
    case MP_ACT_FILTER_SLOT:
        g_mp.filterOnlySlot = !g_mp.filterOnlySlot;
        TriggerOnlineRefresh();
        uiDirty = 1;
        break;

    case MP_ACT_SELECT_ROOM: {
        const NetLanDiscoveredRoom *rm = NetLanRoomAt(param);
        if (!rm) break;
        if(!rm->versionMatch || rm->inMatch || rm->playerCount>=rm->maxPlayers)break;
        if(strcmp(g_mp.directIp,rm->addrText))g_mp.joinPass[0]=0;
        g_mp.selectedRoom = param;
        snprintf(g_mp.directIp, sizeof(g_mp.directIp), "%s", rm->addrText);
        if (rm->hasPassword && !g_mp.joinPass[0]) g_mp.activeField = MP_FIELD_JOIN_PASS;
        else NetLanJoin(g_mp.directIp, g_mp.joinPass);
        uiDirty = 1;
        break;
    }

    case MP_ACT_SELECT_ONLINE_ROOM: {
        const NetOnlineListedRoom *rm = NetOnlineListAt(param);
        if (!rm) break;
        int same = (g_mp.selectedOnlineRoom == param);
        g_mp.selectedOnlineRoom = param;
        snprintf(g_mp.joinRoomCode, sizeof(g_mp.joinRoomCode), "%s", rm->info.roomCode);
        if (rm->info.hasPassword && !g_mp.joinOnlinePass[0]) g_mp.activeField = MP_FIELD_ONLINE_PW;
        else if (same) NetOnlineJoinPublicIndex(param, g_mp.joinOnlinePass);
        uiDirty = 1;
        break;
    }

    case MP_ACT_EDIT_IP:         g_mp.activeField = MP_FIELD_IP; uiDirty = 1; break;
    case MP_ACT_EDIT_JOIN_PASS:  g_mp.activeField = MP_FIELD_JOIN_PASS; uiDirty = 1; break;
    case MP_ACT_EDIT_ROOM_CODE:  g_mp.activeField = MP_FIELD_ROOM_CODE; uiDirty = 1; break;
    case MP_ACT_EDIT_ONLINE_PW:  g_mp.activeField = MP_FIELD_ONLINE_PW; uiDirty = 1; break;

    case MP_ACT_DIRECT_JOIN:
        g_mp.activeField = MP_FIELD_NONE;
        g_mp.trans = MP_TRANS_LAN;
        NetLanJoin(g_mp.directIp, g_mp.joinPass);
        uiDirty = 1;
        break;

    case MP_ACT_ONLINE_JOIN_CODE:
        g_mp.activeField = MP_FIELD_NONE;
        g_mp.trans = MP_TRANS_ONLINE;
        NetOnlineJoinByCode(g_mp.joinRoomCode, g_mp.joinOnlinePass);
        uiDirty = 1;
        break;

    case MP_ACT_MODE_NORMAL:
        g_mp.draftMode = COOP_MODE_NORMAL;
        g_mp.endlessBannerOpen = 0;
        uiDirty = 1;
        break;

    case MP_ACT_MODE_ENDLESS:
        g_mp.draftMode = COOP_MODE_ENDLESS;
        g_mp.endlessBannerOpen = !NetLanGetProfile()->endlessWarned;
        if (!NetLanGetProfile()->endlessWarned) {
            NetLanGetProfileMut()->endlessWarned = 1;
            NetLanSaveProfileNow();
        }
        uiDirty = 1;
        break;

    case MP_ACT_SET_TIER:
        if (param >= 0 && param < COOP_TIER_COUNT) g_mp.draftTier = (CoopTier)param;
        uiDirty = 1;
        break;

    case MP_ACT_SET_MAXP:
        if (param >= 2 && param <= 4) g_mp.draftMaxPlayers = param;
        uiDirty = 1;
        break;

    case MP_ACT_TOGGLE_CREATE_PUBLIC:
        g_mp.draftPublic = !g_mp.draftPublic;
        uiDirty = 1;
        break;

    case MP_ACT_CYCLE_CREATE_REGION: {
        int next = (int)g_mp.draftRegion + 1;
        if (next >= NET_REGION_COUNT) next = NET_REGION_CN_EAST;
        g_mp.draftRegion = (NetOnlineRegion)next;
        NetOnlineGetIdentityMut()->preferredRegion = next;
        NetOnlineSaveIdentityNow();
        uiDirty = 1;
        break;
    }

    case MP_ACT_EDIT_ROOM_NAME: g_mp.activeField = MP_FIELD_ROOM_NAME; uiDirty = 1; break;
    case MP_ACT_EDIT_ROOM_PASS: g_mp.activeField = MP_FIELD_ROOM_PASS; uiDirty = 1; break;

    case MP_ACT_CONFIRM_CREATE:
        g_mp.activeField = MP_FIELD_NONE;
        if (g_mp.trans == MP_TRANS_ONLINE) {
            if (g_mp.createEditMode) {
                NetOnlineUpdateRules(g_mp.draftMode, g_mp.draftTier, g_mp.draftMaxPlayers,
                                     g_mp.draftRoomName, g_mp.draftRoomPass);
                g_mp.page = MP_PAGE_LOBBY;
            } else {
                NetOnlineCreateRoom(g_mp.draftRoomName, g_mp.draftRoomPass,
                                    g_mp.draftRegion, g_mp.draftMode, g_mp.draftTier,
                                    g_mp.draftMaxPlayers, g_mp.draftPublic);
            }
        } else {
            if (g_mp.createEditMode) {
                NetLanHostUpdateRules(g_mp.draftMode, g_mp.draftTier, g_mp.draftMaxPlayers,
                                      g_mp.draftRoomName, g_mp.draftRoomPass[0] ? g_mp.draftRoomPass : NULL);
                g_mp.page = MP_PAGE_LOBBY;
            } else if (NetLanHostStart(g_mp.draftRoomName, g_mp.draftRoomPass,
                                       g_mp.draftMode, g_mp.draftTier, g_mp.draftMaxPlayers,
                                       NET_LAN_GAME_PORT, 0)) {
                if(FriendMode()){
                    friendWaiting=PeerStart("",NetLanGetProfile()->playerName,NetContentVersionHash(),g_mp.draftMaxPlayers);
                    if(!friendWaiting){ExitFriend();break;}
                }
                g_mp.page = MP_PAGE_LOBBY;
            }
        }
        g_mp.focusIndex = 0;
        uiDirty = 1;
        break;

    case MP_ACT_LOBBY_ROLE:
        g_mp.roleDraft = online ? NetOnlineGetIdentity()->preferredRole : NetLanGetProfile()->preferredRole;
        g_mp.page = MP_PAGE_ROLE;
        g_mp.focusIndex = 0;
        uiDirty = 1;
        break;

    case MP_ACT_LOBBY_STAKE:
        if (online) NetOnlineSetLocalPrincipal(param);
        else NetLanSetLocalPrincipal(param);
        uiDirty = 1;
        break;

    case MP_ACT_LOBBY_READY:
        if (online) NetOnlineToggleReady();
        else NetLanToggleReady();
        uiDirty = 1;
        break;

    case MP_ACT_LOBBY_START:
        if (online) NetOnlineStartCountdown(param);
        else NetLanHostStartCountdown(param);
        uiDirty = 1;
        break;

    case MP_ACT_LOBBY_PUBLIC:
        if (online) NetOnlineTogglePublic();
        uiDirty = 1;
        break;

    case MP_ACT_LOBBY_RULES:
        OpenCreateScreen(online ? MP_TRANS_ONLINE : MP_TRANS_LAN, 1);
        break;

    case MP_ACT_LOBBY_DETAILS:
        g_mp.page = MP_PAGE_DETAILS;
        g_mp.focusIndex = 0;
        uiDirty = 1;
        break;

    case MP_ACT_LOBBY_LEAVE:
        if(FriendMode()){ExitFriend();break;}
        if (online) {
            NetOnlineLeaveRoom();
            g_mp.page = MP_PAGE_ONLINE;
            if (NetOnlineIsAuthenticated()) TriggerOnlineRefresh();
        } else {
            NetLanLeaveRoom(1);
            if(FriendMode())g_mp.page=MP_PAGE_FRIEND;
            else {g_mp.page = MP_PAGE_LAN;NetLanDiscoverStart();}
        }
        g_mp.focusIndex = 0;
        uiDirty = 1;
        break;

    case MP_ACT_PICK_ROLE:
        g_mp.roleDraft = param & 3;
        uiDirty = 1;
        break;

    case MP_ACT_ROLE_CONFIRM:
        if (online) NetOnlineSetLocalRole(g_mp.roleDraft);
        else NetLanSetLocalRole(g_mp.roleDraft);
        g_mp.page = MP_PAGE_LOBBY;
        g_mp.focusIndex = 0;
        uiDirty = 1;
        break;

    case MP_ACT_ROLE_CANCEL:
    case MP_ACT_DETAILS_CLOSE:
        g_mp.page = MP_PAGE_LOBBY;
        g_mp.focusIndex = 0;
        uiDirty = 1;
        break;

    default: break;
    }
}

/* ==================== PUBLIC ENTRY POINTS ==================== */
void UiMultiplayerOpen(void) {
    NetLanInit();
    NetOnlineInit();
    g_mp.activeField = MP_FIELD_NONE;
    g_mp.hoverIndex = -1;
    g_mp.focusIndex = 0;
    g_mp.selectedRoom = -1;
    g_mp.selectedOnlineRoom = -1;
    captureKey=-1;

    if (NetOnlineInRoom()) {
        g_mp.trans = MP_TRANS_ONLINE;
        g_mp.page = MP_PAGE_LOBBY;
    } else if (NetLanGetPhase() == NET_PHASE_LOBBY || NetLanGetPhase() == NET_PHASE_VERIFYING) {
        g_mp.trans = MP_TRANS_LAN;
        g_mp.page = MP_PAGE_LOBBY;
    } else {
        g_mp.page = MP_PAGE_HUB;
    }
    if(FriendMode()&&g_mp.page==MP_PAGE_HUB)g_mp.page=MP_PAGE_FRIEND;
    currentState = STATE_MULTIPLAYER;
    ForceCursor(1);
    uiDirty = 1;
}

void UiMultiplayerCloseToMainMenu(void) {
    if(FriendMode())ExitFriend();
    g_mp.activeField = MP_FIELD_NONE;
    NetLanDiscoverStop();
    if (NetOnlineInRoom()) NetOnlineLeaveRoom();
    if (NetLanGetRole() != NET_ROLE_NONE) NetLanLeaveRoom(1);
    currentState = STATE_MAIN_MENU;
    MainMenuRefocus(MENU_MULTIPLAYER);
    ForceCursor(1);
    uiDirty = 1;
}

void FriendRoomTick(void){
    if(!FriendMode()||currentState!=STATE_MULTIPLAYER)return;
    static unsigned last;
    if(NetNowMs()-last>150u){uiDirty=1;last=NetNowMs();}
    if(g_mp.page==MP_PAGE_FRIEND && friendWaiting && !friendSent && PeerInfo(4,NULL,0)>0){
        friendSent=friendReturn?NetLanReconnect():NetLanJoin("127.0.0.1:1","");
    }
}
void UiMultiplayerDraw(void) {
    SyncPageWithNetwork();
    g_mp.hitCount = 0;
    switch (g_mp.page) {
    case MP_PAGE_FRIEND: DrawFriendPage();break;
    case MP_PAGE_HUB:     DrawHubPage(); break;
    case MP_PAGE_LAN:     DrawLanPage(); break;
    case MP_PAGE_ONLINE:  DrawOnlinePage(); break;
    case MP_PAGE_CREATE:  DrawCreatePage(); break;
    case MP_PAGE_LOBBY:   DrawLobbyPage(); break;
    case MP_PAGE_ROLE:    DrawRolePickerPage(); break;
    case MP_PAGE_DETAILS: DrawDetailsOverlay(); break;
    }
}

static int HitAt(int mx, int my) {
    for (int i = g_mp.hitCount - 1; i >= 0; i--) {
        RECT r = g_mp.hits[i].r;
        if (mx >= r.left && mx < r.right && my >= r.top && my < r.bottom) return i;
    }
    return -1;
}

void UiMultiplayerMouseMove(int mx, int my) {
    int h = HitAt(mx, my);
    if (h != g_mp.hoverIndex) {
        g_mp.hoverIndex = h;
        if (h >= 0) g_mp.focusIndex = h;
        uiDirty = 1;
    }
}

void UiMultiplayerMouseClick(int mx, int my) {
    captureKey=-1;
    int h = HitAt(mx, my);
    if (h < 0) {
        if (g_mp.activeField != MP_FIELD_NONE) {
            g_mp.activeField = MP_FIELD_NONE;
            uiDirty = 1;
        }
        return;
    }
    g_mp.focusIndex = h;
    if (!g_mp.hits[h].disabled) {
        ExecuteAction(g_mp.hits[h].act, g_mp.hits[h].param);
    }
}

void UiMultiplayerMouseWheel(int delta) {
    if (delta == 0) return;
    if (g_mp.page == MP_PAGE_LAN) {
        g_mp.roomScroll += (delta > 0 ? -1 : 1);
        if (g_mp.roomScroll < 0) g_mp.roomScroll = 0;
        uiDirty = 1;
    } else if (g_mp.page == MP_PAGE_ONLINE) {
        g_mp.onlineScroll += (delta > 0 ? -1 : 1);
        if (g_mp.onlineScroll < 0) g_mp.onlineScroll = 0;
        uiDirty = 1;
    }
}

static char *ActiveEditBuffer(size_t *capOut) {
    switch (g_mp.activeField) {
    case MP_FIELD_NAME:
        *capOut = sizeof(NetLanGetProfileMut()->playerName);
        return NetLanGetProfileMut()->playerName;
    case MP_FIELD_IP:
        *capOut = sizeof(g_mp.directIp);
        return g_mp.directIp;
    case MP_FIELD_JOIN_PASS:
        *capOut = sizeof(g_mp.joinPass);
        return g_mp.joinPass;
    case MP_FIELD_ROOM_NAME:
        *capOut = sizeof(g_mp.draftRoomName);
        return g_mp.draftRoomName;
    case MP_FIELD_ROOM_PASS:
        *capOut = sizeof(g_mp.draftRoomPass);
        return g_mp.draftRoomPass;
    case MP_FIELD_DIR_ADDR:
        *capOut = sizeof(NetOnlineGetIdentityMut()->directoryAddr);
        return NetOnlineGetIdentityMut()->directoryAddr;
    case MP_FIELD_ROOM_CODE:
        *capOut = sizeof(g_mp.joinRoomCode);
        return g_mp.joinRoomCode;
    case MP_FIELD_ONLINE_PW:
        *capOut = sizeof(g_mp.joinOnlinePass);
        return g_mp.joinOnlinePass;
    default:
        *capOut = 0;
        return NULL;
    }
}

int UiMultiplayerTextInputActive(void) {
    return g_mp.activeField != MP_FIELD_NONE;
}

void UiMultiplayerChar(unsigned int ch) {
    if (g_mp.activeField == MP_FIELD_NONE) return;
    size_t cap = 0;
    char *buf = ActiveEditBuffer(&cap);
    if (!buf || cap < 2) return;

    if (ch == 8u) {
        size_t len = strlen(buf);
        if (len > 0) {
            buf[len - 1] = '\0';
            if (g_mp.activeField == MP_FIELD_NAME) {
                snprintf(NetOnlineGetIdentityMut()->displayName, sizeof(NetOnlineGetIdentityMut()->displayName),
                         "%s", buf);
                NetLanSaveProfileNow();
                NetOnlineSaveIdentityNow();
            } else if (g_mp.activeField == MP_FIELD_DIR_ADDR) {
                NetOnlineSaveIdentityNow();
            }
            uiDirty = 1;
        }
        return;
    }
    if (ch < 32u || ch > 126u) return;

    if (g_mp.activeField == MP_FIELD_IP || g_mp.activeField == MP_FIELD_DIR_ADDR) {
        int ok = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'z') ||
                 (ch >= 'A' && ch <= 'Z') || ch == '.' || ch == ':' || ch == '-';
        if (!ok) return;
    } else if (g_mp.activeField == MP_FIELD_ROOM_CODE) {
        if (ch >= 'a' && ch <= 'z') ch = ch - 'a' + 'A';
        int ok = (ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z');
        if (!ok) return;
        if (strlen(buf) >= NET_ONLINE_ROOM_CODE_LEN) return;
    }

    size_t len = strlen(buf);
    if (len + 1 < cap) {
        buf[len] = (char)ch;
        buf[len + 1] = '\0';
        if (g_mp.activeField == MP_FIELD_NAME) {
            snprintf(NetOnlineGetIdentityMut()->displayName, sizeof(NetOnlineGetIdentityMut()->displayName),
                     "%s", buf);
            NetLanSaveProfileNow();
            NetOnlineSaveIdentityNow();
        } else if (g_mp.activeField == MP_FIELD_DIR_ADDR) {
            NetOnlineSaveIdentityNow();
        }
        uiDirty = 1;
    }
}

void UiMultiplayerKeyDown(int vk, int repeat) {
    if(captureKey>=0){
        if(!repeat && (vk==VK_ESCAPE || CoopRebind(captureKey,vk)))captureKey=-1;
        uiDirty=1;return;
    }
    if(g_mp.page==MP_PAGE_FRIEND && vk=='V' && PlatKeyDown(VK_CONTROL)){PasteFriend();return;}
    if(g_mp.page==MP_PAGE_LAN && vk=='V' && PlatKeyDown(VK_CONTROL)){PasteInvite();return;}
    if (vk == VK_ESCAPE && !repeat) {
        if (g_mp.activeField != MP_FIELD_NONE) {
            g_mp.activeField = MP_FIELD_NONE;
            uiDirty = 1;
            return;
        }
        if (g_mp.page == MP_PAGE_LOBBY) ExecuteAction(MP_ACT_LOBBY_LEAVE, 0);
        else ExecuteAction(MP_ACT_BACK, 0);
        return;
    }

    if (g_mp.activeField != MP_FIELD_NONE) {
        if (vk == VK_RETURN && !repeat) {
            MpEditField prev = g_mp.activeField;
            g_mp.activeField = MP_FIELD_NONE;
            if (prev == MP_FIELD_IP || prev == MP_FIELD_JOIN_PASS) ExecuteAction(MP_ACT_DIRECT_JOIN, 0);
            else if (prev == MP_FIELD_ROOM_CODE || prev == MP_FIELD_ONLINE_PW) ExecuteAction(g_mp.page==MP_PAGE_FRIEND?MP_ACT_FJOIN:MP_ACT_ONLINE_JOIN_CODE, 0);
            else if (prev == MP_FIELD_DIR_ADDR) ExecuteAction(MP_ACT_CONNECT_DIR, 0);
            uiDirty = 1;
        } else if (vk == VK_TAB && !repeat) {
            g_mp.activeField = MP_FIELD_NONE;
            uiDirty = 1;
        }
        return;
    }

    if (vk == VK_F5 && !repeat) {
        if (g_mp.page == MP_PAGE_LAN) { ExecuteAction(MP_ACT_REFRESH_LAN, 0); return; }
        if (g_mp.page == MP_PAGE_ONLINE) { ExecuteAction(MP_ACT_ONLINE_REFRESH, 0); return; }
    }

    if (g_mp.hitCount <= 0) return;

    int step = 0;
    if (vk == VK_DOWN || vk == VK_RIGHT || vk == VK_TAB || vk == 'S' || vk == 'D') step = 1;
    else if (vk == VK_UP || vk == VK_LEFT || vk == 'W' || vk == 'A') step = -1;

    if (step != 0) {
        int tries = g_mp.hitCount;
        int cur = g_mp.focusIndex;
        if (cur < 0 || cur >= g_mp.hitCount) cur = 0;
        while (tries-- > 0) {
            cur = (cur + g_mp.hitCount + step) % g_mp.hitCount;
            if (!g_mp.hits[cur].disabled) {
                g_mp.focusIndex = cur;
                if (g_mp.page==MP_PAGE_ROLE && g_mp.hits[cur].act==MP_ACT_PICK_ROLE)
                    g_mp.roleDraft=g_mp.hits[cur].param;
                g_mp.hoverIndex = -1;
                uiDirty = 1;
                break;
            }
        }
        return;
    }

    if ((vk == VK_RETURN || vk == VK_SPACE) && !repeat) {
        if (g_mp.focusIndex >= 0 && g_mp.focusIndex < g_mp.hitCount &&
            !g_mp.hits[g_mp.focusIndex].disabled) {
            MpHitBox h=g_mp.hits[g_mp.focusIndex];
            if (vk==VK_RETURN && g_mp.page==MP_PAGE_ROLE && h.act==MP_ACT_PICK_ROLE &&
                h.param==g_mp.roleDraft) ExecuteAction(MP_ACT_ROLE_CONFIRM,0);
            else ExecuteAction(h.act,h.param);
        }
    }
}
