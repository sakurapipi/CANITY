/* WCG66 offscreen targeted test. Normal procedural floors, map and physics;
   keyboard dispatch and hold-completion are production routines. Traversal is a
   collision-checked cell-centre replay, not a real-time human playthrough. */
#include "../src/loop_frame.c"
#define main unused_canity_world_probe
#include "test_volume_native.c"
#undef main
static int moves,crossed;
static void face(float x,float y){
    float dx=x-posX,dy=y-posY,den=sqrtf(dx*dx+dy*dy);
    if(den>.001f){dirX=dx/den;dirY=dy/den;ApplyFov();}
}
static int walkto(int ex,int ey){
    int seen[MAP_HEIGHT*MAP_WIDTH],q[MAP_HEIGHT*MAP_WIDTH],n=1,head=0;
    int from=(int)posY*MAP_WIDTH+(int)posX,to=ey*MAP_WIDTH+ex;
    memset(seen,0xff,sizeof seen);seen[from]=from;q[0]=from;
    while(head<n&&seen[to]<0){
        int cur=q[head++],x=cur%MAP_WIDTH,y=cur/MAP_WIDTH;
        for(int k=0;k<4;k++){
            int X=x+(int[]){1,0,-1,0}[k],Y=y+(int[]){0,1,0,-1}[k],i=Y*MAP_WIDTH+X;
            if(X<1||Y<1||X>=MAP_WIDTH-1||Y>=MAP_HEIGHT-1||seen[i]>=0||Blocked(X+.5f,Y+.5f))continue;
            seen[i]=cur;q[n++]=i;
        }
    }
    if(seen[to]<0)return 0;
    n=0;for(int i=to;i!=from;i=seen[i])q[n++]=i;
    for(int k=n-1;k>=0;k--){
        float X=q[k]%MAP_WIDTH+.5f,Y=q[k]/MAP_WIDTH+.5f,x=posX,y=posY;
        int outside=!RoomThemeContains(x,y);face(X,Y);
        for(int j=1;j<=8;j++){float t=j/8.f,px=x+(X-x)*t,py=y+(Y-y)*t;
            if(Blocked(px,py))return 0;
            posX=px;posY=py;}
        crossed|=outside&&RoomThemeContains(posX,posY);moves++;
    }
    return 1;
}
static int pose(float x,float y,int kind,int index,int gallery){
    float ox=posX,oy=posY,best=1e9f;int gx=-1,gy=-1;
    for(int Y=(int)y-4;Y<=(int)y+4;Y++)for(int X=(int)x-4;X<=(int)x+4;X++){
        if(X<=0||Y<=0||X>=MAP_WIDTH-1||Y>=MAP_HEIGHT-1||Blocked(X+.5f,Y+.5f))continue;
        float d=Dist2(X+.5f,Y+.5f,x,y);
        if(gallery&&!HasLOS(X+.5f,Y+.5f,x,y))continue;
        posX=X+.5f;posY=Y+.5f;face(x,y);
        if(!gallery){InteractionRefreshTargets();if(hoverKind!=kind||hoverIndex!=index)continue;}
        float score=gallery?fabsf(sqrtf(d)-2.35f)+.3f*fabsf(dirX-.6f):fabsf(sqrtf(d)-.9f);
        if(score<best){best=score;gx=X;gy=Y;}
    }
    posX=ox;posY=oy;if(gx<0||!walkto(gx,gy))return 0;
    face(x,y);return 1;
}
static int hold(int kind,int id){
    float x=kind==4?hatches[id].x:roomProps[id].x,y=kind==4?hatches[id].y:roomProps[id].y;
    CHECK(pose(x,y,kind,id,0));
    int vk=g_bindings[ACT_INTERACT];keys[vk]=0;UpdateCoverInput();UpdateHeldInteraction(.02f);
    InteractionRefreshTargets();CHECK(hoverKind==kind&&hoverIndex==id);
    keys[vk]=1;
    int steps=(int)ceilf(HeldInteractionSeconds(kind)/.02f)+2;
    for(int t=0;t<steps;t++){UpdateCoverInput();UpdateHeldInteraction(.02f);}
    keys[vk]=0;UpdateCoverInput();UpdateHeldInteraction(.02f);return 0;
}
static int reload_room(int k,int v){
    SaveGame();CHECK(SaveHasPendingRun());currentState=STATE_MAIN_MENU;runInProgress=0;
    CHECK(LoadSettings());ContinueRun();
    CHECK(currentState==STATE_PLAYING&&roomTheme.active&&roomTheme.theme==k&&roomTheme.variant==v);
    return 0;
}
static int trial(int k,int v,int seed,int r){
    moves=crossed=0;currentLevel=k+1;rng_world_seed(seed);RunRngSeed(seed);srand(seed);
    GenerateLevel();if(!roomTheme.active||roomTheme.variant!=v||roomTheme.theme!=k)return -1;
    runInProgress=1;currentState=STATE_PLAYING;hiddenIn=-1;throwSelected=0;flares=2;
    flashlightOn=1;sanity=52;stamina=100;battery=80;carryGold=500;RoomThemeSetMadness(0);
    int left=-1,right=-1;
    for(int i=0;i<roomPropCount;i++)if(roomProps[i].active){
        if(roomProps[i].kind==ROOMPROP_CONTROL_FIRST+k*2)left=i;
        if(roomProps[i].kind==ROOMPROP_CONTROL_FIRST+k*2+1)right=i;
    }
    CHECK(left>=0&&right>=0);
    if(RoomThemeContains(posX,posY)){
        int ok=0;for(int y=1;y<MAP_HEIGHT-1&&!ok;y++)for(int x=1;x<MAP_WIDTH-1&&!ok;x++)
            if(!RoomThemeContains(x+.5f,y+.5f)&&!Blocked(x+.5f,y+.5f))ok=walkto(x,y);
        CHECK(ok);
    }
    CHECK(pose(roomTheme.landmarkX,roomTheme.landmarkY,4,0,1));
    int layout=roomSeedUsed;
    {
        Render3D();
        CHECK(VolumeActive());
        CHECK(r?PlatGpuWallRoute()==PLAT_GPU_WALL_OFF:PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
        char path[64];snprintf(path,sizeof path,"room%d-%c-%s.ppm",k,'A'+v,r?"CPU":"Combine");
        printf("%s %08x ",path,capture(path));
    }
    int gold=carryGold;
    CHECK(!hold(4,0));CHECK(hatches[0].state==HATCH_SEALED&&carryGold==gold&&battery==80);
    CHECK(!hold(3,k==HATCH_WARD&&v?right:left));
    if(k==HATCH_HELL||k==HATCH_STORAGE){
        CHECK(!hold(3,right));CHECK(!HatchGateCheck(0,NULL,0)&&carryGold==gold);
        CHECK(!hold(3,left));
    }else if(RoomArchetypeGet(k)->preparationMask==3)CHECK(!hold(3,right));
    CHECK(crossed);unsigned mask=roomTheme.prepared;
    CHECK(!reload_room(k,v));CHECK(roomTheme.prepared==mask&&roomSeedUsed==layout);
    /* After correct preparation attempt an actual E hold without the required
       payment, before retrying with the same stored state and valid resources. */
    float savedBattery=battery,savedSanity=sanity,savedStamina=stamina;
    int savedGold=carryGold,savedFlares=flares;
    if(k==HATCH_BOILER||k==HATCH_POWER||(k==HATCH_WARD&&!v))battery=0;
    else if(k==HATCH_STORAGE||k==HATCH_HELL)carryGold=0;
    else if(k==HATCH_WARD)sanity=24;
    else if(k==HATCH_BRICK)stamina=30;
    else flares=0;
    {float b0=battery,h0=sanity,s0=stamina;int g0=carryGold,f0=flares;
     CHECK(!hold(4,0));CHECK(!roomTheme.spent&&hatches[0].state==HATCH_SEALED);
     CHECK(b0==battery&&h0==sanity&&s0==stamina&&g0==carryGold&&f0==flares);}
    battery=savedBattery;sanity=savedSanity;stamina=savedStamina;carryGold=savedGold;flares=savedFlares;
    if(k==HATCH_BRICK){
        /* Known safe target, including an invalidation during opening. */
        CHECK(pose(hatches[0].x,hatches[0].y,4,0,0));
        for(int m=0;m<MON_HUNTER_MAX;m++)monHunters[m].active=0;
        CHECK(!HatchGateCheck(0,NULL,0));
        int ok=0;for(int y=1;y<MAP_HEIGHT-1&&!ok;y++)for(int x=1;x<MAP_WIDTH-1&&!ok;x++){
            float d=Dist2(x+.5f,y+.5f,posX,posY);
            if(d>64&&d<400&&!Blocked(x+.5f,y+.5f)){
                monHunters[0].active=1;monHunters[0].x=x+.5f;monHunters[0].y=y+.5f;ok=1;}
        }
        CHECK(ok);CHECK(!hold(4,0));CHECK(hatches[0].state==HATCH_OPENING);
        monHunters[0].active=0;HatchTick(.46f);CHECK(hatches[0].state==HATCH_SEALED&&stamina==100);
        monHunters[0].active=1;
    }
    CHECK(!hold(4,0));CHECK(hatches[0].state==HATCH_OPENING);
    float mx=monHunters[0].x,my=monHunters[0].y;
    HatchTick(.46f);CHECK(hatches[0].state==HATCH_FIRED&&roomTheme.spent);
    switch(k){
    case 0:{float x=posX+.01f,y=posY;RoomThemeRedirectNoise(&x,&y);CHECK(battery==60&&RoomThemeEventRemaining()==45&&x==roomTheme.landmarkX&&y==roomTheme.landmarkY);break;}
    case 1:{int n=0,sum=0;for(int i=0;i<containerCount;i++)if(RoomThemeVaultChest(i)){n++;int reward=RoomThemeVaultReward(i);CHECK(reward>=0);sum+=reward;}
            CHECK(n>=3&&sum>=100&&sum<=150&&carryGold==375&&RoomThemeNoiseMul()==1.25f);break;}
    case 2:CHECK(battery==55&&RoomThemeMapRevealed()&&RoomThemeFreeMapRemaining()==15);break;
    case 3:CHECK(v?(sanity==32&&battery==fminf(130,BatteryMax())):(sanity==fminf(87,SanityMax())&&battery==60));break;
    case 4:CHECK(posX==mx&&posY==my&&monHunters[0].stun>=5&&stamina==60);break;
    case 5:CHECK(carryGold==325&&RoomThemeMadness()&&RoomThemeNoiseMul()==1.35f&&RoomThemeLootMul()==1.25f);break;
    case 6:CHECK(flares==1&&RoomThemeEventRemaining()==20);break;
    }
    int g=carryGold,b=battery,f=flares;float tm=RoomThemeEventRemaining();
    CHECK(!HatchFireEffect(0)&&g==carryGold&&b==(int)battery&&f==flares);
    CHECK(!reload_room(k,v));CHECK(roomTheme.spent&&hatches[0].state==HATCH_FIRED&&roomSeedUsed==layout);
    CHECK(g==carryGold&&b==(int)battery&&f==flares&&fabsf(RoomThemeEventRemaining()-tm)<.05f);
    CHECK((k!=HATCH_HELL||RoomThemeMadness())&&!HatchGateCheck(0,NULL,0));
    printf("OK kind=%d layout=%d seed=%d cells=%d entered=%d event=%.1f\n",k,v,seed,moves,crossed,tm);return 0;
}
int main(void){
    CHECK(getenv("CANITY_DATA_DIR")&&strstr(getenv("CANITY_DATA_DIR"),"depth-test"));
    setvbuf(stdout,NULL,_IONBF,0);
    isFullscreen=1;resIndex=0;winW=800;winH=600;renderScaleIndex=0;
    srand(253);rng_world_seed(253);RunRngSeed(253);PlatPresentLoadPreference();
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();CHECK(currentState==STATE_PLAYING);
    ULONGLONG until=GetTickCount64()+14000;
    while(GetTickCount64()<until&&PlatGpuWallDisposition()!=PLAT_GPU_WALL_DISP_VOLUME){Render3D();Sleep(24);}
    printf("Native warmup: route=%d pass=%d active=%d\n",PlatGpuWallRoute(),PlatGpuWallDisposition(),VolumeActive());
    CHECK(PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
    /* Capture by backend, rather than destroying and warming a real D3D11 device
       on each case. Both independently traverse and settle the complete route. */
    for(int r=0;r<2;r++){
        CHECK(PlatPresentSetMode(r?PRESENT_CPU_ONLY:PRESENT_GPU_COMBINE));
        for(int k=0;k<7;k++)for(int v=0;v<2;v++){
            int ok=-1;for(int i=0;i<64&&ok<0;i++)ok=trial(k,v,9253+i,r);
            CHECK(ok==0);
        }
    }
    ShutdownWorkers();PlatGpuWallShutdown();puts("PASS 14 generated layouts/28 actual frames and independent reject, prepare, commit, save and continue paths");return 0;
}
