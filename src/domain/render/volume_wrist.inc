/* The meter is part of the hand rig. No inventory changes, map reveals
   or simulation RNG. The target stays latched until the lock opens. */
static int meterChest3(void){
    static unsigned previousLocks,opened,layout;
    static int target=-1;
    unsigned signature=2166136261u^(unsigned)currentLevel,locked=0,available=0;
    for(int i=0;i<containerCount&&i<MAX_CONTAINERS;i++){
        Container *c=&containers[i];
        signature=(signature^(unsigned)(c->x*128))*16777619u;
        signature=(signature^(unsigned)(c->y*128))*16777619u;
        if(!c->active||c->searched||c->mimicHost)continue;
        available|=1u<<i;
        if(c->locked)locked|=1u<<i;
    }
    if(signature!=layout){layout=signature;previousLocks=opened=0;target=-1;}
    opened=(opened|previousLocks)&~locked;
    previousLocks=locked;
    unsigned pending=locked?locked:available&~opened;
    if(target>=0 && (pending&(1u<<target)))return target;
    target=-1;
    float best=1.e20f;
    for(int i=0;i<containerCount&&i<MAX_CONTAINERS;i++)if(pending&(1u<<i)){
        float d=Dist2(posX,posY,containers[i].x,containers[i].y);
        if(d<best){target=i;best=d;}
    }
    return target;
}
static V3 meterPoint3(V3 c,float scale,float x,float y,float z){
    return plus3(c,times3(v3(x+.075f*y,y-.075f*x,-z),scale));
}
#define MP(X,Y,Z) meterPoint3(c,r,(X),(Y),(Z))
static void wristMeter3(V3 cuff){
    float z=.304f,halfX=z/camera3.tone[0],halfY=z/camera3.tone[1];
    float r=fminf(.045f,.202f*fminf(halfX,halfY));
    V3 c=v3(fminf(halfX*.66f,cuff.x-.018f),-halfY*.69f+.002f*sinf(bobPhase),z);
    /* Articulated strap follows the wrist; place the face just forward
       of the sleeve even at the narrowest FOV. */
    bar3(cuff,MP(.22f,.18f,-.66f),.044f,r*.77f,0x392a22,VOL_HAND,10);
    bar3(MP(.17f,-1.8f,-.75f),MP(.08f,-.32f,-.53f),r*.62f,r*.63f,0x503c2f,VOL_HAND,8);
    bar3(MP(0,0,-.48f),MP(0,0,-.13f),r*1.13f,r*1.13f,0x232629,VOL_HAND,18);
    bar3(MP(0,0,-.13f),MP(0,0,0),r*1.09f,r*1.035f,0xa68252,VOL_HAND,24);
    bar3(MP(0,0,0),MP(0,0,.03f),r*.973f,r*.942f,0x272622,VOL_HAND,24);
    bar3(MP(0,0,.03f),MP(0,0,.052f),r*.886f,r*.886f,0x938966,VOL_HAND_LIT,24);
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
    int id=meterChest3();
    float angle=-.84f;
    unsigned pilot=0x211f1d;
    if(id>=0){
        float dx=containers[id].x-posX,dy=containers[id].y-posY;
        float front=dx*dirX+dy*dirY,side=dy*dirX-dx*dirY;
        /* Back hemisphere pegs left/right; amber tells it apart from
           a forward target. Zero is aligned with the centre index. */
        angle=.66f*fmaxf(-1,fminf(1,atan2f(side,front)/1.5707963f));
        pilot=front<0?0xd0661e:fabsf(angle)<.056f?0x48d8b7:0x594a30;
    }
    V3 pivot=MP(0,-.39f,.107f);
    bar3(pivot,MP(1.12f*sinf(angle),1.12f*cosf(angle)-.39f,.108f),
         .046f*r,.019f*r,0xac1810,VOL_HAND_LIT,6);
    bar3(pivot,MP(0,-.39f,.163f),r*.136f,r*.108f,0x29221e,VOL_HAND,9);
    bar3(MP(0,-.69f,.066f),MP(0,-.69f,.105f),r*.095f,r*.083f,pilot,VOL_HAND_LIT,8);
}
#undef MP
