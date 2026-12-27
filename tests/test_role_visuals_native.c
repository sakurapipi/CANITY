/* Native offscreen role presentation regression. Use real role activation/tick
   and the production scene builder with both backends. Never use player saves. */
#include "../src/render.c"
#include "config_256.h"
#define main unused_volume_probe
#include "test_volume_native.c"
#undef main

static unsigned frameHash(void) {
    unsigned h=2166136261u;
    for(int i=0;i<renderW*renderH;i++)h=(h^pixels[i])*16777619u;
    return h;
}

static int worldModelVertices(float x,float y) {
    int n=0;
    sceneFailed=vertCount=0;sceneActive=1;clock3=(float)g_timeSec;
    scenery3();
    for(int i=0;i<vertCount;i++) {
        V3 p=verts[i].p;
        if(p.z>.12f && fabsf(p.x-x)<.80f && fabsf(p.y-y)<.80f)n++;
    }
    return n;
}

static int handsVertices(void) {
    sceneFailed=vertCount=0;sceneActive=1;
    camera3.tone[0]=1.7f;camera3.tone[1]=2.8f;
    hands3();return vertCount;
}

static void cameraAt(float x,float y,float dx,float dy) {
    posX=x;posY=y;dirX=dx;dirY=dy;
    ApplyFov();
}

static void prepareRole(int role) {
    ProtocolFloorReset();protocolProfile.selected=(unsigned)role;
    protocolProfile.unlocked=15;
    ProtocolBegin(0,0);protocolRun.cooldown=0;
    hiddenIn=-1;sanity=battery=stamina=85;
    cameraAt(16.5f,16.5f,1,0);
}

static unsigned classicFrame(void) {
    memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
    for(int x=0;x<renderW;x++){zBuffer[x]=100;flashTab[x]=1;}
    RenderSprites();
    return frameHash();
}

static int checkGeometry(void) {
    float x,y;
    for(int role=0;role<4;role++) {
        prepareRole(role);
        int baseline=handsVertices();
        float startX=posX,startY=posY;
        CHECK(!ProtocolAbilityMarker(&x,&y));
        ProtocolActivate();ProtocolTick(.40f);
        CHECK(ProtocolAbilityRemaining()>0);
        CHECK(handsVertices()>baseline);
        CHECK(ProtocolAbilityMarker(&x,&y)==(role==1||role==2?role:0));
        if(role==1||role==2) {
            int model=worldModelVertices(x,y);
            printf("role=%d active raised world vertices=%d\n",role,model);
            CHECK(model>100);
        }
        ProtocolTick(.70f);
        CHECK(ProtocolAbilityRemaining()>0);
        CHECK(role==3?handsVertices()>baseline:handsVertices()==baseline);
        if(role==1||role==2) {
            CHECK(ProtocolAbilityMarker(&x,&y)==role);
            CHECK(role!=2 || x>startX+2.f);
            CHECK(fabsf(y-startY)<.0001f);
            unsigned visible=classicFrame();
            CHECK(worldModelVertices(x,y)>100);
            ProtocolTick(10);
            CHECK(ProtocolAbilityRemaining()==0);
            CHECK(!ProtocolAbilityMarker(&x,&y));
            CHECK(classicFrame()!=visible);
            CHECK(worldModelVertices(x,y)==0);
        } else if(role==3) {
            CHECK(ProtocolContactLoss(10,10)<10);
            CHECK(ProtocolAbilityRemaining()==0&&ProtocolShieldImpact()>0);
            CHECK(handsVertices()>baseline);
            ProtocolTick(.4f);
            CHECK(handsVertices()==baseline);
        } else {
            ProtocolTick(10);
            CHECK(ProtocolAbilityRemaining()==0&&handsVertices()==baseline);
        }
    }
    /* The ordinary throwable is separate from the role hologram. Activate
       it via its real deployment API and verify the original folded/armed doll. */
    prepareRole(0);
    sceneActive=1;sceneFailed=vertCount=0;clock3=(float)g_timeSec;
    effects3();int noDecoy=vertCount;
    PlaceDecoy(18.f,16.5f);
    CHECK(decoysArr[0].active&&!decoysArr[0].armed);
    sceneActive=1;sceneFailed=vertCount=0;clock3=(float)g_timeSec;
    effects3();int folded=vertCount;
    CHECK(folded>noDecoy+300);
    CHECK(ArmDecoy()>0 && decoysArr[0].armed);
    sceneFailed=vertCount=0;effects3();
    CHECK(vertCount>folded);
    DecoyTick(15.f);CHECK(!decoysArr[0].active);
    sceneFailed=vertCount=0;effects3();CHECK(vertCount==noDecoy);
    /* Early contact should end a non-upgraded Lumen double, not leave a
       detached render-only figure behind after the lure ceases. */
    prepareRole(2);ProtocolActivate();ProtocolTick(.4f);
    CHECK(ProtocolAbilityMarker(&x,&y)==2);
    monHunters[0].active=1;monHunters[0].x=x;monHunters[0].y=y;
    ProtocolTick(.05f);
    CHECK(ProtocolAbilityRemaining()==0&&!ProtocolAbilityMarker(&x,&y));
    monHunters[0].active=0;
    puts("ordinary folded/armed decoy expires; Lumen moves then fades on direct hunter contact");
    return 0;
}

