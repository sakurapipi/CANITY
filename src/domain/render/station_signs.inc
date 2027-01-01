/* Console face masks. Shared by the mesh and the portable raycaster.
 * All lettering is in cabin coordinates, clipped and projected with the walls. */
#include "ui_theme.h"
enum { SIGN_W=176, SIGN_H=80 };
#define SIGN_CENTER_Z .874f
#define SIGN_HEIGHT .274f
static unsigned char cabinSign[ST_FACES+1][SIGN_H][SIGN_W];
static int stationBankFill;
#ifndef CANITY_WEB
/* Horizontal runs with identical endpoints on consecutive lines form one
 * rectangle. No allocation and no glyph scans while the face is unchanged. */
typedef struct {unsigned char x,y,end,bottom,tone;} StationRun;
static StationRun panelRuns[ST_FACES+1][SIGN_W*SIGN_H];
static int panelCount[ST_FACES+1];
static void compileFace(int id){
    int previous[SIGN_W]={0},n=0;
    for(int r=0;r<SIGN_H;r++){
        for(int x=0;x<SIGN_W;){
            int start=x,tone=cabinSign[id][r][x++];
            if(!tone)continue;
            while(x<SIGN_W && cabinSign[id][r][x]==tone)x++;
            int k=previous[start]-1;
            StationRun *p=k>=0?&panelRuns[id][k]:NULL;
            if(p && p->bottom==r && p->end==x && p->tone==tone)p->bottom++;
            else{
                panelRuns[id][n]=(StationRun){start,r,x,r+1,tone};
                previous[start]=++n;
            }
        }
    }
    panelCount[id]=n;
}
#endif
static const unsigned cabinInk[ST_FACES+1]={0x89d6ff,0x83f2ba,0xe1bd84,0x8bf0bf,0xffd17a,0xf0c47b};
static void signLine(int id,int y,const char *text,int tone){
    y*=2;
    int w=0;
    for(const char *p=text;*p;)w+=CjkDecodeOne(&p)<128?16:24;
    int x=(SIGN_W-w)/2;
    while(*text){
        unsigned cp=CjkDecodeOne(&text);int n=cp<128?16:24;
        const unsigned long long *rows=cp>=128?CjkRows(cp,2):NULL;
        for(int j=0;j<24;j++){
            unsigned mask=rows?(unsigned)rows[j]:0;
            if(cp<128){
                unsigned src=StationGlyphRow(cp,j/2);
                for(int bit=0;bit<8;bit++)if(src&(1u<<bit))mask|=3u<<(bit*2);
            }
            for(int k=0;k<n;k++)if((unsigned)(x+k)<SIGN_W&&(mask&(1u<<(n-1-k))))cabinSign[id][y+j][x+k]=(unsigned char)tone;
        }
        x+=n;
    }
}
static void prepareForecast7(void){
    static int lastFloor=-1,lastType=-1,lastLang=-1,lastMode=-1;
    int type=StationIntel7(currentLevel+1);
    if(lastFloor==currentLevel && lastType==type && lastLang==(int)g_lang && lastMode==isEndlessRun)return;
    lastFloor=currentLevel;lastType=type;lastLang=(int)g_lang;lastMode=isEndlessRun;
    char fact[48],tip[48];
    StationForecast7(fact,sizeof fact,tip,sizeof tip);
    memset(cabinSign[ST_FACES],0,sizeof cabinSign[ST_FACES]);
    signLine(ST_FACES,4,fact,1);
    signLine(ST_FACES,21,tip,2);
#ifndef CANITY_WEB
    compileFace(ST_FACES);
    ++volumeCost.signUpdates;
#endif
}
static void prepareCabinSigns(void){
    static int initialized,language,keysLast[ST_FACES],lastInteract;
    int values[ST_FACES]={g_bindings[ACT_INTERACT],g_bindings[ACT_INTERACT],g_bindings[ACT_INTERACT],
        air.phase==AIR_READY || air.phase==AIR_PRESSURE,
        airServices&AIR_BANKED?-1:CounterBankNet()};
    stationBankFill=(int)((SIGN_W-6)*CounterBankProgress()+.5f);
    const char *names[]={Tr("WORKBENCH","改造"),Tr("HIDE","藏身"),Tr("RESONATOR","共振台"),
                         Tr("AUTO","自动恢复"),Tr("BANK","存款保险柜")};
    for(int i=0;i<ST_FACES;i++){
        int value=values[i];
        if(initialized && language==(int)g_lang && keysLast[i]==value &&
           (i!=ST_REST || lastInteract==g_bindings[ACT_INTERACT]))continue;
        keysLast[i]=value;
        memset(cabinSign[i],0,sizeof cabinSign[i]);
        signLine(i,4,names[i],1);
        char msg[64];
        if(i==ST_RECOVER){
            snprintf(msg,sizeof msg,"%s",value?Tr("+10/s","+10/秒"):Tr("SEAL","封舱"));
        }else if(i==ST_VAULT){
            if(value<0)snprintf(msg,sizeof msg,"%s",Tr("SAVED","已存入"));
            else if(value>0)snprintf(msg,sizeof msg,"+%dG",value);
            else snprintf(msg,sizeof msg,"%s",Tr("NO FUNDS","余额不足"));
        }else snprintf(msg,sizeof msg,"%s",VkName(value));
        signLine(i,21,msg,2);
#ifndef CANITY_WEB
        ++volumeCost.signUpdates;
        compileFace(i);
#endif
    }
    initialized=1;language=(int)g_lang;lastInteract=g_bindings[ACT_INTERACT];
}
static unsigned signColor(int id,int tone){
    return tone==1?cabinInk[id]:tone==2?0xf6edd5:tone==3?0x435050:0x101b20;
}
