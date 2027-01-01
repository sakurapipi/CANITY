/* Two docking sockets at the edge of the fixed 36x36 save atlas. The
   outgoing socket is on the ground deck, outside the occupied wings of
   stacked maps. Only the sealed lift changes sockets on a floor swap. */
static int nativeFloor, marketLive, shutterOpen, leverLatch, counterAccess;
int AirCounterAccess(void){return counterAccess && AirOpenMarket();}
int AirArriving(void){return air.phase>=AIR_DRAFT && air.phase<=AIR_LEAVE;}
int AirNative(void){return air.enabled && nativeFloor && !extLayout && !trainingMode;}
int AirHasAnnex(void){
    return AirNative() && (isEndlessRun || currentLevel<Sys256RunLastFloor());
}
void AirResumeLayout(int native){
    AirP6Restore(NULL);nativeFloor=!!native;marketLive=shutterOpen=counterAccess=0;leverLatch=1;
}
void AirBeginLayout(void){
    if(air.enabled && !air.phase)air.time=0;
    AirResumeLayout(air.enabled && VHSeries() && !trainingMode && !dailyMode && !campaignMode && !protocolRun.story);
    extLayout=nativeFloor && VerticalCapture(1,1.5f,1.5f).generation>=4;
}
static void outgoing(int *x,int *y){
    if(VHTriple()){*x=11;*y=29;}
    else if(VerticalActive()){*x=24;*y=1;}
    else{*x=AirSpan()<32?27:28;*y=AirSpan()<32?21:26;}
}
void AirDockOrigin(int *x,int *y){
    if(AirArriving()){*x=0;*y=26;}
    else outgoing(x,y);
}
static int outgoingCell(int x,int y,int pad){
    int ox,oy;outgoing(&ox,&oy);
    return AirHasAnnex() && x>=ox-pad && x<=ox+6+pad && y>=oy-pad && y<=oy+4+pad;
}
int AirReserved(int x,int y){
    if(extLayout)return reserved6(x,y);
    if(!AirNative())return 0;
    if(currentLevel>1 && x<=8 && y>=25 && y<=31)return 1;
    if(currentLevel>1 && VerticalActive() && x==7 && y>=21 && y<=28)return 1;
    if(!AirHasAnnex())return 0;
    if(VHTriple() && x>=8 && x<=10 && y>=25 && y<=32)return 1;
    return outgoingCell(x,y,2);
}
int AirChamberCell(int x,int y){
    if(!AirNative())return 0;
    int a,b;AirDockOrigin(&a,&b);
    return (AirArriving() || AirHasAnnex()) && x>=a && x<a+7 && y>=b && y<b+5;
}
static int inAnnex(float x,float y){
    int a,b;outgoing(&a,&b);
    return AirHasAnnex() && x>=a+1 && x<a+6 && y>=b+1 && y<b+4;
}
int AirInside(void){return inAnnex(posX,posY) && !AirArriving();}
int AirOpenMarket(void){return extLayout?air.phase==AIR_ENTRY&&hiddenIn<0&&breakerOpen:AirInside() && !air.phase && hiddenIn<0 && breakerOpen;}
int AirBooth(int i){
    int a,b;outgoing(&a,&b);
    return AirHasAnnex() && (unsigned)i<(unsigned)hideSpotCount &&
        fabsf(hideSpots[i].x-a-5.55f)<.01f && fabsf(hideSpots[i].y-b-1.18f)<.01f;
}
static void deckTiles(int x,int y,int tile){
    for(int j=1;j<=3;j++)for(int i=1;i<=5;i++)worldMap[y+j][x+i]=tile;
}
static void pocket(int ox,int oy){
    for(int y=oy;y<=oy+4;y++)for(int x=ox;x<=ox+6;x++)worldMap[y][x]=1;
}
/* Reserve before loot, monsters, hatches and power routes are assigned.
   Perimeter walks reconnect the edges cut by the two service recesses. */
