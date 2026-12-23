/* Offscreen contact sheets of the actual 7 centre meshes + 14 real controls.
   Deliberately separate from the normal seeded gameplay flow in test_horror_room_flow.
   No filesystem profile may point to the player's data. */
#include "../src/render.c"
#include "ui_archive.h"
#include "ui.h"
#define main unused_volume_probe
#include "test_volume_native.c"
#undef main
static unsigned meshBytes3(void){
    unsigned h=2166136261u;const unsigned char *c=(const unsigned char*)verts;
    for(size_t i=0;i<(size_t)vertCount*sizeof *verts;i++)h=(h^c[i])*16777619u;
    return h;
}
static int sheetSprite3(int id,const char *name){
    Sprite *s=SpriteGet(id);CHECK(s&&s->px&&s->bx1>s->bx0&&s->by1>s->by0);
    FILE *f=fopen(name,"wb");CHECK(f);fprintf(f,"P6\n%d %d\n255\n",s->w,s->h);
    int solid=0;for(int i=0;i<s->w*s->h;i++){
        unsigned c=s->px[i],a=c>>24;if(a>127)solid++;
        for(int sh=16;sh>=0;sh-=8)fputc((((c>>sh)&255)*a+26*(255-a))/255,f);
    }
    fclose(f);CHECK(solid>120);return 0;
}
int main(void){
    CHECK(getenv("CANITY_DATA_DIR")&&strstr(getenv("CANITY_DATA_DIR"),"depth-test"));
    isFullscreen=1;resIndex=0;winW=800;winH=600;renderScaleIndex=0;
    srand(253);rng_world_seed(253);RunRngSeed(253);PlatPresentLoadPreference();InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    LoopQueueStart(START_NORMAL,0);StartGame();CHECK(currentState==STATE_PLAYING);
    ULONGLONG until=GetTickCount64()+14000;
    while(GetTickCount64()<until&&PlatGpuWallDisposition()!=PLAT_GPU_WALL_DISP_VOLUME){Render3D();Sleep(24);}
    CHECK(PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);unsigned saved[7][4],pixelsByState[4];
    char name[96];setvbuf(stdout,NULL,_IONBF,0);
    UiArchiveOpen();UiArchiveSetTab(ARCHIVE_ROOMS);
    for(int k=0;k<7;k++){
        UiArchiveSelect(k);CHECK(UiArchiveSelection()==k);memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
        UiDrawArchivePage(UiArchiveGeometry());snprintf(name,sizeof name,"dossier-%d.ppm",k);CHECK(capture(name));
        snprintf(name,sizeof name,"portrait-%d.ppm",k);CHECK(!sheetSprite3(SPR_ROOM_V2_BASE+3*k,name));
        for(int s=0;s<2;s++){snprintf(name,sizeof name,"portrait-%d-op%d.ppm",k,s);CHECK(!sheetSprite3(SPR_ROOM_V2_CONTROL_BASE+2*k+s,name));}
    }
    const float dx=.375f,dy=.92702481f;
    for(int cpu=0;cpu<2;cpu++){
        CHECK(PlatPresentSetMode(cpu?PRESENT_CPU_ONLY:PRESENT_GPU_COMBINE));
        for(int k=0;k<7;k++)for(int st=0;st<4;st++){
            sceneFailed=0;vertCount=0;sceneActive=1;clock3=1.4f;g_timeSec=clock3;
            flashlightOn=1;battery=75;vignetteOn=0;hiddenIn=-1;posX=16.5f;posY=16.5f;dirX=dx;dirY=dy;
            int family=RoomArchetypeGet(k)->materialId;themeId=family;
            renderW=500;renderH=360;ApplyFov();camera3=(VolView){.eye={posX,posY,.59f,clock3},.lens={dx,dy,1,0},
                .tone={1.87f,1.87f*renderW/renderH,1,1},.haze={.036f,.057f,.072f,.068f}};
            roomTheme.active=1;roomTheme.theme=k;roomTheme.prepared=st?(RoomArchetypeGet(k)->preparationMask?RoomArchetypeGet(k)->preparationMask:1):0;
            roomTheme.spent=st==RM_USED;hatchCount=1;hatches[0].state=st==RM_WORKING?HATCH_OPENING:st==RM_USED?HATCH_FIRED:HATCH_SEALED;
            RoomThemeStartEvent(-1,0);CHECK(actualRoomPose3(k).state==st);
            float X=posX+1.98f*dx,Y=posY+1.98f*dy;
            RoomProp prop={.active=1,.kind=ROOMPROP_LANDMARK_FIRST+k,.x=X,.y=Y,.height=.94f};
            room3(&prop);CHECK(!sceneFailed&&vertCount>400&&vertCount<20000);
            for(int n=0;n<vertCount;n++)CHECK(fabsf(verts[n].p.x-X)<.5f&&fabsf(verts[n].p.y-Y)<.5f);
            unsigned center=meshBytes3();
            if(!cpu){for(int p=0;p<st;p++)CHECK(saved[k][p]!=center);saved[k][st]=center;}else CHECK(saved[k][st]==center);
            for(int side=0;side<2;side++){
                float d=(side?1:-1)*.573f;prop=(RoomProp){.active=1,.kind=ROOMPROP_CONTROL_FIRST+2*k+side,.x=X+dy*d,.y=Y-dx*d,.height=.48f,.searched=st!=0};
                room3(&prop);
            }
            /* A plain non-emissive plinth supports the inspection photograph. Not gameplay geometry. */
            block3(X,Y,-.035f,3,2.4f,.066f,0x545654);
            if(cpu)CHECK(software3());else{
                ensureWear3();CHECK(PlatVolumeDraw(verts,vertCount,&camera3,&wearAtlas3[0][0][0][0],s_wallAtlasGeneration,pixels,renderW,renderH));
                CHECK(PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);
            }
            snprintf(name,sizeof name,"props-%d-s%d-%s.ppm",k,st,cpu?"CPU":"Combine");
            unsigned ph=capture(name);for(int p=0;p<st;p++)CHECK(pixelsByState[p]!=ph);pixelsByState[st]=ph;
            printf("%s centre=%08x frame=%08x vertices=%d\n",name,center,ph,vertCount);
        }
    }
    ShutdownWorkers();PlatGpuWallShutdown();puts("PASS 7 centres / 14 controls / 21 actual dossier sprites / 56 CPU and D3D11 state captures");return 0;
}
