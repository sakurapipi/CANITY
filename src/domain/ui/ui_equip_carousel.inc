/* Cut-metal inventory marks. No disk reads or heap allocation while drawing. */
#include "equip_stamps.inc"
typedef char EquipStampCountMustMatch[(sizeof equipStamp/sizeof *equipStamp==ITEM_SLOT_COUNT)?1:-1];

static void EquipStamp(int item,int x,int y,int size,int selected) {
    static const unsigned pigment[]={0xca775a,0xb8ad9a,0xb2bcbb,0xc8ab62,0xa1b9c6,0xc98c67,
        0x74b8ca,0x8caaab,0xb6a5c9,0xa4ba8e,0xbd9467,0xc9bd91,0xb7919c,0xc89681};
    const unsigned colors[]={0,pigment[item],selected?0xf5ebd8:0xb5b0a3,0x373632};
    const int sh=1+size/30;
    /* Span runs scale cleanly to framebuffer and keep the icon silhouettes transparent. */
    for(int pass=0;pass<2;pass++)for(int row=0;row<24;row++) {
        const unsigned char *bits=equipStamp[item][row];
        int y0=y+row*size/24,y1=y+(row+1)*size/24;
        if(y0==y1)continue;
        for(int col=0;col<24;){
            int start=col,ink=(bits[col/4]>>(2*(col%4)))&3;
            do {++col;} while(col<24 && ((bits[col/4]>>(2*(col%4)))&3)==ink);
            int x0=x+start*size/24,x1=x+col*size/24;
            if(!ink || x1<=x0)continue;
            if(!pass)BlendRectWin(x0+sh,y0+sh,x1+sh,y1+sh,0x050707,.78f);
            else BlendRectWin(x0,y0,x1,y1,colors[ink],selected?.98f:.73f);
        }
    }
}

static void DrawHudInventory(void) {
    static int previous=-1,direction=0;
    static double started=-1,last=-1;
    if(currentState!=STATE_PLAYING || hudDetail<1 || lockActive || calibActive ||
       exitChoiceOpen || TacticalPanelOpen() || (isMapOpen && mapFullScreen)) {previous=-1;return;}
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
    const double switchDur = CanityRules256Active() ? 0.12 : 0.16; /* 8.5: 0.12s transition */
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
    if (CanityRules256Active())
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
