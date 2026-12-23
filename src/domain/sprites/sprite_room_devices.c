/* Industrial room landmarks. Three baked states per identity, not seven recolors.
 * Authoring remains on the 256px logical canvas; no camera/postprocess transforms. */
#include "sprite_bake.h"
#include "common.h"
#include "art.h"
static const unsigned roomAccent[7]={0xD59C52,0x7EB1D1,0x7CDEED,0x93CDB7,0xCEDDEB,0xB93228,0x9C3A38};
static void DeviceRivet(float x,float y) {
    cvEllipse(x,y,3,3,0x101416,1);cvEllipse(x-1,y-1,1,1,0xA7ADA6,.8f);
}
static void DeviceBase(int theme) {
    cvEllipse(128,238,theme==4?87:65,8,0x09100f,.66f);
    switch(theme){
    case 0:cvEllipse(128,217,64,18,0x434940,1);break;
    case 1:cvPolyGrad((float[]){72,223,82,213,169,212,181,225},4,0x717c78,0x2c3536,1);break;
    case 2:cvPolyGrad((float[]){55,225,67,201,182,200,204,219,202,233,64,238},6,0x606b69,0x293935,1);break;
    case 3:for(int i=0;i<2;i++)cvEllipse(81+93*i,215,28,12,0x70827b,1);break;
    case 4:break; /* two independent rail feet */
    case 5:cvPolyGrad((float[]){64,231,72,191,180,187,191,219,188,232},5,0x77655e,0x3c3431,1);break;
    case 6:cvLine(130,185,106,227,7,0x72665b,1);cvLine(130,190,153,224,7,0x77685b,1);break;
    }
}
#include "room_portrait_overhaul.inc"
static void ResonanceWell(int state,unsigned accent) {
    for(int side=-1;side<=1;side+=2) {
        float x=128+side*76;
        cvLine(x,219,x,75,13,0x16232B,1);cvLine(x-2,216,x-2,78,5,0x738083,1);
        cvEllipse(x,72,22,11,0x697575,1);cvEllipse(x,71,15,7,0x080E15,1);
        for(int y=99;y<209;y+=25)cvLine(x-9,(float)y,x+9,(float)y,4,0xA59167,.75f);
    }
    cvEllipse(128,202,64,29,0x8B8F80,1);cvEllipse(128,199,54,23,0x070D13,1);
    for(int i=0;i<5;i++)cvEllipse(128,198-i*2,43-i*7,17-i*2,0x172735,.8f);
    cvEllipse(128,189,17,5,state==1?accent:0x040709,1);
    for(int i=0;i<9;i++)cvLine(75+i*13,212,79+i*12,222,3,0xA1A38C,.8f);
    if(state==1)cvGlow(128,190,28,accent,.30f);
    if(state==2)cvLine(106,182,152,202,4,0x0B1016,.85f);
}
static void DebtVault(int state,unsigned accent) {
    cvPolyGrad((float[]){74,218,74,49,164,41,180,52,180,216},5,0x6b8287,0x27373c,1);
    cvPolyGrad((float[]){164,45,180,54,180,214,164,212},4,0x7c8d8e,0x344146,1);
    for(int row=0;row<6;row++)for(int c=0;c<2;c++){
        float x=80+c*40,y=64+row*24,pull=(state==1&&row==2&&c)?4:0;
        cvPolyGrad((float[]){x,y,x+37,y-3,x+37+pull,y+17+pull,x,y+20},4,0x76888a,0x354951,1);
        cvLine(x+7,y+7+pull,x+23,y+6+pull,3,0xb2b4a5,1);
        cvLine(x+28,y+11,x+32,y+11,3,accent,.66f);DeviceRivet(x+3,y+3);
    }
    cvPolyGrad((float[]){96,55,96,23,161,23,161,55},4,0x7E8276,0x23343D,1);
    for(int digit=0;digit<4;digit++) {
        cvPoly((float[]){103+digit*13,31,112+digit*13,31,112+digit*13,45,103+digit*13,45},4,0x0B1318,1);
        cvLine(105+digit*13,35,110+digit*13,35,1,state==1?accent:0x5A6F73,1);
    }
    if(state==2)cvLine(68,43,188,216,2,0x1B2832,.7f);
}
static void OverloadBeacon(int state,unsigned accent) {
    const unsigned ceramic=0xbac2b7,copper=0xa77b56;
    for(int j=0;j<3;j++){
        float x=77+j*51,top=(float[]){86,43,111}[j];
        cvLine(x,214,x,top,8,copper,1);
        for(int n=0;n<4;n++){
            float y=199+n*(top+18-199)/4;
            cvPolyGrad((float[]){x-14,y+3,x-8,y-5,x,y-8,x+8,y-4,x+15,y+3,x+9,y+6,x-10,y+6},7,ceramic,0x687c78,1);
            cvEllipse(x,y+3,13,3,ceramic,1);
        }
        cvEllipse(x,top,6,6,copper,1);
    }
    float gap=state==2?18:state==1?2:9;
    cvLine(77,86,117-gap,66,4,copper,1);cvLine(179,111,139+gap,66,4,copper,1);
    if(state==1){cvEllipse(127,54,7,4,accent,.85f);cvGlow(127,54,9,accent,.16f);}
}
static void TransplantPods(int state,unsigned accent) {
    for(int side=-1;side<=1;side+=2) {
        float x=128+side*49,rise=side<0?0:21;
        cvPolyGrad((float[]){x-29,219,x-29,57+rise,x-20,42+rise,x+22,42+rise,x+29,61+rise,x+29,219},6,0xA1B7AE,0x283F43,1);
        cvPoly((float[]){x-20,70+rise,x+20,70+rise,x+20,199,x-20,199},4,0x0A202D,1);
        unsigned fluid=side<0?0x4794C1:accent;
        float top=state==1?(side<0?129:91):state==2?165:111;
        cvPolyGrad((float[]){x-17,top,x+17,top,x+17,194,x-17,194},4,fluid,0x142E34,.86f);
        cvLine(x-14,78,x-14,180,2,0xC5D8CC,.38f);
        for(int y=90;y<191;y+=20)cvLine(x+14,(float)y,x+20,(float)y,1,0xA2B9AF,.8f);
    }
    cvLine(99,59,155,80,9,0x526B6B,1);cvLine(128,69,128,143,6,0x8B9E89,1);
    cvEllipse(128,147,12,12,state==1?accent:0x394B4B,1);
}
static void ReturnFrames(int state,unsigned accent) {
    cvPolyGrad((float[]){53,220,53,46,97,29,100,218,86,218,83,56,69,61,69,220},8,0x9BAFBA,0x253441,1);
    cvPolyGrad((float[]){151,219,155,79,192,52,204,60,200,218,185,218,187,83,170,91,167,219},8,0x718D9D,0x192833,1);
    cvLine(79,181,180,201,3,accent,state==1?.9f:.35f);
    cvLine(81,130,181,153,2,accent,state==1?.65f:.2f);
    cvPoly((float[]){103,213,135,204,128,197,155,204,135,217,137,209},6,accent,.9f);
    if(state==1){cvGlow(84,91,12,accent,.25f);cvGlow(188,126,10,accent,.25f);}
    if(state==2)cvLine(60,51,84,97,4,0x111F2B,.85f);
}
static void CovenantPress(int state,unsigned accent) {
    cvPolyGrad((float[]){60,205,68,50,82,36,163,37,180,54,175,77,112,73,91,101,91,203},9,0x8b7e70,0x484342,1);
    cvLine(151,68,151,state==2?178:120,18,0x9b978a,1);
    float y=state==2?187:state==1?156:135;
    cvPolyGrad((float[]){117,y,119,y-17,170,y-17,175,y},4,0x7E8170,0x1B272E,1);
    cvEllipse(128,205,42,11,0x121C23,1);cvEllipse(128,202,28,6,accent,state==2?.95f:.4f);
    for(int i=0;i<5;i++)cvLine(84+i*21,221,90+i*18,188-i%2*17,3,0x74302D,.8f);
    if(state==2){cvLine(95,182,152,221,5,accent,.8f);cvLine(151,181,116,220,3,accent,.75f);}
}
static void BorrowedHeart(int state,unsigned accent) {
    for(int n=0;n<6;n++) {
        float z=54+n*25,span=61-fabsf(n-2.6f)*9;
        cvEllipse(133,z,12,15,0x857767,1);
        for(int sign=-1;sign<=1;sign+=2) {
            float X=128+sign*span;
            cvLine(130,z+1,X,z-7,7,0xb19e86,1);cvLine(X,z-7,X+sign*8,z+8,5,0xb19e86,1);
            cvLine(X+sign*8,z+8,X-sign*15,z+26,4,0x857768,1);
        }
    }
    cvEllipse(116,121,29,44,state==2?0x452B2E:0x852E32,1);
    cvEllipse(143,114,27,37,state==2?0x4D3030:0xA2433D,1);
    cvPolyGrad((float[]){92,131,164,127,132,190},3,accent,0x321F29,1);
    cvLine(119,81,112,48,10,0x6C3833,1);cvLine(143,79,159,47,9,0x643334,1);
    cvEllipse(130,134,15,15,0x19232A,1);cvLine(130,134,130,123,2,0xD3B890,1);
    cvLine(130,134,141,138,2,0xBEA580,1);
    if(state!=1){cvLine(130,187,130,214,2,0xA39D7F,1);cvEllipse(130,215,11,6,0x82735B,1);}
}
static int motionPhase=0; /* Startup baking only; never shared with the render thread. */
static void RunningMechanism(int theme,unsigned accent) {
    float shift=(float)(motionPhase-1)*5;
    switch(theme) {
    case 0:cvEllipse(128,194,25+shift,8+shift*.25f,accent,.65f);break;
    case 1:cvLine(145,35,145+shift,42,2,0xE1DBC0,1);break;
    case 2:cvEllipse(128,71+shift*3,5,5,0xD0F2D6,.9f);break;
    case 3:
        for(int i=0;i<3;i++){cvEllipse(89,157-i*18-shift,2,3,0xB0DFD1,.9f);cvEllipse(167,135-i*15+shift,2,3,0xBDD9B1,.9f);}break;
    case 4:cvLine(91+shift,181,104+shift,163,5,0xC4D6D1,1);break;
    case 5:cvLine(102,125+shift,157,125+shift,7,0x8F8A72,1);break;
    case 6:cvLine(130,187,130+shift*2,214,3,0xC1AD84,1);cvEllipse(130+shift*2,215,10,5,accent,1);break;
    }
}
void BakeRoomLandmark(int id,int theme,int state) {
    if((unsigned)theme>=7u)return;
    SpriteBakeCanvas()->scale=2;cvClear();DeviceBase(theme);
    unsigned accent=roomAccent[theme];
    switch(theme) {
    case 0:ResonanceWell(state,accent);break;
    case 1:DebtVault(state,accent);break;
    case 2:OverloadBeacon(state,accent);break;
    case 3:TransplantPods(state,accent);break;
    case 4:ReturnFrames(state,accent);break;
    case 5:CovenantPress(state,accent);break;
    case 6:BorrowedHeart(state,accent);break;
    }
    CabinetPortraitPass(theme,state);
    if(state==1)RunningMechanism(theme,accent);
    cvFinish(SpriteBakeTarget(id));SpriteBakeCanvas()->scale=1;
}
void BakeRoomPortal(int id,int theme) {
    cvClear();unsigned accent=roomAccent[theme];
    float left=theme==4?37:43,right=theme==4?211:213;
    cvLine(left,246,left,27,14,0x1B2A33,1);cvLine(right,246,right,theme==4?62:27,14,0x283B43,1);
    cvLine(left,27,right,theme==4?62:27,14,0x6E7D7C,1);
    for(int i=0;i<6;i++) {
        float y=55+i*30;
        if(theme==0 || theme==6) {cvEllipse(left,y,12,5,0x89958B,1);cvEllipse(right,y,12,5,0x5D7779,1);}
        else {cvLine(left-5,y,left+5,y,4,accent,.8f);cvLine(right-5,y,right+5,y,4,accent,.8f);}
    }
    if(theme==1)for(int x=67;x<200;x+=21)cvLine((float)x,24,(float)x,37,5,0x9EA9A1,1);
    if(theme==2){cvEllipse(128,24,18,8,accent,.8f);cvGlow(128,26,14,accent,.18f);}
    if(theme==3){cvLine(51,73,51,156,4,0x6AC9DE,.8f);cvLine(205,73,205,156,4,0xA0D9A6,.8f);}
    if(theme==5)for(int i=0;i<9;i++)cvLine(45+i*19,33,51+i*18,51+i%3*8,3,0x642D28,.8f);
    cvFinish(SpriteBakeTarget(id));
}
void BakeRoomControlState(int id,int theme,int side,int state) {
    cvClear();RoomPlateControls(theme,side,state);
    cvFinish(SpriteBakeTarget(id));
}

void BakeRoomControl(int id,int theme,int side) {BakeRoomControlState(id,theme,side,0);}

void BakeRoomLandmarkMotion(int id,int theme,int phase) {
    motionPhase=phase;BakeRoomLandmark(id,theme,1);motionPhase=0;
}