void AirCarveApron(void){
    if(extLayout){planExternal();return;}
    if(!AirNative())return;
    if(currentLevel>1){
        pocket(0,26);
        if(!VerticalActive()){
            for(int x=1;x<=7;x++){
                worldMap[25][x]=0;
                if(AirSpan()>32)worldMap[31][x]=0;
            }
        }
        int top=VerticalActive()?21:25;
        int bottom=AirSpan()>32 && !VerticalActive()?31:28;
        for(int y=top;y<=bottom;y++)worldMap[y][7]=0;
        if(VerticalActive()&&!VHTriple())for(int x=1;x<=7;x++)worldMap[21][x]=0;
    }
    if(!AirHasAnnex())return;
    int a,b;outgoing(&a,&b);pocket(a,b);
    if(VHTriple()){
        /* Do not turn the arrival hall into a four-step shortcut. */
        for(int y=26;y<=32;y++)worldMap[y][8]=1;
        for(int y=25;y<=32;y++)worldMap[y][9]=worldMap[y][10]=0;
    }else if(VerticalActive()){
        for(int x=21;x<a;x++)worldMap[3][x]=0;
        for(int y=2;y<=4;y++)worldMap[y][a-1]=0;
    }else{
        for(int y=b-1;y<=b+5 && y<AirSpan()-1;y++){
            worldMap[y][a-1]=worldMap[y][a-2]=0;
            if(a==27)worldMap[y][25]=0;
        }
        for(int x=a;x<AirSpan()-1;x++){
            worldMap[b-1][x]=0;
            if(b+5<AirSpan()-1)worldMap[b+5][x]=0;
        }
    }
}
void AirSetObjectives(void){
    if(extLayout){
        if(socketsP6[1].nx){posX=socketsP6[1].x+.49f;posY=socketsP6[1].y;}
        if(socketsP6[0].nx){exitX=socketsP6[0].x-.259f;exitY=socketsP6[0].y;}
        return;
    }
    if(!AirNative())return;
    if(currentLevel>1){posX=7.5f;posY=28.5f;}
    if(AirHasAnnex()){
        int a,b;outgoing(&a,&b);
        exitX=a-.5f;exitY=b+2.5f;
    }
}
static void nativeDoors(void){
    int a,b;outgoing(&a,&b);
    if(AirHasAnnex())doors[0]=(AirDoor){a-.006f,b+2.5f,1,0};
    if(currentLevel>1)doors[1]=(AirDoor){7.006f,28.5f,-1,0};
}
void AirInstallAnnex(void){
    if(!AirHasAnnex())return;
    int a,b;outgoing(&a,&b);
    pocket(a,b);
    if(hideSpotCount<HIDESPOT_MAX){
        /* Keep the slot stable, but invisible to scavenger target selection
           until the grid actually opens. */
        hideSpots[hideSpotCount++]=(HideSpot){.x=a+5.55f,.y=b+1.18f};
    }
    shutterOpen=0;
}
void AirSyncGate(float dt){
    if(extLayout){if(!air.phase&&breakerOpen&&dt>0&&!CircuitIsolated())air.time=fminf(.92f,air.time+dt);return;}
    if(!AirHasAnnex() || air.phase || !breakerOpen || shutterOpen || !(dt>0))return;
    /* The pressure puzzle already drives the shutter with its own motor.
       Fuse floors use the otherwise idle OUT timer in the same save slot. */
    if(!CircuitIsolated())air.time=fminf(.92f,air.time+dt);
    int a,b;outgoing(&a,&b);
    if(AirEntryOpening()>=1.f){
        deckTiles(a,b,0);worldMap[b+2][a]=0;shutterOpen=1;
        for(int i=0;i<hideSpotCount;i++)if(AirBooth(i))hideSpots[i].active=1;
        AudioPlayWorld(SFX_GATE,a+1,b+2.5f,.55f,9,1);
    }
}
void AirLayoutRestore(void){
    if(!AirNative())return;
    int a,b;outgoing(&a,&b);
    shutterOpen=AirHasAnnex() && !worldMap[b+2][a];
    marketLive=0;leverLatch=1;
    for(int i=0;i<hideSpotCount;i++)if(AirBooth(i))
        hideSpots[i].active=shutterOpen || (air.phase && !AirArriving());
    if(!air.phase){
        if(!isfinite(air.time) || air.time<0)air.time=0;
        if(shutterOpen)air.time=.92f;
    }
    if(air.phase){
        AirDockOrigin(&a,&b);air.x=posX-a;air.y=posY-b;
        if(AirArriving())worldMap[28][6]=air.phase==AIR_LEAVE?0:1;
    }
}
int AirAnnexBlocked(float x,float y){
    if(!AirNative())return 0;
    int a,b;AirDockOrigin(&a,&b);
    float u=x-a,v=y-b;
    if(u<0 || u>=7 || v<0 || v>=5 || (!AirArriving() && !AirHasAnnex()))return 0;
    if(!AirArriving() && u<1.f && v>2 && v<3 && !shutterOpen)return 1;
    if(u>=1 && u<6){
        if(v>3.32f || v<1.32f)return 1;
        if(u>1.9f && u<5.04f && v<1.42f)return 1;
        if(u>5.04f && v<1.76f && !AirBooth(hiddenIn))return 1;
    }
    return 0;
}

static Monster *annexActor(int index){
    return index<MON_HUNTER_MAX?&monHunters[index]:&lightBeasts[index-MON_HUNTER_MAX];
}
static int seesBoothEntry(float x,float y){
    return Dist2(x,y,posX,posY)<2.25f && HasLOS(x,y,posX,posY);
}
int AirWitnessed(void){
    for(int i=0;i<MON_HUNTER_MAX+LIGHTBEAST_MAX;i++){
        Monster *m=annexActor(i);
        if(m->active && m->stun<=0 && seesBoothEntry(m->x,m->y))return 1;
    }
    return (WardenActive() && seesBoothEntry(WardenX(),WardenY())) ||
        (SpiderActive() && seesBoothEntry(SpiderX(),SpiderY())) ||
        (ScavengerActive() && seesBoothEntry(ScavengerX(),ScavengerY()));
}
static int trapped(float x,float y){
    int a,b;outgoing(&a,&b);
    return x>=a+.78f && x<a+6 && y>b+1 && y<b+4;
}
/* Only actual occupants receive the pressure discharge. They remain
   visible and stunned for six seconds before the sealed floor retires. */
