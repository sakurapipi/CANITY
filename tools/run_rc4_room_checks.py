"""Run the 2.56 room regressions on Windows, with no foreground window or player saves.

Example: py tools/run_rc4_room_checks.py --gcc <w64devkit/bin/gcc.exe>
Use --objects <work/codex-build> to reuse a matching, current-checkout build.
"""
import argparse, concurrent.futures, json, os, shutil, subprocess, tempfile
from pathlib import Path
from build_sources import game_sources
from build_cache import file_digest, include_digest

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--gcc',default=shutil.which('gcc'),help='MinGW gcc.exe')
    parser.add_argument('--objects',type=Path)
    parser.add_argument('--output',type=Path,default=Path('work/rooms-verification'))
    args=parser.parse_args()
    if not args.gcc: parser.error('provide --gcc pointing to MinGW gcc.exe')
    root=Path(__file__).resolve().parents[1]; gcc=Path(args.gcc).resolve()
    out=args.output.resolve(); out.mkdir(parents=True,exist_ok=True)
    tmp=out/'obj';tmp.mkdir(exist_ok=True)
    flags=['-Iinclude','-std=c99','-O2','-Wall','-Wextra','-Werror','-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_256_RC5=1']
    old={}
    if args.objects:
        cache=args.objects.resolve()
        p=json.loads((cache/'compile-profile.json').read_text('utf8'))
        c=p['configuration']
        if c['includes']==include_digest(root) and flags==c['flags'] and Path(c['compiler']['path']).resolve()==gcc and gcc.stat().st_size==c['compiler']['size'] and gcc.stat().st_mtime_ns==c['compiler']['modified_ns']:
            old=p['sources']
    def invoke(cmd):subprocess.run(cmd,cwd=root,check=True)
    def compile_one(src):
        rel=src.relative_to(root).as_posix();name=rel.replace('/','_')+'.o'
        if rel in old and old[rel]==file_digest(src) and (cache/name).exists():return cache/name
        path=tmp/name;invoke([gcc,*flags,'-c',src,'-o',path]);return path
    with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
        objs=list(pool.map(compile_one,game_sources(root)))
    resource=tmp/'resources.o'
    invoke([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',resource])
    wraps='-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos'
    for stem,name,visual in [('test_rc4_256_native','native',False),('test_rc4_room_seeds','seeds',False),
                             ('test_rc4_floor_walk','allrooms',True),('test_rc4_cover_walk','covers',True),('test_rc4_f8_visual','visual',True)]:
        exe=out/(stem+'.exe');args0=[gcc,*flags,'tests/'+stem+'.c',*objs,resource]
        if visual:args0.append(wraps)
        invoke([*args0,'-lgdi32','-luser32','-lwinmm','-o',exe])
        combos=[(g,z) for g in (0,1) for z in (0,1)] if name=='visual' else [(floor,0) for floor in range(1,9)] if name=='allrooms' else [(0,0)]
        for g,z in combos:
            wd=out/(f'{name}-{g}-{z}' if name in ('visual','allrooms') else name);wd.mkdir(exist_ok=True)
            profile=Path(tempfile.mkdtemp(prefix='profile-',dir=wd))
            env=dict(os.environ, CANITY_DATA_DIR=str(profile),APPDATA=str(profile),LOCALAPPDATA=str(profile),
                     CANITY_PLAN20_PROFILE='1',CANITY_DATA_DIR_AUTO='0',CANITY_AUDIO='off',
                     CANITY_DEPTH_MODE='combine' if name=='visual' and g else 'cpu')
            tail=[str(g),str(z)] if name=='visual' else [str(g)] if name=='allrooms' else [str(wd/'report.md'),str(wd/'manifest.md')] if name=='native' else []
            with (wd/'receipt.txt').open('wb') as log:
                proc=subprocess.run([exe,*tail],cwd=wd,env=env,stdout=log,stderr=subprocess.STDOUT,timeout=180)
            print(name,g,z,proc.returncode,wd,flush=True)
            if proc.returncode: raise SystemExit(proc.returncode)
if __name__=='__main__':main()
