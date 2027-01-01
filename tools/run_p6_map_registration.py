"""Local, isolated snapshots of the four separately preregistered P6 seed sets.
No assertion that different groups are unique, that a floor was naturally
traversed, or that all starter angles themselves represent hub departure."""
import argparse,csv,hashlib,json,os,subprocess,sys,tempfile
from pathlib import Path
from build_sources import game_sources
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--tree',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--gcc',type=Path,required=True);p.add_argument('--smoke',action='store_true');a=p.parse_args()
t=a.tree.resolve();gcc=a.gcc.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
objects=[t/'work/codex-build'/(f.relative_to(t).as_posix().replace('/','_')+'.o') for f in game_sources(t)]
rsp=out/'objects.rsp';rsp.write_text('\n'.join('"'+f.as_posix()+'"' for f in objects))
exe=out/'map-matrix.exe'
subprocess.run([gcc,'-O2','-std=c99','-Iinclude','-Itests',str(root/'tests/test_p6_map_registration.c'),'@'+str(rsp),t/'res/canity_res.o','-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatFocused','-lgdi32','-luser32','-lwinmm','-o',exe],cwd=t,env=env,check=True)
reports=[]
for idx,(name,limit) in enumerate([('emergence',25),('economy',25),('architecture',30),('p5-facilities',100)]):
    if a.smoke:limit=1
    profile=Path(tempfile.mkdtemp(prefix='isolated-'+name+'-',dir=out))
    e=dict(env,CANITY_DATA_DIR=str(profile),APPDATA=str(profile),LOCALAPPDATA=str(profile),USERPROFILE=str(profile),CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='0',CANITY_AUDIO='off')
    result=subprocess.run([exe,str(idx),str(limit)],cwd=profile,env=e,capture_output=True,timeout=1200)
    (out/(name+'.log')).write_bytes(result.stderr)
    lines=result.stdout.decode('utf8','replace').splitlines()
    dest=out/(name+'.csv');dest.write_text('\n'.join(x for x in lines if x.startswith(('group,',f'{idx},')))+'\n')
    rows=list(csv.DictReader(dest.open()))
    keys={(int(x['sample']),int(x['floor'])) for x in rows}
    ok=result.returncode==0 and keys=={(s,f) for s in range(limit) for f in range(1,9)} and len(rows)==limit*8
    reports.append(dict(group=name,sampled_rows=len(rows),requested_rows=limit*8,pass_collection=ok,exit=result.returncode,actual_seed_count=len({x['actual_room_seed'] for x in rows}),raw_sha256=hashlib.sha256(dest.read_bytes()).hexdigest()))
    print(reports[-1],flush=True)
(out/'report.json').write_text(json.dumps(dict(tree=str(t),git=subprocess.check_output(['git','rev-parse','HEAD'],cwd=t,text=True).strip(),scope='structural floor-generation instrumentation, not natural play',groups=reports),indent=2))
sys.exit(not all(r['pass_collection'] for r in reports))
