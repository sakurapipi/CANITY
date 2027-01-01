/* Center crossing uses exactly the same atlas/local door plane as projectiles.
   Only the player's small open throat may bypass the atlas wall's radius
   test; the maze, props and all legacy paths remain unchanged. */
#define P6_PLAYER_SILL (ST_HALF_OPEN-PLAYER_RADIUS)
static int playerDoorMouth(AirDoor d,float x,float y){
    float dep=AirPortalDepth(d,x,y);
    return (d.nx==1||d.nx==-1)&&!d.ny&&dep>=-.0002f&&dep<=PLAYER_RADIUS+.025f&&
           fabsf(y-d.y)<=P6_PLAYER_SILL-.003f;
}
static int playerThroatClear(AirDoor d,float x,float y){
    if(!playerDoorMouth(d,x,y))return 0;
    const float inner=PLAYER_RADIUS+.025f;
    float ax=d.x-d.nx*inner,ay=y;
    int cx=(int)ax,cy=(int)ay,wx=cx+d.nx;
    if(cx!= (int)d.x||cy!=(int)d.y||wx<0||wx>=MAP_WIDTH||
       !worldMap[cy][wx]||Blocked(ax,ay)||Env256MovementSegmentBlocked(ax,ay,ax,ay))return 0;
    return 1;
}
static int playerOutgoingDoor(AirDoor *d){
    return extLayout&&!air.phase&&AirP6HasOutgoing()&&breakerOpen&&
        AirEntryOpening()>=1.f&&!WardenBlocking()&&AirGetDoor(0,d);
}
/* Save decode can retain a legitimate body center in the small throat
   instead of relocating it to a different cell. Previous door overlap is
   permitted only for the current arriving body; movement cannot re-enter. */
