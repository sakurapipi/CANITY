/* Local axes are right, up, towards the lens. Keep deployed props fixed
   in the room, so walking round them also reveals the rear hardware. */
typedef struct { V3 origin; float scale; int hand; } FieldProp3;
static V3 fieldPoint3(FieldProp3 t,float x,float h,float f){
    V3 delta=t.hand?v3(x,h,-f):v3(x,-f,h);
    return plus3(t.origin,times3(delta,t.scale));
}
#define FP(X,H,F) fieldPoint3(t,(X),(H),(F))
#define STRUT(A,B,R,S,C,N) bar3((A),(B),size*(R),size*(S),(C),solid,(N))
static void decoy3(V3 p,float size,int hand,int armed){
    FieldProp3 t={p,size,hand};
    int solid=hand?VOL_HAND:VOL_SOLID,lamp=hand?VOL_HAND_LIT:VOL_LAMP;
    /* Waxed coat, threadbare scarf, jointed stuffed limbs. */
    STRUT(FP(0,-.40f,0),FP(0,.34f,0),.396f,.30f,0x614237,10);
    STRUT(FP(0,.26f,0),FP(0,.46f,0),.36f,.31f,0x842e26,10);
    STRUT(FP(.19f,.33f,.28f),FP(.32f,-.14f,.25f),.09f,.056f,0x932e21,5);
    for(int s=-1;s<=1;s+=2){
        V3 elbow=FP(s*.56f,-.09f,.07f),wrist=FP(s*.49f,-.30f,.32f);
        STRUT(FP(s*.26f,.22f,0),elbow,.165f,.125f,0x74503a,7);
        STRUT(elbow,wrist,.129f,.105f,0x533a31,7);
        bulb3(wrist,size*.14f,size*.14f,size*.14f,0xb29469,solid);
        STRUT(FP(s*.19f,-.32f,0),FP(s*.29f,-.53f,.38f),.16f,.142f,0x493631,7);
        STRUT(FP(s*.29f,-.53f,.35f),FP(s*.29f,-.49f,.58f),.166f,.146f,0x2b211d,8);
    }
    /* Burlap face with one enamel button and a crossed repair. */
    bulb3(FP(-.025f,.824f,0),size*.458f,size*.458f,size*.458f,0xb89b72,solid);
    STRUT(FP(-.19f,.886f,.35f),FP(-.19f,.886f,.435f),.11f,.092f,0x241a17,10);
    for(int s=-1;s<=1;s+=2){
        STRUT(FP(-.19f+s*.035f,.886f,.434f),FP(-.19f+s*.035f,.886f,.448f),.016f,.015f,0xc09c6a,5);
        STRUT(FP(.066f,.855f+s*.079f,.42f),FP(.232f,.855f-s*.079f,.36f),.023f,.018f,0x341714,5);
    }
    STRUT(FP(-.235f,.71f,.37f),FP(-.018f,.633f,.389f),.019f,.022f,0x401611,5);
    STRUT(FP(-.018f,.633f,.389f),FP(.189f,.725f,.36f),.022f,.013f,0x401611,5);
    for(int i=-2;i<=2;i++){
        float x=i*.078f,h=.637f+.029f*abs(i),f=.395f-.012f*abs(i);
        STRUT(FP(x-.055f,h+.052f,f+.024f),FP(x-.015f,h-.047f,f-.019f),.011f,.012f,0x321e18,4);
    }
    /* Clockwork lure grille, rear winding key, lamp tied to arming. */
    STRUT(FP(0,-.025f,.265f),FP(0,-.025f,.396f),.22f,.202f,0xb07944,10);
    STRUT(FP(0,-.025f,.396f),FP(0,-.025f,.41f),.166f,.166f,0x241e1a,10);
    for(int i=-1;i<=1;i++){
        float h=-.025f+.067f*i;
        STRUT(FP(-.133f,h,.417f),FP(.133f,h,.417f),.013f,.013f,0x9c724b,5);
    }
    STRUT(FP(0,0,-.31f),FP(0,0,-.54f),.05f,.043f,0x8b6134,6);
    STRUT(FP(-.18f,0,-.54f),FP(.18f,0,-.54f),.046f,.046f,0xcd955c,6);
    if(armed)bar3(FP(0,.178f,.35f),FP(0,.178f,.41f),.044f*size,.04f*size,0xff9836,lamp,7);
}
static void acoustic3(V3 p,float size,int hand,int powered){
    FieldProp3 t={p,size,hand};
    int solid=hand?VOL_HAND:VOL_SOLID,lamp=hand?VOL_HAND_LIT:VOL_LAMP;
    /* Recessed absorber, copper seals and ribbed outer cage. */
    STRUT(FP(0,-.46f,0),FP(0,.55f,0),.315f,.315f,0x16232a,12);
    for(int i=-3;i<=3;i++){
        float h=i*.105f+.046f;
        STRUT(FP(0,h,0),FP(0,h+.033f,0),.373f,.36f,0x546168,12);
    }
    for(int s=-1;s<=1;s+=2){
        float h=.05f+s*.403f;
        bar3(FP(0,h,0),FP(0,h+s*.046f,0),size*.38f,size*.38f,
            powered?0x75eee6:0x52a9af,powered?lamp:solid,12);
        STRUT(FP(0,h+s*.046f,0),FP(0,h+s*.123f,0),.414f,.41f,0xad7746,12);
        STRUT(FP(0,h+s*.123f,0),FP(0,h+s*.268f,0),.407f,.275f,0x46565c,12);
        STRUT(FP(s*.38f,-.44f,0),FP(s*.38f,.55f,0),.052f,.052f,0x879393,6);
        if(powered)STRUT(FP(s*.28f,-.42f,0),FP(s*.57f,-.664f,0),.066f,.049f,0x666763,6);
    }
    STRUT(FP(0,.716f,0),FP(0,.775f,0),.226f,.205f,0x262f35,10);
    STRUT(FP(0,.774f,0),FP(0,.826f,0),.117f,.108f,0xb16639,10);
    /* Concentric acoustic pickup and a narrow illuminated signal meter. */
    STRUT(FP(0,.067f,.29f),FP(0,.067f,.397f),.237f,.209f,0xa27c54,12);
    STRUT(FP(0,.067f,.397f),FP(0,.067f,.419f),.172f,.151f,0x182528,12);
    for(int i=-2;i<=2;i++){
        float x=.047f*i,h=.105f-.034f*abs(i);
        bar3(FP(x,.067f-h,.428f),FP(x,.067f+h,.428f),.012f*size,.012f*size,0x79d8df,lamp,5);
    }
}
#undef STRUT
#undef FP
void VolumeDampener(float x,float y){
    acoustic3(v3(x,y,.16f),.22f,0,1);
}