static int occupants(int effect){
    int count=0;
    for(int i=0;i<MON_HUNTER_MAX+LIGHTBEAST_MAX;i++){
        Monster *m=annexActor(i);
        if(!m->active || !trapped(m->x,m->y))continue;
        ++count;
        if(effect==1){m->stun=fmaxf(6,m->stun);m->repath=0;}
        if(effect==2)m->active=0;
    }
#define ANNEX_SPECIAL(name,release) do { \
    if(name##Active() && trapped(name##X(),name##Y())){ \
        ++count; \
        if(effect==1)name##Cart260(name##X(),name##Y(),6.f); \
        if(effect==2)release(); \
    } \
}while(0)
    ANNEX_SPECIAL(Warden,WardenReset);
    ANNEX_SPECIAL(Spider,SpiderReset);
    ANNEX_SPECIAL(Scavenger,ScavengerReset);
    ANNEX_SPECIAL(Collector,CollectorReset);
#undef ANNEX_SPECIAL
    return count;
}
int AirThreatCount(void){
    if(extLayout){int n=0;for(int i=0;i<AirP6ThreatSlots();i++)n+=AirFollowerAt(i,NULL,NULL);return n;}
    return AirInside()?occupants(0):0;
}
int AirSealingLive(void){return AirNative() && air.phase==AIR_SEAL && air.time<.85f;}
static void seatPlayer(void){
    int a,b;AirDockOrigin(&a,&b);
    posX=a+air.x;posY=b+air.y;
}
int AirFreeInput(float dt){
    int use=ActionIsDown(ACT_INTERACT);
    if(!use)leverLatch=0;
    if(resetInputState && use)leverLatch=1;
    if(!AirOpenMarket() || !PlatFocused() || (isMapOpen && mapFullScreen) || ControlActive() ||
       lockActive || isCharging || cranking || calibActive || Tact256WheelOpen()){
        if(use)leverLatch=1;
        if(marketLive){CounterReset();marketLive=0;}
        return 0;
    }
    int a,b;outgoing(&a,&b);
    air.x=posX-a;air.y=posY-b;
    if(!marketLive){counterAccess=1;CounterReady();counterAccess=0;marketLive=1;}
    int press=use&&!leverLatch;leverLatch=use;
    if(atEntryLever() && air.x>=1.24f){
        CounterReset();
        if(press){
            isMapOpen=mapFullScreen=0;marketLive=0;
            air.level=currentLevel;held=1;
            AchievementP6SealRequested();
            endPursuit();step(AIR_SEAL);
            PlaySfx(SFX_CRANK,.6f);
        }
        return 1;
    }
    counterAccess=1;
    int consumed=CounterTick(dt,press,use);
    counterAccess=0;
    return consumed;
}
void AirTickSeal(float dt){
    if(air.phase==AIR_SEAL && air.time>=.29f && shutterOpen){
        /* Close the actual path as soon as the remaining clearance is
           smaller than a pursuer. The remaining door travel is visible. */
        int a,b;outgoing(&a,&b);
        /* Resolve the narrow closing strip before changing navigation.
           A body already across the sill stays inside. */
        for(int i=0;i<MON_HUNTER_MAX+LIGHTBEAST_MAX;i++){
            Monster *m=annexActor(i);
            if(!m->active || fabsf(m->y-(b+2.5f))>=.5f ||
               m->x<a-.24f || m->x>a+1.24f)continue;
            int inside=m->x>=a+1.f;
            m->x=inside?a+1.25f:a-.25f;
            m->repath=0;
            if(!inside)m->stun=fmaxf(m->stun,.45f);
        }
        shutterOpen=0;worldMap[b+2][a]=1;
        AudioPlayWorld(SFX_IMPACT,a+1,b+2.5f,.32f,5,1);
    }
    if(air.phase==AIR_SEAL && air.time>=.85f){
        int a,b;outgoing(&a,&b);
        shutterOpen=0;worldMap[b+2][a]=1;
        step(AIR_PRESSURE);
        TrailExit259();RunEconomyFloorGold();
        PlaySfx(SFX_GATE,.72f);SaveGame();
        return;
    }
    if(air.phase!=AIR_PRESSURE)return;
    if(air.time-dt<.19f && air.time>=.19f)PlaySfx(SFX_IMPACT,.34f);
    if(air.time-dt<1.2f && air.time>=1.2f){
        ControlReset();occupants(1);PlaySfx(SFX_POWER,.6f);
    }
    if(air.time<1.2f || (occupants(0) && air.time<7.2f))return;
    occupants(2);step(AIR_READY);FieldP4Seal();CounterReady();SaveGame();
    PlaySfx(SFX_PICKUP,.35f);
}
void AirClearDock(void){
    /* A clear threshold is required before the return door can close. */
    worldMap[28][6]=1;
    deckTiles(0,26,1);
    step(AIR_OUT);held=1;leverLatch=1;
    PlaySfx(SFX_GATE,.44f);
    memset(keyPressed,0,sizeof keyPressed);
    SaveGame();
}