/* Same scene, no window and same clock. Render3D uses this actual scene3
   route before overlays; the two render backends select identical geometry. */
static int checkFrames(int mode) {
    CHECK(PlatPresentSetMode(mode));
    const char *name=mode==PRESENT_CPU_ONLY?"CPU":"Combine";
    char file[80];
    prepareRole(1);
    ULONGLONG until=GetTickCount64()+9000;
    do {
        CHECK(scene3(1));
        if(mode==PRESENT_CPU_ONLY||PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME)break;
        Sleep(80);
    } while(GetTickCount64()<until);
    CHECK(mode==PRESENT_CPU_ONLY?PlatGpuWallRoute()==PLAT_GPU_WALL_OFF:
          PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
    /* Actual beginning / running / expired hand feedback for all four roles.
       The first three intentionally lower the hand after 0.85s. Ward holds
       the guarded posture until the first hit or expiration. */
    for(int role=0;role<4;role++) {
        prepareRole(role);
        CHECK(scene3(1));unsigned baseline=frameHash();
        ProtocolActivate();ProtocolTick(.4f);
        CHECK(scene3(1));CHECK(frameHash()!=baseline);
        snprintf(file,sizeof file,"%s-role%d-hand.ppm",name,role);capture(file);
        ProtocolTick(10);
        CHECK(ProtocolAbilityRemaining()==0);
        CHECK(scene3(1));CHECK(frameHash()==baseline);
    }
    for(int role=1;role<=2;role++) {
        prepareRole(role);
        ProtocolActivate();ProtocolTick(1.10f);
        float x,y;CHECK(ProtocolAbilityMarker(&x,&y)==role);
        const float px[]={-1.75f,0,1.75f},py[]={0,-1.75f,0};
        const float dx[]={1,0,-1},dy[]={0,1,0};
        unsigned activeFrame[3];
        for(int i=0;i<3;i++) {
            cameraAt(x+px[i],y+py[i],dx[i],dy[i]);
            CHECK(scene3(1));
            snprintf(file,sizeof file,"%s-role%d-view%d.ppm",name,role,i);
            activeFrame[i]=capture(file);
        }
        /* Thick wall between the viewer and marker. Neither an unlit nor an
           emissive skill may become a through-wall X-ray. */
        cameraAt(x-2.2f,y,1,0);
        int wx=(int)x-1,wy=(int)y;
        for(int k=-2;k<=2;k++)worldMap[wy+k][wx]=1;
        CHECK(scene3(1));
        unsigned occluded=frameHash();
        snprintf(file,sizeof file,"%s-role%d-wall.ppm",name,role);capture(file);
        ProtocolTick(10);
        CHECK(ProtocolAbilityRemaining()==0);
        CHECK(scene3(1));CHECK(frameHash()==occluded);
        for(int k=-2;k<=2;k++)worldMap[wy+k][wx]=0;
        for(int i=0;i<3;i++) {
            cameraAt(x+px[i],y+py[i],dx[i],dy[i]);
            CHECK(scene3(1));CHECK(activeFrame[i]!=frameHash());
            snprintf(file,sizeof file,"%s-role%d-view%d-off.ppm",name,role,i);
            capture(file);
        }
        printf("%s role=%d front/side/rear differs from expired; wall equals expired.\n",name,role);
    }
    prepareRole(0);
    PlaceDecoy(posX+1.5f,posY);
    CHECK(scene3(1));snprintf(file,sizeof file,"%s-decoy-folded.ppm",name);capture(file);
    CHECK(ArmDecoy()>0);
    CHECK(scene3(1));snprintf(file,sizeof file,"%s-decoy-armed.ppm",name);capture(file);
    DecoyTick(15.f);
    return 0;
}

int main(int argc,char **argv) {
    CHECK(getenv("CANITY_DATA_DIR")&&strstr(getenv("CANITY_DATA_DIR"),"role-verify"));
    setvbuf(stdout,NULL,_IONBF,0);
    isFullscreen=0;resIndex=0;winW=640;winH=480;renderScaleIndex=0;
    srand(256);rng_world_seed(256);RunRngSeed(256);
    PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    CanitySetRuleVersion(CANITY_RULES_256_RC1);
    currentLevel=1;currentState=STATE_PLAYING;g_timeSec=4;
    renderW=432;renderH=288;flashlightOn=1;vignetteOn=0;throwSelected=-1;
    perception=PerceptionEvaluate(1,g_timeSec);
    memset(worldMap,0,sizeof worldMap);
    for(int j=0;j<MAP_HEIGHT;j++)for(int i=0;i<MAP_WIDTH;i++)
        worldMap[j][i]=(i<12||i>23||j<12||j>22);
    CHECK(!checkGeometry());
    if(argc>1 && !strcmp(argv[1],"frames")) {
        CHECK(!checkFrames(PRESENT_CPU_ONLY));
        CHECK(!checkFrames(PRESENT_GPU_COMBINE));
    }
    ShutdownWorkers();PlatGpuWallShutdown();
    puts("PASS four role activation/hand lifetimes, world markers, classic sprites, decoy and native CPU/Combine frames when requested");
    return 0;
}
