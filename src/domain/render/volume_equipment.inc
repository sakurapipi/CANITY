#include "volume_field_tools.inc"
static void item3(int id,V3 p,float size,int hand,int ability){
    static const unsigned paint[]={0xffbc52,0x938378,0x7a807c,0x40bbaa,0xb695cb,0x8b593b,0x65cbf7,0x78acbd,0xab99d7,0x84c788,0xb66b38,0xdbc284,0xab5779,0xd15b44};
    int solid=hand?VOL_HAND:VOL_SOLID,lamp=hand?VOL_HAND_LIT:VOL_LAMP;
    unsigned ink=paint[(unsigned)id%14];
    V3 up=hand?v3(0,size,0):v3(0,0,size);
    V3 across=v3(size,0,0),fore=hand?v3(0,0,size):v3(0,size,0);
    if(id==0){
        bar3(minus3(p,times3(up,.65f)),plus3(p,times3(up,.37f)),size*.24f,size*.14f,0xa04530,solid,7);
        for(int j=0;j<2;j++)bar3(minus3(p,times3(up,.43f-.13f*j)),minus3(p,times3(up,.38f-.13f*j)),size*.22f,size*.22f,0xa99061,solid,7);
        /* The reserve in the glove is capped, not a second burning lamp.
           Only the deployed flare shows a flame. This is visual, not an item rule. */
        if(hand){
            V3 collar=plus3(p,times3(up,.36f));
            bar3(collar,plus3(collar,times3(up,.25f)),size*.167f,size*.158f,0x714c3d,solid,7);
            return;
        }
        V3 wick=plus3(p,times3(up,.36f)),mid=plus3(wick,times3(up,.29f));
        bar3(wick,mid,size*.11f,size*.22f,0xdb8d43,lamp,6);
        bar3(mid,plus3(plus3(mid,times3(up,.43f)),times3(across,.115f)),size*.22f,0,0xe9b974,lamp,6);
        return;
    }
    if(id==1){
        bar3(minus3(p,times3(up,.32f)),p,size*.37f,size*.63f,0x686e73,solid,6);
        bar3(p,plus3(plus3(p,times3(up,.33f)),times3(across,-.12f)),size*.63f,size*.24f,0x949d9e,solid,6);
        return;
    }
    if(id==2){
        bar3(minus3(p,times3(up,.47f)),plus3(p,times3(up,.33f)),size*.45f,size*.43f,0x7b8183,solid,8);
        V3 ring=plus3(p,times3(up,.51f));
        for(int k=0;k<7;k++){
            float a=k*tau3/7,b=(k+1)*tau3/7;
            V3 l=plus3(ring,plus3(times3(across,.23f*cosf(a)),times3(up,.23f*sinf(a))));
            V3 r=plus3(ring,plus3(times3(across,.23f*cosf(b)),times3(up,.23f*sinf(b))));
            bar3(l,r,.044f*size,.044f*size,0xa4a79c,solid,5);
        }return;
    }
    if(id==3){
        bar3(minus3(p,times3(up,.57f)),plus3(p,times3(up,.31f)),size*.42f,size*.38f,0xae9e56,solid,8);
        V3 spout=plus3(p,times3(up,.3f));
        bar3(spout,plus3(plus3(spout,times3(up,.43f)),times3(across,.27f)),size*.18f,size*.09f,0xcabb79,solid,6);
        return;
    }
    if(id==4){
        bulb3(p,size*.39f,size*.33f,size*.32f,0x606977,solid);
        for(int s=-1;s<=1;s+=2){
            V3 a=plus3(p,times3(across,.24f*s));
            bar3(a,plus3(a,times3(up,1.04f)),size*.095f,size*.078f,0xa4b4b9,solid,6);
        }
        V3 badge=minus3(p,times3(fore,.29f));
        bar3(badge,minus3(badge,times3(fore,.02f)),size*.105f,size*.105f,0x668c91,solid,8);
        return;
    }
    if(id==5){decoy3(p,size,hand,0);return;}
    if(id==7 && !ability){acoustic3(p,size,hand,0);return;}
    float width=id==4?.22f:id==3?.59f:.43f;
    bar3(minus3(p,times3(up,.69f)),plus3(p,times3(up,.49f)),width*size,.81f*width*size,ink,solid,8);
    bar3(plus3(p,times3(up,.45f)),plus3(p,times3(up,.87f)),.35f*size,.27f*size,0x333539,solid,8);
    for(int i=0;i<1+id%3;i++){
        V3 a=plus3(p,times3(up,-.46f+i*.24f));
        bar3(a,plus3(a,times3(up,.085f)),size*width,size*width,ink,lamp,8);
    }
    if(id>=6||id==4)for(int j=-1;j<=1;j+=2){
        V3 a=plus3(p,v3(j*size*.32f,0,0));
        bar3(a,plus3(a,times3(up,1.2f)),.081f*size,.062f*size,0xb1aca2,solid,5);
    }
}
#include "echo_marks.h"
static void effects3(void){
    if(echoScanT>0)for(int i=0;i<3;i++){
        float age=(6-echoScanT-.24f*i)/1.35f;
        if(age>0&&age<1)VolumeGround(echoScanX,echoScanY,age*ECHO_RADIUS,0x61d1ba,0);
    }
    for(int i=0;i<MAX_THROWN;i++)if(thrown[i].active){
        V3 p=v3(thrown[i].x,thrown[i].y,fmaxf(.071f,thrown[i].z));
        glow3(p,.061f,0xffae49);
        if(i<4){
            float *q=camera3.light[i];
            q[0]=p.x;q[1]=p.y;q[2]=p.z+.12f+VerticalHeight(p.x,p.y);
            if(gallery3 && VHCourt((int)p.x,(int)p.y,3)){
                int a,b,u,v;VHOffset(VHDeck((int)posX,(int)posY),&a,&b);
                VHOffset(VHDeck((int)p.x,(int)p.y),&u,&v);q[0]+=a-u;q[1]+=b-v;
            }q[3]=fminf(1,thrown[i].life/8)*1.35f;
        }
    }
    for(int i=0;i<MAX_SMOKE&&i<4;i++)if(smokes[i].active){
        float *s=camera3.smoke[i];
        s[0]=smokes[i].x;s[1]=smokes[i].y;
        if(CanityRules256Active()){
            /* Negative z denotes RC footprint radius. Positive z keeps the
               historical spherical fog path and constant-buffer ABI. */
            s[2]=-SmokeCloudRadius(&smokes[i]);s[3]=.95f*SmokeCloudDensity(&smokes[i]);
        }else{s[2]=.62f;s[3]=fminf(.95f,smokes[i].life*.44f);}
    }
    for(int i=0;i<MAX_GLUE;i++)if(glues[i].active){
        V3 p=v3(glues[i].x,glues[i].y,.007f);
        bar3(p,plus3(p,v3(0,0,.003f)),GLUE_RADIUS,GLUE_RADIUS,0x236c71,VOL_WET,24);
        VolumeGround(p.x,p.y,GLUE_RADIUS,0x508982,1);
    }
    for(int i=0;i<MAX_SHOTS;i++)if(shot[i].active){
        int k=shot[i].kind;
        item3(k>=TOOL_SHOT_FIRST?k-TOOL_SHOT_FIRST+7:k==14?5:k==10?4:k>=12?6:k==4?2:k==8?3:k,
            v3(shot[i].x,shot[i].y,(VHOpen()?.44f*shot[i].z:fminf(1.36f,.44f*shot[i].z))),.092f,0,0);
    }
    for(int i=0;i<MAX_DECOY;i++)if(decoysArr[i].active){
        Decoy *d=&decoysArr[i];decoy3(v3(d->x,d->y,.171f),.24f,0,d->armed);
        if(d->armed)VolumeGround(d->x,d->y,.36f,0x73a2c2,1);
    }
    for(int i=0;i<MAX_MONEYBAG;i++)if(MoneyBagAmount(i)>0){
        V3 p=v3(MoneyBagX(i),MoneyBagY(i),.123f);
        bulb3(p,.15f,.126f,.127f,0x976933,VOL_SOLID);
        glow3(plus3(p,v3(0,0,.132f)),.036f,0xdeaa3c);
    }
    for(int i=0;i<SUSP_MAX;i++)if(susp[i].strength>0&&susp[i].source==SUSP_THROW)
        VolumeGround(susp[i].x,susp[i].y,.135f+.07f*sinf(clock3*4),0x81a5c6,1);
    if(slashActive)VolumeGround(slashX,slashY,.29f,0xcddec8,1);
    for(int i=0;i<MAX_SHOTS*SHARD_COUNT;i++)if(shards_debris[i].active)
        slab3(v3(shards_debris[i].x,shards_debris[i].y,.015f+shards_debris[i].z*.1f),.03f,.019f,.013f,0xabcbcd,VOL_SOLID);
}
#include "volume_wrist.inc"
static void hands3(void){
    float watch=WristLift257();
    if(hiddenIn>=0 && watch<=0)return;
    float bob=sinf(bobPhase)*.005f;
    float t=fmaxf(0,1-wrenchSwingFxT/(WRENCH_SWING_TIME*1.9f));
    float push=sinf(fminf(1,t*1.8f)*3.14159f);
    float lift=fmaxf(0,.63f-1.f/camera3.tone[1])*.40f;
    float inset=fmaxf(0,.85f-1.f/camera3.tone[0])*.255f;
    V3 elbow=v3(.24f-inset,-.31f+lift,.29f);
    V3 grip=v3(.184f-inset+bob-.052f*push,-.159f+lift+fabsf(bob)+.041f*push,.41f+.067f*push);
    elbow=plus3(elbow,v3(-.025f*watch,.134f*watch,-.084f*watch));
    grip=plus3(grip,v3(-.148f*watch,.10f*watch,-.107f*watch));
    /* Roll the tool out of the cuff as the wrist turns towards the eye. */
    V3 axis=unit3(v3(.16f-.3f*push+.44f*watch,.81f-.46f*push,.41f+push-.30f*watch));
    V3 side=unit3(cross3(axis,v3(0,0,1)));
    V3 top=plus3(grip,times3(axis,.154f));
    bar3(elbow,grip,.064f,.041f,0x343c40,VOL_HAND,24);
    /* Canvas on the tool hand. */
    V3 cuff=plus3(grip,v3(.016f,-.042f,-.030f));
    bar3(cuff,plus3(cuff,v3(-.003f,.017f,.012f)),.044f,.043f,0x5b584c,VOL_HAND,8);
    bulb3(plus3(grip,v3(.021f,-.003f,.012f)),.037f,.049f,.024f,0x49362b,VOL_HAND);
    bar3(plus3(grip,v3(-.02f,-.018f,-.019f)),plus3(grip,v3(.012f,.041f,-.021f)),.012f,.011f,0x80634c,VOL_HAND,7);
    bar3(minus3(grip,times3(axis,.112f*(1-.65f*watch))),top,.016f,.014f,0x677277,VOL_HAND,8);
    for(int k=0;k<4;k++){
        V3 p=plus3(grip,times3(axis,.019f*k-.027f));
        bulb3(p,.032f,.015f,.028f,k%2?0x53433a:0x655346,VOL_HAND);
    }
    /* Asymmetric forged jaws and a worn inner cutting, not a symmetric garden fork. */
    bar3(minus3(top,times3(side,.042f)),plus3(top,times3(side,.043f)),.024f,.022f,0x879396,VOL_HAND,8);
    for(int i=-1;i<=1;i+=2){
        V3 p=plus3(top,times3(side,i*.034f));
        V3 jaw=plus3(p,plus3(times3(side,i*.004f),times3(axis,i<0?.054f:.039f)));
        bar3(p,jaw,i<0?.019f:.015f,.012f,0x929897,VOL_HAND,6);
        bar3(jaw,plus3(jaw,times3(side,-i*.009f)),.012f,.007f,0xb3b4a4,VOL_HAND,5);
    }
    V3 adjust=plus3(top,v3(0,0,-.019f));
    bar3(minus3(adjust,times3(side,.017f)),plus3(adjust,times3(side,.017f)),.008f,.008f,0x525954,VOL_HAND,8);
    for(int i=0;i<3;i++){
        V3 tooth=plus3(adjust,times3(side,-.012f+.011f*i));
        bar3(tooth,plus3(tooth,times3(side,.003f)),.009f,.009f,0xa4aaa0,VOL_HAND,6);
    }
    for(int j=0;j<4;j++){
        V3 p=plus3(grip,times3(axis,.054f+.008f*j));
        bar3(p,plus3(p,times3(axis,.004f)),.018f,.018f,0x3c3126,VOL_HAND,8);
    }
    wristMeter3(elbow,grip);
    int id=throwSelected;
    int role=protocolRun.role;
    int ability=role==3?ProtocolAbilityRemaining()>0||ProtocolShieldImpact()>0:ProtocolAbilityRemaining()>0&&ProtocolAbilityAge()<.85f;
    if(ability||(id>=0&&id<ITEM_SLOT_COUNT&&InventoryCount(id)>0)){
        V3 p=v3(-.135f-bob,-.171f+fabsf(bob),.407f);
        bar3(v3(-.21f,-.29f,.29f),p,.052f,.039f,0x4d403a,VOL_HAND,8);
        /* No wearable light prop: the real switch controls the world beam only. */
        V3 held=plus3(p,v3(0,.043f,0));
        item3(ability?role+7:id,held,.055f,1,ability);
        bulb3(plus3(p,v3(-.006f,.019f,.005f)),.039f,.03f,.033f,0x59483c,VOL_HAND);
        for(int k=0;k<4;k++){
            V3 knuckle=plus3(p,v3(-.034f,.009f+.011f*k,-.011f));
            bar3(knuckle,plus3(knuckle,v3(.022f,.007f,-.016f)),.008f,.007f,0x695643,VOL_HAND,6);
        }
        bar3(plus3(p,v3(.026f,.002f,0)),plus3(p,v3(.03f,.043f,-.01f)),.013f,.009f,0x6f5c49,VOL_HAND,6);
        if(ability&&role==3)slab3(plus3(p,v3(0,.044f,.078f)),.23f,.25f,.013f,0x486064,VOL_HAND);
    }
}
