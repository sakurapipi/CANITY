/* Original encounter portraits; topology follows the physical new apparatus,
   not seven frames around the same control terminal. Bake once into the
   historical sprite slots used by the guide and 2-D presentation. */
static void PortraitWheel(float x,float y,float radius,unsigned c,float phase){
    for(int n=0;n<12;n++){float a=n*.523599f,b=(n+1)*.523599f;
        cvLine(x+radius*cosf(a),y+radius*sinf(a),x+radius*cosf(b),y+radius*sinf(b),3.4f,c,1);}
    for(int n=0;n<3;n++){float a=phase+n*2.094395f;
        cvLine(x,y,x+(radius-1)*cosf(a),y+(radius-1)*sinf(a),2,c,1);}
    cvEllipse(x,y,3,3,c,1);
}
static void RoomPlateControls(int theme,int side,int state){
    unsigned iron=0x66706c,brass=0xaf936e,shadow=0x273332;
    int s=side?1:-1;float lift=state?9:0;
    cvEllipse(128,232,57,6,0x131a1a,.74f);
    switch(theme){
    case 0:{
        cvPolyGrad((float[]){83,226,92,213,173,213,183,226},4,iron,shadow,1);
        cvLine(130,215,132,98,15,0x846b50,1);
        for(int n=0;n<3;n++)cvLine(120,149+n*24,140,149+n*24,4,0x91a99a,1);
        if(!side){
            cvPolyGrad((float[]){127,109,121,98,84,78-lift,95,48-lift,140,90,139,105},6,brass,0x684d39,1);
            cvEllipse(89,62-lift,11,18,0xb7a27d,1);cvEllipse(89,62-lift,7,14,0x35332c,1);
        }else{
            cvLine(130,113,151,80,10,0x81745d,1);cvEllipse(152,79,13,6,iron,1);
            PortraitWheel(115,143,25,brass,lift*.1f);
        }}break;
    case 1:{
        cvPolyGrad((float[]){88,220,88,111,159,101,176,116,176,219},5,0x718288,shadow,1);
        if(!side){
            cvPolyGrad((float[]){77,110,154,95,181,108,101,129},4,0xb1afa1,iron,1);
            cvPoly((float[]){110,110,147,104,158,109,123,116},4,0xbaaf95,1);
            cvLine(101,103,104,70,8,iron,1);cvLine(106,70,158,82+lift,7,brass,1);
            cvLine(143,83+lift,141,98+lift,8,iron,1);
        }else{cvPoly((float[]){91,104,93,67,168,65,168,103},4,0x5f7177,1);
            cvLine(115,88,142,84,5,0xbb8770,1);cvEllipse(133,114,25,6,shadow,1);}
        for(int n=0;n<3;n++)cvLine(102,161+n*10,124,160+n*10,2,0x82969a,1);
        }break;
    case 2:
        cvPolyGrad((float[]){72,229,72,197,176,189,187,218},4,iron,shadow,1);
        for(int n=0;n<2;n++){
            float x=98+n*49,y=n==side?89:132;cvLine(x,202,x,y,9,brass,1);
            for(int j=0;j<3;j++){cvEllipse(x,156+j*14,13,5,0xbfc7b8,1);cvLine(x-10,157+j*14,x+10,157+j*14,1,0x667a76,1);}
        }cvLine(side?147:98,89,side?98:147,state?126:66,5,0xb8996c,1);
        break;
    case 3:{
        unsigned fluid=side?0x89ab8c:0x78a0b1;
        cvLine(126,220,126,77,31,iron,1);cvLine(125,204,125,88,23,shadow,1);
        cvLine(125,204,125,155-lift*4,25,fluid,1);cvLine(114,81,147,80,9,0x9dad9f,1);
        cvLine(130,78,155+5*s,61,5,iron,1);cvLine(155+5*s,61,162+4*s,141,3,iron,1);
        for(int n=0;n<4;n++)cvLine(131,117+n*19,138,117+n*19,2,0xc9cec1,1);
        }break;
    case 4:
        for(int n=0;n<2;n++){float x=84+n*50;
            cvPolyGrad((float[]){x-9,216,x+17,183,x+35,183,x+8,222},4,0x8f8b7f,shadow,1);}
        cvLine(109+lift*s,197,109+lift*s,115,6,iron,1);
        cvLine(132+lift*s,192,132+lift*s,90,6,iron,1);
        cvLine(105+lift*s,130,138+lift*s,123,5,brass,1);
        cvLine(97+lift*s,193,147+lift*s,185,11,iron,1);
        break;
    case 5:
        if(!side){
            cvPolyGrad((float[]){90,222,94,122,163,118,168,222},4,0x74625d,shadow,1);
            cvPolyGrad((float[]){77,125,146,107,183,123,108,143},4,iron,shadow,1);
            cvEllipse(134,125,13,5,0x98534a,1);cvLine(104,116,105,67,7,iron,1);
            cvLine(106,70,159,59+lift*4,8,brass,1);
        }else{
            cvPolyGrad((float[]){81,224,106,195,166,192,179,217},4,iron,shadow,1);
            cvLine(97,210,158,181,11,0x967968,1);cvLine(161,208,161,94,4,iron,1);
            cvLine(148,98,173,91,6,0xb18071,1);
        }break;
    case 6:
        if(!side){
            cvLine(127,222,129,111,15,0x89755d,1);
            PortraitWheel(130,102,29,brass,.3f+lift*.08f);
        }else{
            cvLine(103,221,109,151,6,iron,1);cvLine(151,218,146,147,6,iron,1);
            cvPolyGrad((float[]){89,134-lift,164,134-lift,143,165,112,164},4,0xaf9979,shadow,1);
            cvEllipse(127,133-lift,38,13,brass,1);cvEllipse(127,132-lift,31,8,shadow,1);
            for(int n=0;n<3;n++)cvLine(105+n*20,125-lift,105+n*20,107-lift,2,brass,1);
        }break;
    }
    if(state){cvLine(119,188,131,188,2.4f,0xb7c3a7,1);}
}
/* Texture and form details from the old machine plates, authored at sprite
   scale: no new device identities, inventory icons or paid interactions. */
