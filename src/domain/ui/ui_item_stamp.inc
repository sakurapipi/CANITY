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

