"""Trace strings actually passed to the native glyph rasterizer under controlled UI states.
The observation-only hook in a temporary text-module copy does not modify a production file.
Supply --objects <earlier built checkout> to run a precisely versioned baseline.
"""
import argparse,json,os,re,shutil,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[2];sys.path.insert(0,str(R/'tools'))
from build_sources import game_sources
def main():
 p=argparse.ArgumentParser();p.add_argument('out',type=Path);p.add_argument('--objects',type=Path,default=R);p.add_argument('--strict',action='store_true');p.add_argument('--res-index',type=int,choices=range(7),default=2);a=p.parse_args()
 b=a.objects.resolve();out=a.out.resolve();out.mkdir(exist_ok=False,parents=True)
 cfg=json.loads((b/'work/codex-build/compile-profile.json').read_text(encoding='utf8'))['configuration']
 gcc=os.getenv('CANITY_GCC') or cfg['compiler']['path'];env=dict(os.environ);env['PATH']=str(Path(gcc).parent)+os.pathsep+env['PATH']
 c=(b/'src/domain/ui/ui_text.c').read_text(encoding='utf-8-sig')
 marker='static void DrawUiTextInk(int px,int py,const char *t,unsigned color,int s,unsigned opacity,int context) {'
 assert c.count(marker)==1
 c=c.replace(marker,'extern int QaCullLabel(const char*);\nextern void QaEmitRasterLabel(const char*,int,int);\n'+marker+'\n if (context && t) QaEmitRasterLabel(t,px,py);\n if(QaCullLabel(t))return;')
 textsrc=out/'ui_text_with_probe.c';textsrc.write_text(c,encoding='utf8')
 c=(b/'tests/test_facility_panels_native.c').read_text(encoding='utf-8-sig')
 c=c.replace('static uint64_t paint(','''static const char *qaPage=0,*qaOmit=0;
static const char *const qaTokens[]={"ENERGY","RESONANCE","THREAT","[None]","PAGE"};
static int qaFound[5];int QaCullLabel(const char *t){return t&&qaOmit&&strstr(t,qaOmit)!=NULL;}
void QaEmitRasterLabel(const char *t,int x,int y){if(qaPage&&t[0]&&x>=-100&&y>=0&&x<renderW&&y<renderH){for(int i=0;i<5;i++)if(strstr(t,qaTokens[i]))qaFound[i]=1;printf("TEXT\\t%s\\t%s\\n",qaPage,t);}}
static uint64_t paint(''').replace('    draw();','    qaPage=name;UiLayoutBegin();draw();qaPage=0;')
 c=c.replace('qaPage=name;UiLayoutBegin();draw();qaPage=0;', """memset(qaFound,0,sizeof qaFound);qaPage=name;UiLayoutBegin();draw();qaPage=0;
    if(g_lang==LANG_ZH)for(int j=0;j<5;j++)if(qaFound[j]){
        unsigned *original=malloc(n*sizeof *original),*control=malloc(n*sizeof *control);if(!original||!control)exit(4);memcpy(original,pixels,n*sizeof *original);
        for(size_t z=0;z<n;z++){pixels[z]=0x111B21;}UiLayoutBegin();draw();memcpy(control,pixels,n*sizeof *control);
        for(size_t z=0;z<n;z++){pixels[z]=0x111B21;}qaOmit=qaTokens[j];UiLayoutBegin();draw();qaOmit=0;
        size_t stable=0,visible=0;for(size_t z=0;z<n;z++){stable+=original[z]!=control[z];visible+=control[z]!=pixels[z];}
        printf("VISIBLE\\t%s\\t%s\\t%zu\\t%zu\\n",name,qaTokens[j],stable,visible);memcpy(pixels,original,n*sizeof *original);free(original);free(control);}""")
 c=c.replace('currentState=STATE_PLAYING;paint("calibration",', '''currentState=STATE_SETTINGS;for(int pg=0;pg<=7;pg++){char tag[32];settingsPage=pg;settingsSelection=0;snprintf(tag,sizeof(tag),"settings-%d",pg);paint(tag,UiDrawMenuPages,1);}
    currentState=STATE_WEAPON_PICK;paint("weapon-pick",UiDrawMenuPages,0);
    currentState=STATE_GAMEOVER;paint("gameover",UiDrawMenuPages,0);
    currentState=STATE_PLAYING;paint("live-hud",DrawHUD,1);paint("calibration",''')
 c=c.replace('#include "common.h"', '#include "common.h"\n#include "tutorial.h"\nextern void DrawTutorialPanel(void);\n')
 c=c.replace('CHECK(!g_hwnd);ShutdownWorkers();', """currentState=STATE_BESTIARY;UiArchiveOpen();
    for(int tab=0;tab<3;tab++){UiArchiveSetTab(tab);for(int j=0;j<UiArchiveEntryCount();j++){char tag[48];snprintf(tag,sizeof tag,"archive-tab%d-row%d",tab,j);UiArchiveSelect(j);paint(tag,UiDrawMenuPages,j==1);}}
    currentState=STATE_HUB;hubPage=1;paint("hub-skill-tree",UiDrawMenuPages,1);
    currentState=STATE_HELP;HelpBookOpen();for(int book=0;book<5;book++){char tag[24];HelpBookKey(49+book);snprintf(tag,sizeof tag,"help-tab-%d",book+1);paint(tag,UiDrawMenuPages,1);}
    currentState=STATE_SETTINGS;for(int pg=0;pg<=7;pg++){settingsPage=pg;settingsSelection=0;settingsPopupOpen=1;char tag[40];snprintf(tag,sizeof tag,"settings-popup-%d",pg);paint(tag,UiDrawMenuPages,pg==1);settingsPopupOpen=0;}
    currentState=STATE_PLAYING;isMapOpen=1;mapFullScreen=1;paint("full-map",RenderMap,1);isMapOpen=0;
    LoopQueueStart(START_GUIDE,0);StartGame();CHECK(trainingMode);
    for(int z=0;z<20;z++){char tag[40];snprintf(tag,sizeof tag,"training-step-%d",z+1);tutorialStep=z;paint(tag,DrawTutorialPanel,z==0||z==19);}
    CHECK(!g_hwnd);ShutdownWorkers();""")
 c=c.replace('#include "tutorial.h"', '#include "tutorial.h"\n#include "achievements.h"\n#include "tactical_tools.h"\n#include "room_theme.h"')
 c=c.replace('currentState=STATE_BESTIARY;UiArchiveOpen();',"""currentState=STATE_ACHIEVEMENTS;achFilter=5;InitAchievements();
    for(int j=0;j<AchVisibleCount();j++){char tag[48];achSelection=j;snprintf(tag,sizeof tag,"achievement-%d",j);paint(tag,UiDrawMenuPages,j==8);}
    currentState=STATE_SKILL_PICK;paint("skill-pick",UiDrawMenuPages,1);
    currentState=STATE_PLAYING;CHECK(TacticalInputKey('J',0)&&TacticalPanelOpen());paint("tactical-inventory",TacticalDrawPanel,1);TacticalInputKey(VK_ESCAPE,0);
    for(int k=0;k<7;k++)for(int v=0;v<2;v++){char tag[52];currentLevel=k+1;
        int found=0;for(int seed=1;seed<300&&!found;seed++){rng_world_seed(seed);RunRngSeed(seed);srand(seed);GenerateLevel();found=roomTheme.active&&roomTheme.theme==k&&roomTheme.variant==v;}
        CHECK(found);roomTheme.inside=1;roomTheme.guideExpanded=1;snprintf(tag,sizeof tag,"live-room-%d-%d",k,v);paint(tag,UiDrawRoomHint,k==5);
    }
    currentState=STATE_BESTIARY;UiArchiveOpen();""")
 c=c.replace('i<80;i++){Render3D();','i<300;i++){Render3D();')
 c=c.replace('#include "tutorial.h"', '#include "tutorial.h"\n#include "save.h"\n#include "help_book.h"')
 c=c.replace('g_lang=lang;', 'int option=-1;for(int i=0;i<SETTING_COUNT;i++)if(settings[i].value==&g_langPreference)option=i;CHECK(option>=0);ApplySetting(option,lang==LANG_ZH?LANG_EN:LANG_ZH);CHECK(g_lang!=lang);ApplySetting(option,lang);CHECK(g_lang==lang);')
 c=c.replace('LoopQueueStart(START_NORMAL,0);StartGame();', '''if(getenv("CANITY_TRACE_REOPEN")){
        CHECK(LoadSettings()&&SaveHasPendingRun()&&g_lang==lang&&g_langPreference==lang);
        currentState=STATE_MAIN_MENU;paint("continued-entry",UiDrawMenuPages,1);ContinueRun();
        CHECK(currentState==STATE_PLAYING&&runInProgress&&g_lang==lang);for(int n=0;n<300;n++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(8);}
        CHECK(!gpu||UiFieldCombine());paint("continued-hud",DrawHUD,1);downup(VK_ESCAPE);paint("continued-pause",UiDrawMenuPages,1);ShutdownWorkers();return 0;}
    LoopQueueStart(START_NORMAL,0);StartGame();''',1)
 c=c.replace('CHECK(!g_hwnd);ShutdownWorkers();','LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);CHECK(runInProgress && !trainingMode);SaveGame();CHECK(SaveHasPendingRun());CHECK(!g_hwnd);ShutdownWorkers();')
 source=out/'panels_with_probe.c';source.write_text(c,encoding='utf8')
 objs=[b/'work/codex-build'/(s.relative_to(b).as_posix().replace('/','_')+'.o') for s in game_sources(b) if s!=b/'src/domain/ui/ui_text.c']
 exe=out/'probe.exe';cmd=[gcc,'-I'+str(b/'include'),'-std=c99','-O2','-Wall','-Wextra','-Werror',source,textsrc,*objs,b/'res/canity_res.o','-Wl,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatShowCursor','-lgdi32','-luser32','-lwinmm','-o',exe]
 rr=subprocess.run(cmd,cwd=b,env=env,capture_output=True);(out/'compiler.log').write_bytes(rr.stderr+rr.stdout);rr.check_returncode()
 runs={};allissues=[];visibility={}
 for gpu in [0,1]:
  for lng in [0,1]:
   k=f'{"zh" if lng else "en"}-{"gpu" if gpu else "cpu"}';d=out/k;d.mkdir();prof=d/'facility-panels-isolated';prof.mkdir()
   e=dict(env,CANITY_DATA_DIR=str(prof),CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='0',CANITY_DEPTH_MODE='combine' if gpu else 'cpu',CANITY_DEPTH_LOCAL='1',LOCALAPPDATA=str(prof),APPDATA=str(prof),CANITY_PANEL_DUMP='1',CANITY_GPU_WALL_TEST_LOG='1')
   for attempt in range(3):
    rr=subprocess.run([exe,str(gpu),str(lng),str(a.res_index)],cwd=d,env=e,capture_output=True,timeout=210);(d/f'run-{attempt+1}.log').write_bytes(rr.stdout+rr.stderr)
    if not rr.returncode or not gpu or b'UiFieldCombine()==gpu' not in rr.stderr:break
   (d/'run.log').write_bytes(rr.stdout+rr.stderr);rr.check_returncode()
   re_env=dict(e,CANITY_TRACE_REOPEN='1')
   for attempt in range(3):
    re_run=subprocess.run([exe,str(gpu),str(lng),str(a.res_index)],cwd=d,env=re_env,capture_output=True,timeout=120);(d/f'reopen-{attempt+1}.log').write_bytes(re_run.stdout+re_run.stderr)
    if not re_run.returncode or not gpu or b'UiFieldCombine()' not in re_run.stderr:break
   re_run.check_returncode()
   pages={};visibility[k]=[]
   for l in (rr.stdout+re_run.stdout).decode('utf8','replace').splitlines():
    if l.startswith('VISIBLE\t'):
     _,pg,token,drift,diff=l.split('\t');visibility[k].append(dict(page=pg,token=token,redraw_drift=int(drift),final_pixels_changed=int(diff)))
    if l.startswith('TEXT\t'):
     _,group,t=l.split('\t',2);pages.setdefault(group,set()).add(t)
   runs[k]={pg:sorted(v) for pg,v in pages.items()}
   for pg,ss in runs[k].items():
    for s in ss:
     if lng and re.search(r'(?<![A-Za-z])[A-Za-z]{3,}(?![A-Za-z])',s):allissues.append((k,pg,s))
     if not lng and re.search(r'[\u3400-\u9fff]',s):allissues.append((k,pg,s))
 report=dict(resolution_index=a.res_index,commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=b,text=True).strip(),runs=runs,review_candidates=allissues,pixel_suppression_proofs=visibility)
 (out/'labels.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
 print('Rendered routes:',{k:len(v) for k,v in runs.items()},'mixed-language candidates',len(allissues),flush=True)
 if a.strict:
  # Acronyms, keycaps, titles and language self-names are not wrong-language text.
  # Explicit user-visible keys, renderer/backend acronyms, official release name
  # and the enabled-language endonym. Do not classify English UI nouns as keys.
  accepted={'CANITY','FINAL','CPU','GPU','STEAM','WASD','QWER','TAB','ESC','SHIFT','ALT','CTRL','SPACE','ENTER','HOME','LEFT','RIGHT','DOWN','UP','RMB','LMB','III','FPS','VSYNC','ENGLISH','COMBINE','HUD','MCI','BPM','USB','DXGI','DPI'}
  def suspect(k,t):
   if k.startswith('en'):
    return bool(re.search(r'[\u3400-\u9fff]',t)) and t not in ('\u4e2d\u6587','English / \u4e2d\u6587')
   return any(w.upper() not in accepted for w in re.findall(r'[A-Za-z]{3,}',t))
  bad=[(k,pg,t) for k,pg,t in allissues if suspect(k,t)]
  (out/'unresolved.json').write_text(json.dumps(bad,ensure_ascii=False,indent=2),encoding='utf8')
  if bad:raise SystemExit(f'{len(bad)} raster strings require language review. No automatic deletion.')
  required={'weapon-pick':('\u80fd\u91cf','ENERGY'),'tactical-inventory':('[\u672a\u7ed1\u5b9a]','[None]'),'archive-tab2-row9':('\u9ec4\u91d1\u56de\u54cd','GOLD RESONANCE'),'achievement-21':('\u5355\u5c40\u5a01\u80c1\u503c\u8fbe\u5230 18','Reach THREAT 18 in one run')}
  for route,pages in runs.items():
   for page,both in required.items():
    wanted=both[0 if route.startswith('zh') else 1]
    if not any(wanted.casefold() in line.casefold() for line in pages.get(page,[])):
     raise SystemExit(f'Missing positive localized label on {route}, {page}: {wanted!r}')
   if not all('help-tab-'+str(n) in pages for n in range(1,6)) or not all('continued-'+n in pages for n in ['entry','hud','pause']):
    raise SystemExit('Missing genuine help or cross-process continuation view: '+route)

if __name__=='__main__':main()
