"""Compare the same 28 fresh native level generations, collision samples and monster-traversable grids.
Run with --objects path-to-clean-reference-repo first, then with candidate --expected first/oracle.json.
No foreground/no real player settings. Needs GCC and the normal work/codex-build object directory.
"""
import argparse, json, os, shutil, subprocess, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(ROOT/'tools'))
from build_sources import game_sources
def main():
    q=argparse.ArgumentParser(description=__doc__);q.add_argument('out',type=Path);q.add_argument('--objects',type=Path,default=ROOT);q.add_argument('--expected',type=Path);a=q.parse_args()
    objroot=a.objects.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
    profile=json.loads((objroot/'work/codex-build/compile-profile.json').read_text(encoding='utf8'))
    gcc=os.environ.get('CANITY_GCC') or shutil.which('gcc') or profile['configuration']['compiler']['path']
    exe=out/'layout-probe.exe';sources=game_sources(objroot)
    objs=[objroot/'work/codex-build'/(s.relative_to(objroot).as_posix().replace('/','_')+'.o') for s in sources]
    e=dict(os.environ);e['PATH']=str(Path(gcc).parent)+os.pathsep+e['PATH']
    temp=out/'horror2-layout-fixture';temp.mkdir();e.update(CANITY_DATA_DIR=str(temp),CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='0',LOCALAPPDATA=str(temp),APPDATA=str(temp))
    cmd=[gcc,'-std=c99','-Wall','-Wextra','-Werror','-O2','-I'+str(objroot/'include'),ROOT/'tests/test_horror2_layout_native.c',*objs,objroot/'res/canity_res.o','-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos','-lgdi32','-luser32','-lwinmm','-o',exe]
    cp=subprocess.run(cmd,env=e,capture_output=True);(out/'compiler.log').write_bytes(cp.stdout+cp.stderr);cp.check_returncode()
    results={}
    for f in (1,2,3,5,8,12,16):
        for seed in (253,537,911,1609):
            cp=subprocess.run([exe,str(seed),str(f)],cwd=temp,env=e,capture_output=True,timeout=30);cp.check_returncode()
            row=next(x for x in cp.stdout.decode().splitlines() if x.startswith('LAYOUT '));results[f'{seed}/{f}']=row
    commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=objroot,text=True).strip()
    (out/'oracle.json').write_text(json.dumps(dict(commit=commit,layouts=results),indent=2),encoding='utf8')
    if a.expected:
        expected=json.loads(a.expected.read_text(encoding='utf8'))['layouts']
        bad=[(k,expected.get(k),v) for k,v in results.items() if expected.get(k)!=v]
        if bad:raise SystemExit('Native baseline/actual layout mismatches: '+str(bad[:4]))
    print('PASS',len(results),'native generated floors, 9 collision subpoints per cell, monster navigation, spawn/exit and geometry.'+(' MATCH prior build.' if a.expected else ' Baseline only.'))
if __name__=='__main__':main()