/* Native volume albedo, registered to the 128-texel cells in the CPU and GPU atlas.
 * The classic authored material is still the base. No full-screen overlays or
 * per-frame randomness. The retained boiler and the narrative floors bypass this. */
static int architectureJoint3(int v,int span,int trough){
    return v==0?-trough:v==1?-trough/2:v==2?trough/2:v==span-1?-trough/3:0;
}
static int ceramicEdge3(int v,int span){
    return v<2?-18:v==2?8:v==span-1?-5:0;
}
static unsigned familyRelief3(unsigned base,int t,int s,int x,int y){
    int d=0,u=x>>1,v=y>>1;
    if(s==1)switch(t){
    case 0:{ /* Displaced oblong pavers, including a few chipped corners. */
        int row=v>>4,xx=(u+((row&1)?17:0))&31,yy=v&15;
        d=architectureJoint3(xx,32,22)+architectureJoint3(yy,16,18);
        d+=((u+((row&1)?17:0))>>5 ^ row)&1?6:-3;
        if(xx+yy<6)d-=11;
    }break;
    case 1:{ /* Punched chequer plate; coarse alternating diagonals, not stains. */
        int dx=u&7,dy=v&7;if(((u>>3)^(v>>3))&1)dx=7-dx;
        if(dx>=1&&dx<=6&&dy>=2&&dy<=5)d+=dx+dy==7?18:dx+dy==8?-14:0;
        d+=architectureJoint3(u&31,32,25);
    }break;
    case 2:{ /* Switch the grain 90 degrees, block by block, as on parquet. */
        int h=((u>>4)^(v>>4))&1,a=h?v:u,b=h?u:v;
        d=architectureJoint3(a&3,4,10)+architectureJoint3(b&15,16,14);
        d+=(a%5==0 && (b&15)>4)?6:-1;
    }break;
    case 3:{ /* Large inlaid linoleum with a thin perimeter band. */
        int a=u&31,b=v&31;
        d=ceramicEdge3(a,32)+ceramicEdge3(b,32);
        if(a==4||b==4)d+=6;
        if(((u*61+v*17)&63)==0)d+=7;
    }break;
    case 4:{ /* Sheet ice: branching oblique fractures, never a generic puddle. */
        int a=(u+(v>>1)+(v>>3))&31,b=(v-(u>>1)+64)&31;
        d=(a==0?-20:a==1?22:a==2?8:0);
        if(a>12&&a<26&&b>=6&&b<=7)d+=b==6?-14:16;
    }break;
    case 6:{ /* Fused cartilage segments: no mortar or square tile grid. */
        int a=(v+((u&31)<16?(u&15):15-(u&15))/2)&15;
        int b=(u-(v>>1)+64)&31;
        d=(a<2?-20:a==2?19:a==3?9:0)+(b==4 && a>4 && a<12?-8:0);
    }break;
    }
    if(s==2)switch(t){
    case 0:{int a=(u+v)&31,b=(u-v+64)&31;d=(a<2||b<2)?-10:(a==2||b==2)?6:1;}break;
    case 1:{int a=u&31,b=v&15;d=architectureJoint3(a,32,18)+(a>=5&&a<=23&&b>2&&b<13?(b%4==0?-15:b%4==1?5:0):0);}break;
    case 2:d=architectureJoint3(v&7,8,17)+((u+((v>>3)*5))%23<2?-4:2);break;
    case 3:d=ceramicEdge3(u&31,32)+ceramicEdge3(v&31,32)+(((u|v)&3)==0?-12:2);break;
    case 4:{int a=(u+v)&15;d=architectureJoint3(a,16,14)+(a==5?8:0);}break;
    case 6:{int a=(u+v/2+(u&15)/3)&15;d=a<3?-15:a<5?13:2;}break;
    }
    if(s==0){ /* Small substrate-specific large shapes over existing wall carving. */
        int a=u&31,b=v&31;
        if(t==0)d=architectureJoint3(v&15,16,11);
        else if(t==1)d=(b==12&&a>6&&a<24)?-9:0;
        else if(t==2)d=(a==3||a==28)?7:(v>45&&v<49)?-6:0;
        else if(t==3)d=(v==36||v==39)?6:0;
        else if(t==4)d=(a==6||a==25)?8:0;
        else if(t==6)d=((u+v/2+(v&7))&31)<2?-8:0;
    }
    int r=(int)((base>>16)&255)+d,g=(int)((base>>8)&255)+d,b=(int)(base&255)+d;
    return (unsigned)(r<0?0:r>255?255:r)<<16|(unsigned)(g<0?0:g>255?255:g)<<8|(unsigned)(b<0?0:b>255?255:b);
}
