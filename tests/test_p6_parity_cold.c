/* Real parity save/cold reader writer; fixture files supplied by the actual
 * station/combat test lane. Each process uses isolated copied profiles. */
#include "common.h"
#include "game.h"
#include "save.h"
#include "save_format.h"
#include "loop_api.h"
#include "station_combat_p6.h"
#include "airlock_effects_p6.h"
#include "state.h"
#include "wallet.h"
#include "tactical_256.h"
#include <stdio.h>
#include <string.h>
#define C(e) do{if(!(e)){fprintf(stderr,"FAIL %d %s state%d err%d\n",__LINE__,#e,g_saveState,g_saveError);return 1;}}while(0)
int __wrap_PlatFocused(void){return 1;}
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
static int readWire(const char *path,AirP6FlightWire *f,int *hasF,AirP6EffectWire *e,int *hasE){
    unsigned char *raw=malloc(SAVE_MAX_FILE_BYTES);if(!raw)return 0;
    long len=SaveBackendRead(path,raw,SAVE_MAX_FILE_BYTES);
    if(len<=(long)sizeof(SaveEnvelope)||SaveValidateStatus(raw,(size_t)len)!=1){free(raw);return 0;}
    const unsigned char *p=raw+sizeof(SaveEnvelope);int bytes=(int)(len-sizeof(SaveEnvelope)),sz;const void *body;
    *hasF=SaveContainerFind(p,bytes,SC_P6_FLIGHTS,&body,&sz);if(*hasF){if(sz!=sizeof *f){free(raw);return 0;}memcpy(f,body,sizeof *f);}
    *hasE=SaveContainerFind(p,bytes,SC_P6_STATION_EFFECTS,&body,&sz);if(*hasE){if(sz!=sizeof *e){free(raw);return 0;}memcpy(e,body,sizeof *e);}
    free(raw);return 1;
}
int main(int argc,char **argv){
    C(getenv("CANITY_DATA_DIR")&&argc>1);
    if(!strcmp(argv[1],"invalid")){
        C(argc==3);int expected=atoi(argv[2]);C(!LoadSettings() && !SaveHasPendingRun());
        C(g_saveState==2 && g_saveError==expected);SaveGame();C(g_saveState==2);
        printf("protected actual load + write refusal (%d)\n",expected);return 0;
    }
    if(!strcmp(argv[1],"external")){
        C(argc==3);int expected=atoi(argv[2]);C(LoadSettings());ContinueRun();C(runInProgress);
        unsigned char *bad=malloc(SAVE_MAX_FILE_BYTES);C(bad);
        FILE *file=fopen("external.sav","rb");C(file);size_t len=fread(bad,1,SAVE_MAX_FILE_BYTES,file);fclose(file);
        C(len>0&&SaveValidateStatus(bad,len)==expected);
        char path[MAX_PATH];SavePathForSlot(0,g_saveSlot,path,sizeof path);
        C(SaveBackendWrite(path,bad,len)==0);free(bad); /* model a different local restore while open */
        WalletAddRun(1);SaveGame();C(g_saveState==2&&g_saveError==expected);
        printf("live external protected restore refused (%d)\n",expected);return 0;
    }
    C(!strcmp(argv[1],"roundtrip")||!strcmp(argv[1],"legacy"));
    char path[MAX_PATH];SavePathForSlot(0,0,path,sizeof path);
    AirP6FlightWire flight={0},actualF={0},againF={0};AirP6EffectWire effect={0},actualE={0},againE={0};
    int hasF,hasE,nf,ne;
    C(readWire(path,&flight,&hasF,&effect,&hasE));
    C((hasF||hasE)==!strcmp(argv[1],"roundtrip"));
    C(LoadSettings());ContinueRun();C(runInProgress);
    C(!!AirP6FlightCapture(&actualF)==!!hasF&&!!AirP6EffectCapture(&actualE)==!!hasE);
    if(hasF)C(!memcmp(&flight,&actualF,sizeof flight));
    if(hasE){
        C(!memcmp(&effect,&actualE,sizeof effect));
        if(effect.phaseCast>0.f){
            C(Tact256PhaseCasting()&&fabsf(Tact256PhaseCastProgress()-(1.f-effect.phaseCast/.8f))<.002f);
            printf("cold canonical phase cast progress preserved %.3f s\n",effect.phaseCast);
        }
    }
    SaveGame();C(g_saveState==1);
    C(readWire(path,&againF,&nf,&againE,&ne)&&nf==hasF&&ne==hasE);
    if(hasF)C(!memcmp(&flight,&againF,sizeof flight));
    if(hasE)C(!memcmp(&effect,&againE,sizeof effect));
    printf("cold Continue -> actual local capture -> resave, flights=%d effects=%d byte-exact\n",hasF,hasE);return 0;
}
