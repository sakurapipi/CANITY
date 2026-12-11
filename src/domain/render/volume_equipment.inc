static void item3(int id,V3 p,float size,int hand){
    static const unsigned paint[]={0xffbc52,0x938378,0x7a807c,0x40bbaa,0xb695cb,0x8b593b,0x65cbf7,0x78acbd,0xab99d7,0x84c788,0xb66b38,0xdbc284,0xab5779,0xd15b44};
    int solid=hand?VOL_HAND:VOL_SOLID,lamp=hand?VOL_HAND_LIT:VOL_LAMP;
    unsigned ink=paint[(unsigned)id%14];
    V3 up=hand?v3(0,size,0):v3(0,0,size);
    if(id<2){bulb3(p,size*.61f,size*.54f,size*.58f,ink,id==0?lamp:solid);return;}
    if(id==5){
        bulb3(p,size*.51f,size*.6f,size*.52f,ink,solid);
        bulb3(plus3(p,times3(up,.8f)),size*.44f,size*.44f,size*.44f,0xae9873,solid);
        for(int i=-1;i<=1;i+=2)bar3(p,plus3(p,v3(i*size*.9f,.01f,.01f)),size*.18f,size*.12f,ink,solid,6);
        return;
    }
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
            q[0]=p.x;q[1]=p.y;q[2]=p.z+.12f;q[3]=fminf(1,thrown[i].life/8)*1.35f;
        }
    }
    for(int i=0;i<MAX_SMOKE&&i<4;i++)if(smokes[i].active){
        float *s=camera3.smoke[i];
        s[0]=smokes[i].x;s[1]=smokes[i].y;s[2]=.62f;s[3]=fminf(.95f,smokes[i].life*.44f);
    }
    for(int i=0;i<MAX_GLUE;i++)if(glues[i].active){
        V3 p=v3(glues[i].x,glues[i].y,.007f);
        bar3(p,plus3(p,v3(0,0,.003f)),GLUE_RADIUS,GLUE_RADIUS,0x236c71,VOL_WET,24);
        VolumeGround(p.x,p.y,GLUE_RADIUS,0x508982,1);
    }
    for(int i=0;i<MAX_SHOTS;i++)if(shot[i].active){
        int k=shot[i].kind;
        item3(k>=TOOL_SHOT_FIRST?k-TOOL_SHOT_FIRST+7:k==14?5:k==10?4:k>=12?6:k==4?2:k==8?3:k,
            v3(shot[i].x,shot[i].y,fminf(1.36f,.44f*shot[i].z)),.092f,0);
    }
    for(int i=0;i<MAX_DECOY;i++)if(decoysArr[i].active){
        Decoy *d=&decoysArr[i];item3(5,v3(d->x,d->y,.171f),.24f,0);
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
static void hands3(void){
    if(hiddenIn>=0)return;
    float bob=sinf(bobPhase)*.005f;
    float t=fmaxf(0,1-wrenchSwingFxT/(WRENCH_SWING_TIME*1.9f));
    float push=sinf(fminf(1,t*1.8f)*3.14159f);
    V3 grip=v3(.184f+bob-.052f*push,-.159f+fabsf(bob)+.041f*push,.41f+.067f*push);
    V3 axis=unit3(v3(.16f-.3f*push,.81f-.46f*push,.41f+push));
    V3 side=unit3(cross3(axis,v3(0,0,1)));
    V3 top=plus3(grip,times3(axis,.154f));
    bar3(v3(.24f,-.31f,.29f),grip,.064f,.041f,0x30363b,VOL_HAND,9);
    bulb3(plus3(grip,v3(.021f,-.003f,.012f)),.037f,.049f,.024f,0x49362b,VOL_HAND);
    bar3(plus3(grip,v3(-.02f,-.018f,-.019f)),plus3(grip,v3(.012f,.041f,-.021f)),.012f,.011f,0x80634c,VOL_HAND,7);
    bar3(minus3(grip,times3(axis,.112f)),top,.016f,.014f,0x827966,VOL_HAND,8);
    for(int k=0;k<4;k++){
        V3 p=plus3(grip,times3(axis,.019f*k-.027f));
        bulb3(p,.032f,.015f,.028f,k%2?0x53433a:0x655346,VOL_HAND);
    }
    bar3(minus3(top,times3(side,.042f)),plus3(top,times3(side,.043f)),.024f,.022f,0x977e60,VOL_HAND,8);
    for(int i=-1;i<=1;i+=2){
        V3 p=plus3(top,times3(side,i*.034f));
        bar3(p,plus3(p,times3(axis,.047f)),.016f,.011f,0xa69a85,VOL_HAND,6);
    }
    for(int i=0;i<2;i++){
        V3 p=plus3(top,times3(side,(i?-.024f:.024f)));
        bulb3(plus3(p,v3(0,0,-.019f)),.009f,.008f,.009f,0x45403c,VOL_HAND);
    }
    for(int j=0;j<4;j++){
        V3 p=plus3(grip,times3(axis,.054f+.008f*j));
        bar3(p,plus3(p,times3(axis,.004f)),.018f,.018f,0x3c3126,VOL_HAND,8);
    }
    int id=throwSelected;
    int role=protocolRun.role;
    int ability=role==3?ProtocolAbilityRemaining()>0||ProtocolShieldImpact()>0:ProtocolAbilityRemaining()>0&&ProtocolAbilityAge()<.85f;
    if(ability||(id>=0&&id<ITEM_SLOT_COUNT&&InventoryCount(id)>0)){
        V3 p=v3(-.135f-bob,-.171f+fabsf(bob),.407f);
        bar3(v3(-.21f,-.29f,.29f),p,.052f,.039f,0x4d403a,VOL_HAND,8);
        V3 held=plus3(p,v3(0,.043f,0));
        item3(ability?role+7:id,held,.055f,1);
        bulb3(plus3(p,v3(-.006f,.019f,.005f)),.039f,.03f,.033f,0x59483c,VOL_HAND);
        for(int k=0;k<4;k++){
            V3 knuckle=plus3(p,v3(-.034f,.009f+.011f*k,-.011f));
            bar3(knuckle,plus3(knuckle,v3(.022f,.007f,-.016f)),.008f,.007f,0x695643,VOL_HAND,6);
        }
        bar3(plus3(p,v3(.026f,.002f,0)),plus3(p,v3(.03f,.043f,-.01f)),.013f,.009f,0x6f5c49,VOL_HAND,6);
        if(ability&&role==3)slab3(plus3(p,v3(0,.044f,.078f)),.23f,.25f,.013f,0x486064,VOL_HAND);
    }
}