int AirP6PlayerPositionClear(float x,float y){
    if(!Blocked(x,y))return 1;
    if(!extLayout||air.phase)return 0;
    /* Save decode has already validated and installed these sockets, but
       AirPlanDoors may not yet have materialized the transient cache. */
    AirDoor a=socketsP6[0],b=socketsP6[1];
    return (a.nx&&playerThroatClear(a,x,y))||(b.nx&&playerThroatClear(b,x,y));
}
static int localPlayerClear(float x,float y,float tx,float ty){
    if(tx<1.f-.0001f||tx>6.f+.0001f||ty<1.2f||ty>3.4f||
       !cabinClear(x,y,tx,ty))return 0;
    if(tx<1.24f){
        if(air.phase!=AIR_ENTRY||westTimeout7>0||westLeaf7>0||fabsf(ty-2.5f)>P6_PLAYER_SILL-.003f+fmaxf(0,tx-1.f)*.25f)return 0;
    }else if(tx>5.76f){
        if(air.phase!=AIR_LEAVE||fabsf(ty-2.5f)>P6_PLAYER_SILL-.003f+fmaxf(0,6.f-tx)*.25f)return 0;
    }else if(ty<cabinNorth(tx)||ty>cabinSouth(tx))return 0;
    return 1;
}
static int localPlayerActors(float x,float y){
    for(int i=0;i<AirP6ThreatSlots();i++){
        float ax,ay;
        if(AirFollowerAt(i,&ax,&ay)&&Dist2(x,y,ax,ay)<.48f*.48f)return 0;
    }
    return 1;
}
static int mazePlayerActors(float x,float y){
    const float r2=.48f*.48f;
    for(int i=0;i<MON_HUNTER_MAX;i++)if(monHunters[i].active&&
        !AirFollowerAt(i,NULL,NULL)&&Dist2(x,y,monHunters[i].x,monHunters[i].y)<r2)return 0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)if(lightBeasts[i].active&&
        !AirFollowerAt(MON_HUNTER_MAX+i,NULL,NULL)&&Dist2(x,y,lightBeasts[i].x,lightBeasts[i].y)<r2)return 0;
    for(int i=0;i<AIR_P6_SPECIAL_COUNT;i++){
        float ax,ay;
        if(!AirFollowerAt(AIR_THREAT_SLOTS+i,NULL,NULL)&&specialPose6(i,&ax,&ay)&&Dist2(x,y,ax,ay)<r2)return 0;
    }
    for(int i=0;i<mimicCount;i++)if(mimics[i].state==MIM_ANGRY&&Dist2(x,y,mimics[i].x,mimics[i].y)<r2)return 0;
    for(int i=0;i<NeutralCount();i++)if(Dist2(x,y,NeutralX(i),NeutralY(i))<r2)return 0;
    return 1;
}
static int playerStepCount(float dx,float dy){
    float n=ceilf(hypotf(dx,dy)/.06f);
    return n<1.f?1:n>640.f?640:(int)n;
}
static int mazePlayerSegment(AirDoor d,float x,float y,float tx,float ty,int throat,int leaving){
    float old=AirPortalDepth(d,x,y),dep=AirPortalDepth(d,tx,ty);
    if(throat&&old<=PLAYER_RADIUS+.025f&&dep<old-.0001f&&leaving)return 0;
    if(!Blocked(tx,ty)&&!Env256MovementSegmentBlocked(x,y,tx,ty))return 1;
    if(!throat||!playerThroatClear(d,tx,ty))return 0;
    /* Test the genuinely walkable approach up to its last fully contained
       player-radius center; only the remaining lip can cross the wall. */
    float ax=d.x-d.nx*(PLAYER_RADIUS+.025f);
    float sx=old<PLAYER_RADIUS+.025f?ax:x;
    return !Env256MovementSegmentBlocked(sx,y,ax,ty);
}
static void advanceMazeWithinMouth(AirDoor d,float x,float y,float dx,float dy,int throat,int leaving,int actors){
    int n=playerStepCount(dx,dy);float sx=dx/n,sy=dy/n;
    for(int i=0;i<n;i++){
        float tx=x+sx,ty=y+sy;
        if(mazePlayerSegment(d,x,y,tx,ty,throat,leaving)&&(!actors||mazePlayerActors(tx,ty))){x=tx;y=ty;}
        else {
            tx=x+sx;if(mazePlayerSegment(d,x,y,tx,y,throat,leaving)&&(!actors||mazePlayerActors(tx,y)))x=tx;
            ty=y+sy;if(mazePlayerSegment(d,x,y,x,ty,throat,leaving)&&(!actors||mazePlayerActors(x,ty)))y=ty;
        }
    }
    posX=x;posY=y;
}
static void advanceMazeFromPortal(AirDoor d,float x,float y,float dx,float dy){
    advanceMazeWithinMouth(d,x,y,dx,dy,1,1,1);
}
static int playerNearMouth(AirDoor d,float len){
    float dep=AirPortalDepth(d,posX,posY);
    return dep>=0&&dep<=len+PLAYER_RADIUS+.15f&&fabsf(posY-d.y)<=len+.5f;
}
static void advanceLocalPlayer(float dx,float dy){
    int n=playerStepCount(dx,dy);float sx=dx/n,sy=dy/n;
    for(int i=0;i<n;i++){
        float tx=air.x+sx,ty=air.y+sy;
        if(localPlayerClear(air.x,air.y,tx,ty)){air.x=tx;air.y=ty;}
        else{
            if(localPlayerClear(air.x,air.y,tx,air.y))air.x=tx;
            if(localPlayerClear(air.x,air.y,air.x,ty))air.y=ty;
        }
    }
}
/* Called *before* the old axis-separated endpoint collision. A distant
   player still uses that original path. The intercept is processed in
   substeps to avoid high-dt wall/prop tunneling at the actual mouth. */