static void CabinetPortraitPass(int t,int state){
    unsigned brass=0xb89a72;
    switch(t){
    case 0:
        cvPolyGrad((float[]){45,79,24,56,30,32,68,64,60,82},5,0xb19b72,0x5b5647,1);
        cvEllipse(26,46,8,16,brass,1);cvEllipse(26,46,5,12,0x292c27,1);
        cvPolyGrad((float[]){198,81,191,68,221,49,232,55,218,74},5,0x9a8a6a,0x564e3e,1);
        PortraitWheel(113,211,10,brass,state*.6f);break;
    case 1:
        /* Visible rollers in place of unchanging dash decals. */
        for(int i=0;i<4;i++){float x=105+13*i;
            cvLine(x,32,x+4,32,1.67f,0xcdc4a3,1);cvLine(x+4,32,x+4,36,1.3f,0xc6bd9b,1);
            if((i+state)%2)cvLine(x,37,x+4,37,1.4f,0xc6bd9b,1);
            cvLine(x+(i%2)*4,39,x+(i%2)*4,42,1.3f,0xc6bd9b,1);}
        break;
    case 2:
        cvLine(71,218,94,217,6,0x354744,1);
        cvLine(79,214,96,state==2?211:state==1?199:192,4,brass,1);
        break;
    case 3:
        cvLine(74,209,72,225,5,0x79897d,1);cvLine(72,225,170,226,5,0x79897d,1);cvLine(170,226,179,207,5,0x79897d,1);
        PortraitWheel(129,149,12,brass,.3f*state);break;
    case 4:
        for(int n=0;n<2;n++){float x=59+83*n;cvPolyGrad((float[]){x-14,230,x+24,198,x+34,196,x-3,233},4,0x96988a,0x4a514c,1);}
        cvLine(63,228,186,203,3,brass,1);break;
    case 5:
        PortraitWheel(76,96,23,brass,state*.4f);
        for(int n=0;n<3;n++){cvEllipse(77+n*6,151+n*13,8,13,0x7a4742,1);
            cvLine(71+n*5,155+n*10,84,181,2.5f,0x98665a,1);}
        break;
    case 6:
        for(int n=0;n<4;n++)cvEllipse(129,59+n*6,7-n*.6f,4,0x9a8d79,.8f);
        cvLine(127,185,130,206-state*4,2,0x9c8a70,1);cvEllipse(130,205-state*4,7,4,brass,.9f);
        break;
    }
}
