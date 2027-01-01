"""Run §10.2 25x8 directed economy against exact P5/P6 production caches.

One isolated process per registered 8-floor sequence and arm. Both source and
header hashes are checked at link time. After linking no shared build object is
used while the tests run. Test profiles are disposable. Raw rows are streamed
by cohort; the final summary matches box identities AND action outcomes.
"""
import argparse,concurrent.futures,csv,hashlib,json,os,subprocess,sys,tempfile
from pathlib import Path
from build_sources import game_sources
from build_cache import file_digest,include_digest
ap=argparse.ArgumentParser();ap.add_argument('--old',type=Path,required=True);ap.add_argument('--new',type=Path,required=True);ap.add_argument('--out',type=Path,required=True);ap.add_argument('--jobs',type=int,default=3);ap.add_argument('--samples',type=int,default=25);a=ap.parse_args()
source=Path(__file__).resolve().parents[1]/'tests/test_p6_economy_actions.c';out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
arms={}
for label,root in [('p5',a.old.resolve()),('p6',a.new.resolve())]:
 cache=root/'work/codex-build';info=json.loads((cache/'compile-profile.json').read_text('utf8'));cfg=info['configuration'];gcc=Path(cfg['compiler']['path'])
 if include_digest(root)!=cfg['includes']:raise SystemExit(label+' headers do not match exact cache')
 objects=[]
 for p in game_sources(root):
  key=p.relative_to(root).as_posix();o=cache/(key.replace('/','_')+'.o')
  if not o.is_file() or file_digest(p)!=info['sources'].get(key):raise SystemExit(label+' source does not match cache: '+key)
  objects.append(o)
 rsp=out/(label+'.rsp');rsp.write_text('\n'.join('"'+str(p).replace(chr(92),'/')+'"' for p in objects))
 env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
 exe=out/(label+'.exe');subprocess.run([gcc,*cfg['flags'],'-Itests',*(['-DECON_P6=1'] if label=='p6' else []),source,'@'+str(rsp),root/'res/canity_res.o','-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos','-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,env=env,check=True)
 sha=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip();arms[label]=(exe,env,sha)
 print(label,sha,flush=True)
def run(pair):
 label,s=pair;exe,env,sha=arms[label];home=Path(tempfile.mkdtemp(prefix=label+'-'+str(s)+'-',dir=out));e=dict(env,CANITY_DATA_DIR=str(home),CANITY_DATA_DIR_AUTO='0',APPDATA=str(home),LOCALAPPDATA=str(home),CANITY_PLAN20_PROFILE='1',CANITY_AUDIO='off',CANITY_DEPTH_MODE='cpu')
 r=subprocess.run([exe,str(s)],cwd=home,env=e,capture_output=True,timeout=240)
 log=r.stdout.decode('utf8','replace').replace(chr(13),'');(out/f'{label}-{s:02}.log').write_text(log+r.stderr.decode('utf8','replace'),encoding='utf8')
 lines=list(csv.reader(log.splitlines()));rows=[row for row in lines if row and row[0] in ('FLOOR','BOX','FIX','NOFIX')]
 print(label,s,'exit',r.returncode,'floors',sum(x[0]=='FLOOR' for x in rows),'boxes',sum(x[0]=='BOX' for x in rows),flush=True)
 return label,s,r.returncode,rows
pairs=[(label,s) for s in range(a.samples) for label in ('p6','p5')]
with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
 results=list(pool.map(run,pairs))
for label in arms:
 with (out/(label+'-raw.csv')).open('w',newline='',encoding='utf8') as fp:
  cw=csv.writer(fp)
  for l,s,c,rows in results:
   if l==label:cw.writerows(rows)
def rows(label,kind):
 return [x[1:] for l,s,c,group in results if l==label for x in group if x[0]==kind]
summary={}
for label in arms:
 floors=rows(label,'FLOOR');boxes=rows(label,'BOX');fixtures=rows(label,'FIX')
 summary[label]={'sha':arms[label][2],'floors':len(floors),'attempted':sum(int(r[9]) for r in floors),'opened':sum(int(r[10]) for r in floors),
  'boxDuplicates':sum(int(r[12]) for r in floors),'ordinaryGold':sum(int(r[11]) for r in floors),'floorGold':sum(int(r[14]) for r in floors),
  'floorDuplicateGold':sum(int(r[15]) for r in floors),'restSuccess':sum(int(r[16])==1 for r in floors),'restGain':sum(float(r[17]) for r in floors),
  'restCost':sum(int(r[18]) for r in floors),'restDupes':sum(int(r[19]) for r in floors),'buySuccess':sum(int(r[20])==1 for r in floors),
  'buyCost':sum(int(r[21]) for r in floors),'buyDuplicateCost':sum(int(r[23]) for r in floors),'fixtureActions':len(fixtures),'fixtureDupes':sum(int(r[16]) for r in fixtures),
  'processErrors':[s for l,s,c,g in results if l==label and c]}
# Key exact setup, adopted seed, physical crate coordinate/content; both actual opens.
def key(r):return tuple(r[j] for j in (0,1,2,4,5,6))
p5={key(r):r for r in rows('p5','BOX') if r[7]=='1'}
pairs=[(p5[key(r)],r) for r in rows('p6','BOX') if r[7]=='1' and key(r) in p5]
summary['matchedBoxes']={'count':len(pairs),'sameCredit':sum(x[8]==y[8] for x,y in pairs),'oldGold':sum(int(x[8]) for x,y in pairs),'newGold':sum(int(y[8]) for x,y in pairs)}
(out/'summary.json').write_text(json.dumps(summary,indent=2),encoding='utf8');print(json.dumps(summary),flush=True)
raise SystemExit(any(v['processErrors'] for k,v in summary.items() if k in arms))
