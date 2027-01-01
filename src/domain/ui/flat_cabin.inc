/* Shared station plan for browsers and native fallback without volume assets. */
static void DrawFlatCabin(void){
    int unit=winH/8;
    if(unit>winW/12)unit=winW/12;
    int ox=winW/2-7*unit/2,oy=winH/2-5*unit/2;
    BlendRectWin(0,0,winW,winH,0x090f11,1);
    BlendRectWin(ox,oy,ox+7*unit,oy+5*unit,0x3b4647,1);
    BlendRectWin(ox+unit,oy+unit,ox+6*unit,oy+4*unit,0x1d292b,1);
    for(int j=0;j<2;j++){
        int v=oy+(j?3*unit+unit/2:unit+unit/2);
        BlendRectWin(ox+unit,v,ox+6*unit,v+2,0x394342,1);
    }
    for(int i=0;i<3;i++){
        char label[8];snprintf(label,sizeof label,"0%d",i+1);
        int x=ox+(2+i)*unit;
        BlendRectWin(x+2,oy+2,x+unit-2,oy+unit-2,AirTarget()==i?0x378371:0x162222,1);
        FieldFittedLabel(x,oy,unit,unit,label,AirOption(i,NULL,0,NULL,0)?0xffcf7e:0x65706d,1);
    }
    for(int k=0;k<6;k++){
        int i=k==0?4:k==5?5:k-1;
        const char *name=i==4?Tr("POWER","充电"):i==5?Tr("BANK","银行"):i==0?"I":i==1?"II":i==2?"III":"IV";
        int w=i>=4?unit:3*unit/4;
        int x=ox+(i==4?unit:i==5?5*unit:(int)((CounterSlotX(i)-.375f)*unit));
        BlendRectWin(x+2,oy+4*unit,x+w-2,oy+5*unit-2,CounterRow()==i?0x866039:0x182224,1);
        FieldFittedLabel(x,oy+4*unit,w,unit,name,0xffcf7e,1);
    }
    int mid=oy+unit*5/2;
    for(int side=0;side<2;side++){
        int door=ox+(side?6:1)*unit;
        int gap=(int)(unit*(side?AirExitOpening():AirEntryOpening())*.5f);
        int col=side?0x66dfbc:0xf6a75e;
        FieldFittedLabel(ox+(side?6:0)*unit,oy+unit,unit,unit,
                         side?Tr("E OUT","东 出口"):Tr("W IN","西 入口"),col,1);
        BlendRectWin(door-3,mid-unit/2,door+4,mid+unit/2,col,1);
        if(gap)BlendRectWin(door-3,mid-gap,door+4,mid+gap,0x1d292b,1);
    }
    FieldFittedLabel(ox+3*unit,oy-unit/2,unit,unit/2,Tr("N","北"),0xb7d4c9,1);
    int lx=ox+(int)(1.30f*unit),ly=oy+(int)(3.54f*unit),radius=unit/13+2;
    unsigned lamp=air.phase==AIR_ENTRY?0xff693f:air.phase==AIR_SEAL?0xffb457:0x68ffd5;
    if(air.phase==AIR_ENTRY && AirCanInteract())radius+=3;
    for(int dy=-radius;dy<=radius;dy++){
        int span=(int)sqrtf((float)(radius*radius-dy*dy));
        BlendRectWin(lx-span,ly+dy,lx+span+1,ly+dy+1,lamp,1);
    }
    FieldFittedLabel(ox,oy+3*unit,unit,unit,Tr("LEVER","拉杆"),lamp,1);
    int x=ox+(int)(air.x*unit),y=oy+(int)(air.y*unit);
    for(int i=0;i<unit;i+=3){
        int a=x+(int)(dirX*i),b=y+(int)(dirY*i);
        BlendRectWin(a-1,b-1,a+2,b+2,0x87e5c7,1);
    }
    for(int i=0;i<AirP6ThreatSlots();i++){
        float fx,fy;if(AirFollowerAt(i,&fx,&fy)){
            int x=ox+(int)(fx*unit),y=oy+(int)(fy*unit);
            int r=unit/11+2;
            BlendRectWin(x-r,y-r,x+r+1,y+r+1,AirFollowerStunned(i)?0x8acde5:0xdc6248,1);
        }
    }
    BlendRectWin(x-5,y-5,x+6,y+6,0xffeed5,1);
}
