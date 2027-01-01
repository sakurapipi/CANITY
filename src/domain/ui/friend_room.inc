static void ExitFriend(void){
    if(NetLanGetRole()!=NET_ROLE_NONE)NetLanLeaveRoom(1);
    PeerStop();FriendProfile(0);
    if(FriendMode()){friendWaiting=friendSent=friendReturn=0;g_mp.page=MP_PAGE_FRIEND;return;}
    friendWaiting=friendSent=friendReturn=0;
    g_mp.page=MP_PAGE_HUB;g_mp.activeField=MP_FIELD_NONE;g_mp.focusIndex=0;
    NetLanClearStatus();uiDirty=1;
}
static void PasteFriend(void){
    if(!OpenClipboard(g_hwnd))return;
    HANDLE h=GetClipboardData(CF_TEXT);const char*s=h?GlobalLock(h):NULL;
    if(s){
        char code[7]={0};int i=0;
        while(i<6 && s[i]){
            char k=s[i];if(k>='a'&&k<='z')k-=32;
            if(!strchr("ABCDEFGHJKLMNPQRSTUVWXYZ23456789",k))break;
            code[i++]=k;
        }
        if(i==6&&!s[i])memcpy(g_mp.joinRoomCode,code,7);
        GlobalUnlock(h);
    }
    CloseClipboard();uiDirty=1;
}
static const char *FriendStatus(void){
    char s[48]={0};PeerInfo(1,s,sizeof s);
    if(!PeerInfo(0,NULL,0))return Tr("Friends service unavailable. LAN is available.","互联网好友房暂不可用，可使用局域网");
    if(!strcmp(s,"offline"))return Tr("Directory offline / retrying","目录暂不可用 · 正在重试");
    if(!strcmp(s,"denied"))return Tr("Host declined","房主已拒绝");
    if(!strcmp(s,"full"))return Tr("Room full","房间已满");
    if(!strcmp(s,"closed"))return Tr("Room closed or already playing","房间已关闭或已开局");
    if(!strcmp(s,"expired"))return Tr("Invitation expired","邀请码已过期或不存在");
    if(!strcmp(s,"limit"))return Tr("Try again later","操作频繁，请稍后重试");
    if(!strcmp(s,"version"))return Tr("Build mismatch","游戏版本不一致");
    if(!strcmp(s,"failed")||!strcmp(s,"invalid"))return Tr("Connection failed","连接失败");
    if(!strcmp(s,"wait"))return Tr("Waiting for host","等待房主批准");
    if(!strcmp(s,"lookup"))return Tr("Contacting directory","正在联系目录");
    if(!friendWaiting)return Tr("Private room / host approval","私密房间 · 房主批准后连接");
    return Tr("Connecting to host","正在连接房主");
}
static void DrawFriendPage(void){
    DrawHeaderAndStatus("PLAY WITH FRIENDS","互联网好友房",1);
    int x=winW/2-UIS(255),r=winW-x,y=winH/2-UIS(160),h=UIS(49);
    int off=!PeerInfo(0,NULL,0);
    DrawMpFrame((RECT){x-UIS(24),y-UIS(24),r+UIS(24),y+UIS(344)},1);
    UiFitSettingLine((RECT){x,y,r,y+h},FriendStatus(),off?UI_WARN:MP_ACCENT,0);y+=UIS(62);
    if(!friendWaiting){
        int mid=(x+r)/2;
        int restore=NetLanCanRestoreHostFloor(),resume=NetLanCanReconnect();
        if(restore)DrawMpButton((RECT){mid+UIS(4),y,r,y+h},Tr("Resume saved room","续开上次好友房"),MP_ACT_FRESTORE,0,0,off,UI_OK);
        DrawMpButton((RECT){x,y,restore?mid-UIS(4):r,y+h},Tr("Host a private game","创建好友房"),MP_ACT_OPEN_CREATE,0,1,off,MP_ACCENT);
        y+=UIS(66);
        DrawMpInputBox((RECT){x,y,r-UIS(120),y+h},Tr("ROOM CODE","六位邀请码"),g_mp.joinRoomCode,"------",MP_FIELD_ROOM_CODE,MP_ACT_EDIT_ROOM_CODE,0);
        DrawMpButton((RECT){r-UIS(110),y,r,y+h},Tr("Paste","粘贴"),MP_ACT_FPASTE,0,0,off,UI_OK);y+=UIS(62);
        if(resume)DrawMpButton((RECT){mid+UIS(4),y,r,y+h},Tr("Resume with code","用新码回原席位"),MP_ACT_FRESUME,0,0,off||strlen(g_mp.joinRoomCode)!=6,UI_OK);
        DrawMpButton((RECT){x,y,resume?mid-UIS(4):r,y+h},Tr("Request access","申请加入"),MP_ACT_FJOIN,0,0,off||strlen(g_mp.joinRoomCode)!=6,MP_ACCENT);
    }else{
        if(friendSent&&NetLanGetRole()==NET_ROLE_NONE&&NetLanCanReconnect())
            DrawMpButton((RECT){x,y,r,y+h},Tr("Resume my seat","重连原席位"),MP_ACT_RECONNECT_LAN,0,1,0,UI_OK);
        y+=UIS(128);
    }
    y+=UIS(64);
    DrawMpButton((RECT){x,y,r,y+h},Tr("Cancel","取消"),MP_ACT_BACK,0,0,0,UI_WARN);
}
static void FriendHeader(RECT *area,char *line,size_t size){
    char code[10]={0},name[56]={0},routes[64]={0},usage[64]={0};
    PeerInfo(2,code,sizeof code);PeerInfo(4,routes,sizeof routes);PeerInfo(5,usage,sizeof usage);
    int pid=PeerInfo(3,name,sizeof name);
    int host=NetLanGetRole()==NET_ROLE_HOST;
    if(host){
        for(int i=0;i<(pid?2:1);i++){
            RECT b=*area;b.left=b.right-UIS(110);area->right=b.left-UIS(8);
            DrawMpButton(b,pid?(i?Tr("Admit","批准"):Tr("Decline","拒绝")):
               ((int)(copiedUntil-NetNowMs())>0?Tr("Copied","已复制"):Tr("Copy","复制")),
               pid?(i?MP_ACT_FYES:MP_ACT_FNO):MP_ACT_COPY,pid,0,!code[0],i?UI_OK:MP_ACCENT);
        }
    }
    if(host&&pid)snprintf(line,size,Tr("%s / Request from %s","#%s · %s 申请加入"),code,name);
    else snprintf(line,size,"%s   %s   %s",code,routes[0]?routes:FriendStatus(),usage);
}