int AirP6MazePlayerMove(float dx,float dy){
    if(!extLayout||air.phase||!isfinite(dx)||!isfinite(dy)||(dx==0&&dy==0))return 0;
    float len=hypotf(dx,dy);
    AirDoor d;
    /* After an arrival the leaf cannot be re-entered; the portion of the
       player's radius which still spans the plane may only move away. */
    if(AirGetDoor(1,&d)&&playerNearMouth(d,len)){
        if(playerThroatClear(d,posX,posY))advanceMazeFromPortal(d,posX,posY,dx,dy);
        else advanceMazeWithinMouth(d,posX,posY,dx,dy,0,0,0);
        return 1;
    }
    if(!AirGetDoor(0,&d)||!playerNearMouth(d,len))return 0;
    if(!playerOutgoingDoor(&d)){
        if(playerThroatClear(d,posX,posY))advanceMazeFromPortal(d,posX,posY,dx,dy);
        else advanceMazeWithinMouth(d,posX,posY,dx,dy,0,0,0);
        return 1;
    }
    int n=playerStepCount(dx,dy);float sx=dx/n,sy=dy/n;
    for(int i=0;i<n;i++){
        float x=posX,y=posY,tx=x+sx,ty=y+sy;
        float a=AirPortalDepth(d,x,y),b=AirPortalDepth(d,tx,ty);
        if(a>=0.f&&b<0.f&&a-b>.00001f){
            float t=a/(a-b),px=x+sx*t,py=y+sy*t,u,v;
            if(playerThroatClear(d,px,py)&&mazePlayerSegment(d,x,y,px,py,1,0)&&
               mazePlayerActors(px,py)&&AirP6PortalToLocal(d,px,py,&u,&v)){
                float fx=dirX,fy=dirY;
                posX=d.x-d.nx*(PLAYER_RADIUS+.025f);posY=py;
                AirEnter();air.x=u;air.y=v;dirX=fx;dirY=fy;ApplyFov();
                /* Preserve the unconsumed step and the remaining frame in
                   the destination region, not the old fixed .32 inset. */
                advanceLocalPlayer(sx*((float)(n-i)-t),sy*((float)(n-i)-t));
                return 1;
            }
            /* Blocked sill -> stop at the last valid position. No recenter. */
            return 1;
        }
        if(mazePlayerSegment(d,x,y,tx,ty,1,0)){posX=tx;posY=ty;}
        else{
            if(mazePlayerSegment(d,x,y,tx,y,1,0))posX=tx;
            if(mazePlayerSegment(d,posX,y,posX,ty,1,0))posY=ty;
        }
    }
    return 1;
}
static int localPlayerCross(float plane,float y,float dx,float dy,int arrival){
    AirDoor door;float x,atlasY;
    if(!AirGetDoor(arrival,&door)||fabsf(y-2.5f)>P6_PLAYER_SILL-.003f||
       !AirP6PortalToMaze(door,plane,y,&x,&atlasY)||!playerThroatClear(door,x,atlasY)||
       !mazePlayerActors(x,atlasY)||!mazePlayerActors(x-door.nx*.27f,atlasY)||
       !localPlayerActors(plane,y))return 0;
    float fx=dirX,fy=dirY;
    float oldX=posX,oldY=posY;
    advanceMazeFromPortal(door,x,atlasY,dx,dy);
    if(!arrival){
        if(!ejectPursuers6()){posX=oldX;posY=oldY;return 0;}
        clearPursuit();
    }
    else endPursuit();
    step(AIR_OUT);air.time=arrival?0.f:.92f;held=1;
    dirX=fx;dirY=fy;ApplyFov();
    if(arrival){PlaySfx(SFX_GATE,.45f);memset(keyPressed,0,sizeof keyPressed);SaveGame();}
    return 1;
}
static void walkExternalPlayer(float dx,float dy){
    const int retreat=air.phase==AIR_ENTRY&&westTimeout7<=0&&westLeaf7<=0,arrival=air.phase==AIR_LEAVE;
    /* Existing P6 in-progress saves may already be beyond the old
       staging coordinate; finish them through the same preflight. */
    if(arrival&&(air.x>6.f || (air.x==6.f && dx>0))){
        (void)localPlayerCross(6.f,air.y,air.x-6.f+fmaxf(dx,0),dy,1);return;
    }
    if(retreat&&(air.x<1.f || (air.x==1.f && dx<0))){
        (void)localPlayerCross(1.f,air.y,air.x-1.f+fminf(dx,0),dy,0);return;
    }
    int n=playerStepCount(dx,dy);float sx=dx/n,sy=dy/n;
    for(int i=0;i<n;i++){
        float x=air.x,y=air.y,tx=x+sx,ty=y+sy;
        float plane=retreat?1.f:6.f;
        if((retreat&&tx<plane)||(arrival&&tx>plane)){
            float t=(plane-x)/sx,py=y+sy*t;
            if(localPlayerClear(x,y,plane,py)&&
               localPlayerCross(plane,py,sx*((float)(n-i)-t),sy*((float)(n-i)-t),arrival))return;
            return;
        }
        if(localPlayerClear(x,y,tx,ty)){air.x=tx;air.y=ty;}
        else{
            if(localPlayerClear(x,y,tx,y))air.x=tx;
            if(localPlayerClear(air.x,y,air.x,ty))air.y=ty;
        }
    }
}
#undef P6_PLAYER_SILL
