/* Production Win32 platform/setting/save stack. Only the Win32 UI language
 * import is substituted; no system locale, keyboard or real profile is changed. */
#include "game.h"
#include "present_api.h"
#include "state.h"
#include "lang.h"
#include "save.h"
#include "plat.h"
#include <process.h>
#include <stddef.h>

static LANGID testLocale;
static LANGID WINAPI fixtureLocale(void){return testLocale;}
LANGID (WINAPI *__wrap___imp_GetUserDefaultUILanguage)(void)=fixtureLocale;
#define REQUIRE(x) do {if(!(x)){fprintf(stderr,"language fixture %d failed: %s\n",__LINE__,#x);return 1;}}while(0)

static int run_case(int step) {
    int row=-1;
    for(int i=0;i<SETTING_COUNT;i++)if(!strcmp(settings[i].name,"Language"))row=i;
    REQUIRE(row>=0 && settings[row].value==&g_langPreference && settings[row].count==3);
    const LANGID chinese[]={0x0404,0x0804,0x0c04,0x1004,0x1404,0x7c04};
    for(size_t i=0;i<sizeof chinese/sizeof *chinese;i++){testLocale=chinese[i];REQUIRE(PlatSystemLanguageZh());}
    testLocale=0x0411;REQUIRE(!PlatSystemLanguageZh());
    testLocale=0x0409;REQUIRE(!PlatSystemLanguageZh());
    currentState=STATE_MAIN_MENU;
    /* 0: clean Chinese first boot; 1: Auto follows English on next launch;
     * 2: forced Chinese on Japanese Windows; 3: forced English on Chinese
     * Windows; 4: Auto follows unsupported -> EN, not the last choice. */
    const LANGID locales[]={0x0404,0x0409,0x0411,0x0804,0x0411,0x0804,0x0409};
    const int prefs[]={2,2,1,0,2,0,1};
    const int renders[]={1,0,1,0,0,0,1};
    testLocale=locales[step];
    if(step>=5) {
        /* Exact legacy v46 blob prefix, before v47 candidate/economy data. */
        static SaveBlob legacy;
        char path[MAX_PATH];
        SavePathForSlot(0,0,path,sizeof path);
        legacy.magic=SAVE_MAGIC;legacy.version=46;legacy.lang=prefs[step];
        legacy.bankGoldSave=42;
        FILE *f=fopen(path,"wb");REQUIRE(f);
        size_t n=offsetof(SaveBlob,migratedFromV47);
        REQUIRE(fwrite(&legacy,1,n,f)==n && fclose(f)==0);
    }
    LoadSettings();
    REQUIRE(!g_saveError && g_langPreference==prefs[step] && g_lang==renders[step]);
    if(step>=5){REQUIRE(SaveTestBlob()->migratedFromV47==46 && SaveTestBlob()->bankGoldSave==42);return 0;}
    if(step==0) {
        REQUIRE(!strcmp(Transl(settings[row].options[LANG_PREF_AUTO]),"系统语言"));
        SaveGame(); /* ordinary progress save must not freeze the resolved language */
    } else if(step<4) {
        const int next[]={2,1,0,2};
        ApplySetting(row,next[step]);
        REQUIRE(g_langPreference==next[step] && g_lang==(step==2 ? LANG_EN : LANG_ZH));
    } else return 0;
    REQUIRE(g_saveState==1 && SaveTestBlob()->lang==g_langPreference);
    return 0;
}
int main(int argc,char**argv) {
    if(argc==3 && !strcmp(argv[1],"child")){
        int stage=atoi(argv[2]);REQUIRE(stage>=0 && stage<7);return run_case(stage);
    }
    const char* root=getenv("CANITY_DATA_DIR");
    REQUIRE(root && *root); char base[MAX_PATH],sub[MAX_PATH],exe[MAX_PATH];
    REQUIRE(snprintf(base,sizeof base,"%s",root)<(int)sizeof base);
    REQUIRE(GetModuleFileNameA(NULL,exe,MAX_PATH)>0);
    REQUIRE(_putenv_s("CANITY_DATA_DIR_AUTO","0")==0);
    for(int i=0;i<7;i++) {
        if(i==0 || i>=5) {
            REQUIRE(snprintf(sub,sizeof sub,"%s/lang-%lu-%d",base,(unsigned long)GetCurrentProcessId(),i)<(int)sizeof sub);
            REQUIRE(CreateDirectoryA(sub,NULL) && _putenv_s("CANITY_DATA_DIR",sub)==0);
        }
        char s[2]={(char)('0'+i),0};
        REQUIRE(_spawnl(_P_WAIT,exe,"language-test","child",s,(char*)NULL)==0);
    }
    puts("System language preference: 7/7 isolated cold starts passed");
    return 0;
}
