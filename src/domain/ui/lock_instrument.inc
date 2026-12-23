/* Instrument features are made from bounded spans instead of noise textures
   or nested alpha fills. Never modify puzzle clocks, target values or input. */
static void LockDrumTeeth(LockBox b) {
    int t=LUIS(3),edge=(b.x1-b.x0)/7;
    for(int i=0;i<7;i++){
        int yy=b.y0+(b.y1-b.y0)*(i+1)/8;
        int len=edge*(i<3?i+2:8-i)/6;
        BlendRectWin(b.x0+2,yy,b.x0+2+len,yy+t,0xb1a189,.8f);
        BlendRectWin(b.x1-2-len,yy,b.x1-2,yy+t,0x918578,.72f);
    }
    FieldLip(b.x0+2,b.y0+2,b.x1-2,b.y1-2,LUIS(3),1);
}
static void LockJack(LockBox b,int symbol) {
    const int cx=(b.x0+b.x1)/2,cy=(b.y0+b.y1)/2,r=(b.x1-b.x0)/3;
    if(r<3)return;
    /* Matching notches supplement the colour code, visible with either palette. */
    FieldLip(cx-r,cy-r,cx+r,cy+r,LUIS(3),0);
    BlendRectWin(cx-r/2,cy-r/2,cx+r/2+1,cy+r/2+1,0x171918,.92f);
    for(int i=0;i<=symbol && i<5;i++){
        int xx=cx-r+2+(r*2-2)*(2*i+1)/(2*(symbol+1));
        BlendRectWin(xx,cy+r-1,xx+LUIS(2),cy+r+LUIS(3),0xf3e4bd,.95f);
    }
}
static void LockPhysicalScale(LockBox b,int saw) {
    int span=b.x1-b.x0;
    if(span<24)return;
    for(int i=1;i<24;i++){
        int xx=b.x0+span*i/24;
        int depth=LUIS(i%4?3:6);
        if(saw){
            /* Alternating saw teeth at the lower rail. */
            BlendRectWin(xx,b.y1+1,xx+LUIS(4),b.y1+depth,0xaa9e89,.83f);
            BlendRectWin(xx+LUIS(2),b.y1+depth,xx+LUIS(4),b.y1+depth+LUIS(2),0xc4bbaa,.83f);
        }else BlendRectWin(xx,b.y0-LUIS(2)-depth,xx+LUIS(2),b.y0-LUIS(2),0xb6a88b,.85f);
    }
    FieldLip(b.x0,b.y0,b.x1,b.y1,LUIS(2),1);
}
static void LockDialFace(LockBox b,int on) {
    int cx=(b.x0+b.x1)/2,cy=(b.y0+b.y1)/2,r=(b.x1-b.x0)/2-LUIS(3);
    if(r<5)return;
    unsigned patina=on?0x46544e:0x58564e;
    /* Original machined knob, not a generic rectangle. Body clipping and hit box stay independent. */
    for(int y=-r;y<=r;){
        int step=LUIS(2),half=(int)sqrtf((float)(r*r-y*y));
        if(step<1)step=1;
        unsigned shade=y<-r/2?0x857d69:y>r/2?0x343535:patina;
        BlendRectWin(cx-half,cy+y,cx+half+1,cy+y+step,shade,.93f);
        y+=step;
    }
    for(int j=0;j<8;j++){
        float a=j*.7853982f;
        int xx=cx+(int)((r-2)*sinf(a)),yy=cy-(int)((r-2)*cosf(a));
        BlendRectWin(xx,yy,xx+LUIS(2),yy+LUIS(3),0xd2c3a9,.9f);
    }
}
