#ifndef CANITY_CABIN_EFFECT_STYLE_P6_H
#define CANITY_CABIN_EFFECT_STYLE_P6_H
/* Canonical inventory IDs: these cues descend from the maze renderers,
   never from shot-kind codes or an atlas-coordinate lookup. */
static unsigned CabinP6EffectInk(int item){
    static const unsigned ink[16]={
        0xffae49,0xb9b2a2,0x87919b,0x508982,
        0x61d1ba,0x73a2c2,0x56dacf,0x8fc8d2,
        0xab99d7,0xa1c1a7,0xb66b38,0xdbc284,
        0xab5779,0xd15b44,0xc7d5df,0xdeaa3c};
    return ink[(unsigned)item<16?(unsigned)item:1];
}
static int CabinP6DrawPoint(float x,float y){
    /* Geometry is clipped to the EAST room: never use atlas wall/fog
       coordinates or let an effect ring advertise coverage across a door. */
    return isfinite(x)&&isfinite(y)&&x>=1.015f&&x<=5.985f&&y>=1.015f&&y<=3.985f;
}
static int CabinP6FlightValid(int item,float x,float y,float z){
    return (unsigned)item<14&&isfinite(x)&&isfinite(y)&&x>=.80f&&x<=6.f&&
        y>=1.015f&&y<=3.985f&&isfinite(z)&&z>=0&&z<=1.46f;
}
#endif
