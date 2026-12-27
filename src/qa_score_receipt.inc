/* Opt-in local executable receipt. Does not open WinMM or a window; never
   accepts an existing profile. Limit writes to one new private TEMP child. */
#include "music_mood.h"
#include "music_pcm.h"
#include "room_archetype.h"
static FILE *scoreLog;
static int scorePass=1,scoreBlockSize;
static void ScoreU(FILE *f,unsigned n,int bytes){while(bytes--){fputc((int)(n&255),f);n>>=8;}}
static double ScoreSample(const wchar_t *root,const char *name,float seconds,int cue,int saveWave){
    short samples[8192];double sq=0,peak=0;unsigned count=0;
    int blocks=(int)ceilf(seconds*22050/scoreBlockSize);
    wchar_t path[MAX_PATH];FILE *wave=NULL;
    if(saveWave){
        swprintf(path,MAX_PATH,L"%ls\\%hs.wav",root,name);
        if(!(wave=_wfopen(path,L"wb"))){scorePass=0;return 0;}
        unsigned bytes=(unsigned)blocks*(unsigned)scoreBlockSize*4;
        fwrite("RIFF",1,4,wave);ScoreU(wave,36+bytes,4);fwrite("WAVEfmt ",1,8,wave);
        ScoreU(wave,16,4);ScoreU(wave,1,2);ScoreU(wave,2,2);ScoreU(wave,22050,4);
        ScoreU(wave,88200,4);ScoreU(wave,4,2);ScoreU(wave,16,2);fwrite("data",1,4,wave);ScoreU(wave,bytes,4);
    }
    for(int b=0;b<blocks;b++){
        MusicGameFrame((float)scoreBlockSize/22050.f,0,1);
        if(b==0 && cue==1){volumeF=.8f;PlaySfx(SFX_PICKUP,.7f);}
        if(cue==2 && b==0){volumeF=.8f;AudioUpdateListener(10,10,1,0);
            AudioPlayWorld(SFX_HUNTER_STEP_2,10,8,.85f,10,1);}
        if(cue==2 && b==15)PlaySfx(SFX_PICKUP,.7f);
        if(!b && (cue==3 || cue==4)){
            AudioUpdateListener(10,10,1,0);
            AudioPlayWorld(cue==3?SFX_HUNTER_VOICE:SFX_LIGHT_LAUGH,13,10,NEARBY_LAUGH_GAIN,16.f,4);
        }
        int n=AudioOfflineBlock(samples,8192);
        if(n!=scoreBlockSize){scorePass=0;break;}
        if(wave && fwrite(samples,4,n,wave)!=(size_t)n)scorePass=0;
        for(int i=0;i<2*n;i++){double v=samples[i]/32768.;sq+=v*v;peak=fmax(peak,fabs(v));count++;}
    }
    if(wave && fclose(wave))scorePass=0;
    double rms=count?sqrt(sq/count):0;
    fprintf(scoreLog,"%s,%.2f,%d,%d,%d,%u,%.7f,%.7f\n",name,100.*sanity/fmax(1,SanityMax()),
      (int)currentState,(int)MusicCurrentScene(),(int)MusicCurrentProvider(),count,rms,peak);
    return rms;
}
static int ScoreReceiptRun(int cues){
    wchar_t temp[MAX_PATH],dest[MAX_PATH],envDir[MAX_PATH],receipt[MAX_PATH],search[MAX_PATH];
    if(!GetTempPathW(MAX_PATH,temp)||!GetEnvironmentVariableW(L"CANITY_DATA_DIR",envDir,MAX_PATH)||
       !GetFullPathNameW(envDir,MAX_PATH,dest,NULL))return 81;
    size_t n=wcslen(temp);const wchar_t *child=dest+n;
    if(wcslen(dest)<n+19 || wcslen(dest)>MAX_PATH-55 || _wcsnicmp(dest,temp,n) ||
       _wcsnicmp(child,L"canity-score-check-",19)||wcschr(child,L'\\')||wcschr(child,L'/'))return 81;
    DWORD attr=GetFileAttributesW(dest);
    if(attr==INVALID_FILE_ATTRIBUTES||!(attr&FILE_ATTRIBUTE_DIRECTORY)||(attr&FILE_ATTRIBUTE_REPARSE_POINT))return 81;
    swprintf(search,MAX_PATH,L"%ls\\*",dest);
    WIN32_FIND_DATAW e;HANDLE h=FindFirstFileW(search,&e);
    if(h==INVALID_HANDLE_VALUE)return 81;
    int empty=1;do{if(wcscmp(e.cFileName,L".")&&wcscmp(e.cFileName,L".."))empty=0;}while(FindNextFileW(h,&e));FindClose(h);
    if(!empty)return 81;
    SetEnvironmentVariableW(L"CANITY_DATA_DIR_AUTO",L"0");_wputenv_s(L"CANITY_DATA_DIR_AUTO",L"0");
    SetEnvironmentVariableW(L"CANITY_DEPTH_LOCAL",L"1");_wputenv_s(L"CANITY_DEPTH_LOCAL",L"1");
    swprintf(receipt,MAX_PATH,L"%ls\\score.csv",dest);
    scoreLog=_wfopen(receipt,L"wb");if(!scoreLog)return 82;
    fprintf(scoreLog,"cue,sanity_percent,game_state,logical_scene,provider,stereo_samples,rms,peak\n");
    MusicInit();MusicLoadGameTracks();scoreBlockSize=AudioOfflineStart();
    if(!scoreBlockSize||scoreBlockSize>4096){fclose(scoreLog);return 83;}
    int useFiles=MusicCurrentProvider()==MUSIC_LOCAL;
    if(useFiles && (!MusicPcmAvailable(MUSIC_EXPLORE) || MusicPcmRequestedSlot()!=MUSIC_EXPLORE))scorePass=0;
    volumeF=0;musicVolumeF=.8f;
    if(ScoreSample(dest,"menu",2,0,1)<.001)scorePass=0;
    StartGame();volumeF=0;musicVolumeF=.8f;
    if(currentState!=STATE_PLAYING)scorePass=0;
    const int pct[]={100,80,79,30,29,5,30,80};
    const char *names[]={"health100","health80","health79","health30","health29","health05","recover30","recover80"};
    for(unsigned i=0;i<sizeof(pct)/sizeof(*pct);i++){
        sanity=SanityMax()*(pct[i]/100.f);
        (void)ScoreSample(dest,"transition",1.7f,0,0);
        if(ScoreSample(dest,names[i],i==2?16.f:3.f,cues&&i==5?2:0,1)<.001)scorePass=0;
    }
    if(useFiles && MusicPcmRequestedSlot()!=MUSIC_EXPLORE)scorePass=0;
    /* Use the published material at the player cell, not the last activated
       hatch, nor roomTheme.theme. Restore physical state before save. */
    {
        int x=(int)posX,y=(int)posY;
        if((unsigned)x>=MAP_WIDTH || (unsigned)y>=MAP_HEIGHT){scorePass=0;}
        else{
            CellMeta prev=cellMeta[y][x];
            for(int t=0;t<7;t++){
                const RoomArchetype *ar=RoomArchetypeGet(t);
                cellMeta[y][x].roomId=1;cellMeta[y][x].themeId=(unsigned char)ar->materialId;
                sanity=SanityMax()*.45f;
                char name[30];snprintf(name,sizeof name,"ambience_room%d",t);
                if(MusicWorldAtPlayer().room!=ar->materialId)scorePass=0;
                (void)ScoreSample(dest,"transition",1.7f,0,0);
                if(ScoreSample(dest,name,3,0,1)<.0007)scorePass=0;
            }
            cellMeta[y][x]=prev;
        }
    }
    sanity=SanityMax()*.45f;volumeF=.8f;
    (void)ScoreSample(dest,"transition",2,0,0);
    (void)ScoreSample(dest,"room_only",1,0,1);
    (void)ScoreSample(dest,"hunter_near",1,3,1);
    (void)ScoreSample(dest,"transition",2,0,0);
    (void)ScoreSample(dest,"light_near",1,4,1);
    volumeF=0;
    sanity=SanityMax()*.05f;SaveGame();LoadSettings();ContinueRun();
    if(currentState!=STATE_PLAYING||sanity/SanityMax()>.08f)scorePass=0;
    volumeF=0;
    (void)ScoreSample(dest,"transition",1.7f,0,0);
    if(ScoreSample(dest,"resume05",2,0,1)<.001)scorePass=0;
    musicVolumeF=0;(void)ScoreSample(dest,"fadeout",3,0,0);
    if(ScoreSample(dest,"music_muted",1,0,1)>.00015)scorePass=0;
    if(ScoreSample(dest,"ui_over_muted_music",.6f,1,1)<.0005)scorePass=0;
    musicVolumeF=.8f;volumeF=0;currentState=STATE_PAUSED;
    (void)ScoreSample(dest,"transition",2,0,0);
    if(ScoreSample(dest,"paused",1,0,1)>.00015)scorePass=0;
    currentState=STATE_PLAYING;
    if(useFiles){
        MusicGameFrame(.1f,0,1);
        if(!MusicPrepareForCalibration())scorePass=0;
        else {if(ScoreSample(dest,"calibration_dry",2,0,1)<.001)scorePass=0;MusicEndCalibration();}
    }
    if(useFiles){
        /* A rejected/corrupt path previously stopped the active voice outright. */
        sanity=SanityMax();
        if(!MusicSetTrack(MUSIC_EXPLORE,"bad\"score.wav"))scorePass=0;
        (void)ScoreSample(dest,"transition",1.7f,0,0);
        if(ScoreSample(dest,"decoder_fallback",2,0,1)<.0007 || MusicPcmRequestedSlot()!=-1)scorePass=0;
        MusicLoadGameTracks();
    }
    currentState=STATE_MAIN_MENU;(void)ScoreSample(dest,"transition",2,0,0);
    if(ScoreSample(dest,"back_to_menu",2,0,1)<.001)scorePass=0;
    if(MusicCurrentScene()!=MUSIC_MENU || (useFiles && MusicPcmRequestedSlot()!=MUSIC_EXPLORE))scorePass=0;
    /* The same process can tear down and start again at a nonzero volume. */
    MusicShutdown();MusicInit();MusicLoadGameTracks();MusicSetMasterVolume(.8f);
    if(ScoreSample(dest,"director_reopened",2,0,1)<.001)scorePass=0;
    AudioOfflineEnd();MusicShutdown();fclose(scoreLog);return scorePass?0:84;
}
