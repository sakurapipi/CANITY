#ifndef CANITY_AI_STEERING_H
#define CANITY_AI_STEERING_H
#include "world_api.h"
#include "map_rooms.h"

/* Sweep the same square footprint as Blocked(), rather than a sight ray.
   The expanded obstacle intervals must overlap on BOTH axes to collide. */
static inline int AiLaneClear(float x,float y,float a,float b){
    const float r=PLAYER_RADIUS,dx=a-x,dy=b-y;
    int left=(int)floorf(fminf(x,a)-r),right=(int)floorf(fmaxf(x,a)+r);
    int top=(int)floorf(fminf(y,b)-r),bottom=(int)floorf(fmaxf(y,b)+r);
    if(left<0||top<0||right>=MAP_WIDTH||bottom>=MAP_HEIGHT)return 0;
    for(int j=top;j<=bottom;j++)for(int i=left;i<=right;i++){
        if(!worldMap[j][i]&&!PropBlocksAt(i,j))continue;
        float lo=0,hi=1;
        if(fabsf(dx)>.000001f){
            float u=(i-r-x)/dx,v=(i+1+r-x)/dx;
            lo=fmaxf(lo,fminf(u,v));hi=fminf(hi,fmaxf(u,v));
        }
        if(fabsf(dy)>.000001f){
            float u=(j-r-y)/dy,v=(j+1+r-y)/dy;
            lo=fmaxf(lo,fminf(u,v));hi=fminf(hi,fmaxf(u,v));
        }
        if(lo<=hi)return 0;
    }
    return 1;
}

/* Follow the existing field without changing its source, hearing policy or
   flee gradient. Aim across a clear corner only if the diagonal saves steps. */
static inline void AiFieldAim(short d[MAP_HEIGHT][MAP_WIDTH],float x,float y,
                              float *tx,float *ty,int flee){
    int a=(int)x,b=(int)y;
    if(a<=0||b<=0||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1)return;
    int best=d[(int)*ty][(int)*tx];
    for(int j=-1;j<=1;j+=2)for(int i=-1;i<=1;i+=2){
        int n=d[b+j][a+i];
        if(n<0||(flee?n<=best:n>=best)||d[b][a+i]<0||d[b+j][a]<0)continue;
        float px=a+i+.5f,py=b+j+.5f;
        if(!AiLaneClear(x,y,px,py))continue;
        *tx=px;*ty=py;best=n;
    }
}
#endif
