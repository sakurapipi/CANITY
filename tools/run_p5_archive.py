"""Cold-process migration using synthetic P4 saves, never a player's save.
Both checkouts must first complete their independently logged native build.
On failure preserve the initial copied bytes and per-case output for triage."""
from pathlib import Path
import argparse, hashlib,json,os,shutil,subprocess,sys
from build_sources import game_sources
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--old',type=Path,required=True);p.add_argument('--new',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--gcc',required=True);p.add_argument('--source-only',action='store_true');p.add_argument('--native-p5',action='store_true');p.add_argument('--frozen',type=Path,help='reuse P4 archive originals verified by their saved SHA-256s');a=p.parse_args()
a.out=a.out.resolve()
if a.out.exists():raise SystemExit('fresh output path required')
a.out.mkdir(parents=True);gcc=Path(a.gcc).resolve()
env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
def build(tree,label):
    tree=tree.resolve();cache=tree/'work/codex-build';objs=[cache/(f.relative_to(tree).as_posix().replace('/','_')+'.o') for f in game_sources(tree)]
    res=tree/'res/canity_res.o'
    if not all(x.is_file() and x.stat().st_size for x in [*objs,res]):raise SystemExit('First build both native checkouts completely: '+str(tree))
    rsp=a.out/(label+'.rsp');rsp.write_text('\n'.join('"'+x.as_posix()+'"' for x in objs),encoding='utf-8')
    exe=a.out/(label+'.exe')
    subprocess.run([gcc,'-std=c99','-Wall','-Wextra','-Werror','-Iinclude',ROOT/('tests/test_p5_cold_features.c' if a.native_p5 else 'tests/test_p5_cold_archive.c'),'@'+str(rsp),res,'-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatFocused','-lwinmm','-luser32','-lgdi32','-o',exe],cwd=tree,env=env,check=True)
    return exe
def run(exe,stage,n,folder):
    e=dict(env,CANITY_DATA_DIR=str(folder),CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='0',APPDATA=str(folder),LOCALAPPDATA=str(folder),TMP=str(folder),TEMP=str(folder),CANITY_AUDIO='off')
    r=subprocess.run([exe,stage,str(n)],cwd=folder,env=e,capture_output=True,timeout=45)
    return {'exit':r.returncode,'log':(r.stdout+r.stderr).decode('utf8','replace').strip()}
def digest(b):return hashlib.sha256(b).hexdigest()
old=None if a.frozen or a.native_p5 else build(a.old,'p4');new=None if a.source_only else build(a.new,'p5')
if a.native_p5:old=new
frozen=json.loads((a.frozen/'archive-report.json').read_text(encoding='utf8'))['rows'] if a.frozen else None
results=[]
descriptions=['hiding','F3 upper','F8 top','F2 feeder','F5 gate unlocked','F6 contract dark','F1 used shelf & inspection present','airlock charged','growth relic','endless F15']
if a.native_p5:descriptions=['accepted risk principal','pawn paid','skill refunded','metabolism enabled','scheduled chain','partially unclaimed battery','spent shortcut','wheel grouped settings and slow budget']
for i,desc in enumerate(descriptions):
    d=a.out/('p5-save-proof-old-%02d'%i);d.mkdir();row={'case':i,'description':desc,'cold':[]}
    if a.frozen:
        src=a.frozen/d.name/'canity0.sav';assert digest(src.read_bytes())==frozen[i]['original_sha256'];shutil.copyfile(src,d/'canity0.sav');row['write']={'exit':0,'prior_sha256':frozen[i]['original_sha256']}
    else:row['write']=run(old,'write',i,d)
    f=d/'canity0.sav'
    if not row['write']['exit'] and f.exists():
        b=f.read_bytes();row['original_sha256']=digest(b)
        clone=a.out/('p5-save-proof-copy-%02d'%i);clone.mkdir();shutil.copyfile(f,clone/f.name)
        for n in range(3):
            stage='read-legacy' if a.native_p5 and a.frozen else 'read'
            r=run(new or old,stage,i,clone);row['cold'].append(r)
            if r['exit']:break
        row['unchanged_original']=f.read_bytes()==b
    row['pass']=len(row['cold'])==3 and all(r['exit']==0 for r in row['cold']) and row.get('unchanged_original',False)
    print(i,desc,row['pass'],row['write'],row['cold'][-1:] if not row['pass'] else '',flush=True);results.append(row)
(a.out/'archive-report.json').write_text(json.dumps({'p4_to_p4_only':a.source_only,'p5_new_states':a.native_p5,'rows':results,'passed':sum(r['pass'] for r in results)},indent=2),encoding='utf-8')
sys.exit(0 if all(r['pass'] for r in results) else 1)
