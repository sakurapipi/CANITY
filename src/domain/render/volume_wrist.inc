#include "system_256.h"
/* The meter is part of the hand rig. No inventory changes, map reveals
   or simulation RNG. The target stays latched until the lock opens. */
#include "wrist_target.h"
#include "room_theme.h"
#include "map_rooms.h"
#include "config_256.h"
#include "state.h"

/* A tapered band concentric with the sleeve. Use the arm's own axis and
   radii, including during a swing. Only the outward facet carries a dial. */
static void wristBand3(V3 elbow,V3 span,float lo,float hi,float lift,unsigned color){
    bar3(plus3(elbow,times3(span,lo)),plus3(elbow,times3(span,hi)),
         .064f-.023f*lo+lift,.064f-.023f*hi+lift,color,VOL_HAND,24);
}
static V3 meterPoint3(V3 c,V3 right,V3 up,V3 normal,float scale,float x,float y,float z){
    V3 offset=plus3(plus3(times3(right,x),times3(up,y)),times3(normal,z));
    return plus3(c,times3(offset,scale));
}
#define MP(X,Y,Z) meterPoint3(c,right,up,normal,r,(X),(Y),(Z))
static void wristMeter3(V3 elbow,V3 grip){
    V3 span=minus3(grip,elbow),up=unit3(span);
    const float center=.69f,r=.0205f;
    V3 anchor=plus3(elbow,times3(span,center));
    V3 right=unit3(cross3(up,anchor));
    V3 normal=unit3(cross3(up,right)); /* project the eye direction onto the strap */
    V3 c=plus3(anchor,times3(normal,.064f-.023f*center+.006f));
    float half=.016f/sqrtf(dot3(span,span));
    wristBand3(elbow,span,center-half,center+half,.0024f,0x4d3528);
    for(int k=-1;k<=1;k+=2){
        float seam=center+k*half*.86f;
        wristBand3(elbow,span,seam-.008f,seam+.008f,.0031f,0x93734f);
        bar3(MP(.81f*k,-.49f,-.25f),MP(.81f*k,.49f,-.25f),
             .003f,.003f,0x806749,VOL_HAND,8);
    }
    bar3(MP(0,0,-.31f),MP(0,0,-.13f),r*1.13f,r*1.13f,0x232629,VOL_HAND,18);
    bar3(MP(0,0,-.13f),MP(0,0,0),r*1.09f,r*1.035f,0xa68252,VOL_HAND,24);
    bar3(MP(0,0,0),MP(0,0,.03f),r*.973f,r*.942f,0x272622,VOL_HAND,24);
    unsigned vaultMask=0;
    int live=CanityRules256Active();
    if(live && roomTheme.active)
        for(int i=0;i<containerCount && i<MAX_CONTAINERS;i++)
            if(RoomThemeVaultChest(i))vaultMask |= 1u<<i;
    const unsigned needleKey=(unsigned)roomSeedUsed^g_c256.runUidLo^(unsigned)currentLevel*2654435761u;
    const float response=Sys256BoonScale(END_BOON_MECH_INSTINCT,.15f);
    float reading=0;unsigned lamp=0;int digits=-1;
    int mode=WristRead257(&reading,&lamp,&digits);
    const Container *targets=containers;
    Container nearby[MAX_CONTAINERS];
    if(!mode && VerticalActive()){
        int deck=VerticalCell(posX,posY).story;
        memcpy(nearby,containers,sizeof nearby);
        for(int k=0;k<containerCount && k<MAX_CONTAINERS;k++)
            if(deck<0 || VerticalCell(nearby[k].x,nearby[k].y).story!=deck)nearby[k].active=0;
        targets=nearby;
    }
    int id=mode ? -1 : WristSelectResponsive(targets,containerCount,currentLevel,posX,posY,live,vaultMask,
                       roomTheme.spent,floorTime,needleKey,.6f/response);
    bar3(MP(0,0,.03f),MP(0,0,.052f),r*.886f,r*.886f,0x938966,(mode || id>=0)?VOL_HAND_LIT:VOL_HAND,24);
    for(int j=0;j<4;j++){
        float a=j*tau3/4+.7854f,x=.996f*cosf(a),y=.996f*sinf(a);
        bar3(MP(x,y,0),MP(x,y,.056f),r*.054f,r*.046f,0x454039,VOL_HAND,6);
        bar3(MP(x-.023f,y,.058f),MP(x+.023f,y,.058f),r*.01f,r*.01f,0xb59871,VOL_HAND,4);
    }
    for(int j=-10;j<=10;j++){
        float a=j*.066f,x=sinf(a),y=cosf(a),inner=(j%5==0)?.95f:1.04f;
        float stroke=(j%5==0)?.022f:.010f;
        bar3(MP(x*inner,y*inner-.39f,.065f),MP(x*1.15f,y*1.15f-.39f,.065f),
             r*stroke,r*stroke,!j?0x12483f:0x261d19,VOL_HAND,4);
    }
    float angle=0;
    unsigned pilot=0x211f1d;
    if(id>=0){
        float dx=containers[id].x-posX,dy=containers[id].y-posY;
        float front=dx*dirX+dy*dirY,side=dy*dirX-dx*dirY;
        /* Back hemisphere pegs left/right; amber tells it apart from
           a forward target. Zero is aligned with the centre index. */
        angle=.66f*fmaxf(-1,fminf(1,atan2f(side,front)/1.5707963f));
        pilot=front<0?0xd0661e:fabsf(angle)<.056f?0x48d8b7:0x594a30;
    }
    static WristNeedleState needle;
    if(live)angle=WristNeedleResponse(&needle,angle,floorTime,needleKey,response,id>=0);
    else needle.valid=0; /* old wrist remains immediate and geometrically accurate */
    V3 pivot=MP(0,-.39f,.107f);
    if(mode){angle=reading;pilot=lamp;}
    if(id>=0 || (mode && digits>=0))bar3(pivot,MP(1.12f*sinf(angle),1.12f*cosf(angle)-.39f,.108f),
         .046f*r,.019f*r,0xac1810,VOL_HAND_LIT,6);
    bar3(pivot,MP(0,-.39f,.163f),r*.136f,r*.108f,0x29221e,VOL_HAND,9);
    if(mode && digits>=0 && VHOpen() && VHWristDelta()){
        int ascend=VHWristDelta()>0;
        unsigned ink=ascend?0xffbd5b:0x61ece1;
        float t=ascend?1:-1;
        for(int j=0;j<abs(VHWristDelta());j++){
            float v=.06f+.17f*j;
            for(int side=-1;side<=1;side+=2)
                bar3(MP(.66f+side*.083f,v,.128f),MP(.66f,v+t*.1f,.128f),r*.018f,r*.018f,ink,VOL_HAND_LIT,5);
        }
    }
    if(mode && digits>=0){
        static const unsigned masks[]={63,6,91,79,102,109,125,7,127,111};
        static const float seg[][4]={{-1,2,1,2},{1,2,1,0},{1,0,1,-2},{1,-2,-1,-2},{-1,-2,-1,0},{-1,0,-1,2},{-1,0,1,0}};
        int count=1;
        for(int n=digits;n>=10;n/=10)count++;
        if(count<=5)for(int j=0;j<count;j++,digits/=10){
            float u=(.5f*(count-1)-j)*.195f;
            for(int k=0;k<7;k++)if(masks[digits%10]&(1u<<k))
                bar3(MP(u+seg[k][0]*.061f,.10f+seg[k][1]*.065f,.08f),MP(u+seg[k][2]*.061f,.10f+seg[k][3]*.065f,.08f),r*.018f,r*.018f,0x152320,VOL_HAND_LIT,4);
        }
    }
    bar3(MP(0,-.69f,.066f),MP(0,-.69f,.105f),r*.095f,r*.083f,pilot,VOL_HAND_LIT,8);
}
#undef MP
