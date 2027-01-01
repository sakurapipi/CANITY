#include "ui_item_stamp.inc"
#include "station7.h"
static void DrawHudInventory(void) {
    static int previous=-1,direction=0;
    static double started=-1,last=-1;
    if(currentState!=STATE_PLAYING || hudDetail<1 || lockActive || calibActive ||
       exitChoiceOpen || TacticalPanelOpen() || (isMapOpen && mapFullScreen)) {previous=-1;return;}
    int returned7=0,item7=StationPouchHint7(&returned7);
    if(item7){
        char note7[128];
        snprintf(note7,sizeof note7,"%s  /  %s",InventoryName(item7),returned7?Tr("Recovered","已回收"):Tr("Spent","已消耗"));
        UiFitSettingLine((RECT){winW*2/3,winH-UIS(248),winW-UIS(16),winH-UIS(222)},note7,returned7?UI_FIELD_ACCENT:UI_FIELD_INK,1);
    }
    int ids[ITEM_SLOT_COUNT],n=0,at=-1;
    for(int pos=0;pos<ITEM_SLOT_COUNT;pos++){
        int id=InventoryAt(pos);
        if(InventoryCount(id)<=0)continue;
        if(id==throwSelected)at=n;
        ids[n++]=id;
    }
    if(at<0){previous=-1;return;} /* empty or pending re-selection: don't advertise a false item */
    double now=g_timeSec;
    if(now<last || now-last>.35)previous=-1;
    last=now;
    if(previous!=ids[at]){
        direction=0;
        for(int i=0;previous>=0 && i<n;i++)if(ids[i]==previous){
            int forward=(at-i+n)%n;
            direction=n==2?(at>i?1:-1):(forward<=n/2?1:-1);
            break;
        }
        started=now;previous=ids[at];
    }
    const int row=UIS(44),big=UIS(39),small=UIS(25),pad=UIS(7),hair=1+big/36;
    const int anchor=winH-UIS(150),right=winW-UIS(17),cx=right-big/2;
    const int half=big/2+pad/2,rail=cx+half;
    const double switchDur = StationSwitch7(CanityRules256Active() ? .12f : .16f); /* 8.5: 0.12s transition */
    const double u=(now-started)/switchDur;
    const float tail=(u>=0 && u<1)?(float)((1-u)*(1-u)*(1+2*u)):0;
    /* 8.5: gently fade after 2.5s idle without hiding live selection. */
    const float idleFade = (CanityRules256Active() && !isCharging && (now - started) > 2.5)
        ? fmaxf(0.42f, 1.0f - (float)((now - started - 2.5) * 0.55))
        : 1.0f;
    /* Fixed index and enamel name plate. Selection is live on the same tick;
       only the stamped metal discs ease into place. */
    int first=(n==1 || (n==2 && at==0))?0:-1;
    int end=(n==1 || (n==2 && at==1))?0:1;
    int top=anchor+first*row-half,bottom=anchor+end*row+half;
    BlendRectWin(cx-half,top,rail,bottom,0x0b1011,.67f*idleFade);
    BlendRectWin(rail,top,rail+hair,bottom,0x9b8569,.64f*idleFade);
    for(int i=first*4;i<=end*4;i++){
        int y=anchor+i*row/4;
        BlendRectWin(rail,y,rail+hair*(i%4?2:4),y+hair,0xb5a388,.7f*idleFade);
    }
    BlendRectWin(cx-half,anchor-half,rail,anchor+half,0x493522,.76f*idleFade);
    for(int j=-1;j<=1;j+=2){
        int y=anchor+j*half;
        BlendRectWin(cx-half,y,cx-half+big/4,y+hair,UI_FIELD_ACCENT,.88f*idleFade);
        BlendRectWin(rail-big/4,y,rail,y+hair,UI_FIELD_ACCENT,.88f*idleFade);
    }
    BlendRectWin(rail,anchor-big/4,rail+2*hair,anchor+big/4,UI_FIELD_ACCENT,idleFade);
    for(int k=first;k<=end;k++){
        int id=ids[(at+k+n)%n];
        float offset=k+direction*tail*.82f;
        int size=small+(int)((big-small)*fmaxf(0,1-fabsf(offset)));
        /* Keep the outer stamp inside the band during a fast reversal. */
        if(fabsf(offset)>1)size=(int)(size*(2-fabsf(offset)));
        int cy=anchor+(int)(offset*row);
        if(size>=5)EquipStamp(id,cx-size/2,cy-size/2,size,!k);
    }
    char line[128];
    if(CanityRules256Active() && ids[at]==6){
        float cd=Tact256PhaseCooldownLeft();
        int uses=Tact256PhaseTeleportsRemaining();
        if(cd>0)snprintf(line,sizeof line,"%s   %.1fs",InventoryName(6),(double)cd);
        else snprintf(line,sizeof line,Tr("%s   %d/2 WARPS","%s   传送 %d/2"),InventoryName(6),uses?uses:2);
    }else if (CanityRules256Active())
        snprintf(line, sizeof line, "%s x%d  %s", InventoryName(ids[at]), InventoryCount(ids[at]),
                 Tact256ToolRoleShort(ids[at]));
    else
        snprintf(line, sizeof line, "%s x%d", InventoryName(ids[at]), InventoryCount(ids[at]));
    HudCaption box=HudFitCaption(line,winW/3-pad,HudCaptionScale());
    if(box.width){
        int x=cx-half-pad-box.width,y=anchor-box.height/2;
        BlendRectWin(x-pad,y-pad/2,cx-half,y+box.height+pad/2,0x0b1011,.86f*idleFade);
        BlendRectWin(x-pad,y-pad/2,x-pad+hair,y+box.height+pad/2,UI_FIELD_ACCENT,.8f*idleFade);
        UiDrawFloatingText(x,y,line,UI_FIELD_INK,box.scale);
    }
}
