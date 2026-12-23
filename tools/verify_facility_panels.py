"""Offscreen Windows DIB and actual D3D volume; snapshots are optional. No foreground or real saves."""
import argparse, concurrent.futures, hashlib, os, pathlib, shutil, subprocess, sys, tempfile
from build_sources import game_sources
root=pathlib.Path(__file__).resolve().parents[1]
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--tier-sweep',action='store_true',help='capture four historical threat tiers, real escalation and cold save restoration')
    ap.add_argument('--cc',default=os.getenv('CANITY_GCC') or shutil.which('gcc') or str(pathlib.Path.home()/'tools/w64devkit/w64devkit/bin/gcc.exe'))
    ap.add_argument('--jobs',type=int,default=3);ap.add_argument('--capture',action='store_true')
    a=ap.parse_args(); cc=pathlib.Path(a.cc).resolve()
    out=root/'work'/'facility-panels';out.mkdir(parents=True,exist_ok=True)
    h=hashlib.sha256();h.update(str(cc).encode());h.update(str(cc.stat().st_mtime_ns).encode())
    for f in sorted([*root.glob('include/**/*.h'),*root.glob('src/**/*.h'),*root.glob('src/**/*.inc')]):
        h.update(f.relative_to(root).as_posix().encode());h.update(f.read_bytes())
    flags=['-Iinclude','-std=c99','-O2','-Wall','-Wextra','-Werror']
    h.update(repr(flags).encode());base=h.digest()
    def build(f):
        key=hashlib.sha256(base+f.relative_to(root).as_posix().encode()+f.read_bytes()).hexdigest()[:22]
        obj=out/(key+'.o')
        if not obj.is_file():subprocess.run([cc,*flags,'-c',f,'-o',obj],cwd=root,check=True)
        return obj
    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool: objs=list(pool.map(build,game_sources(root)))
    # The real 3D path loads the resource by executable ID (253).
    # Omitting it would silently render the classic fallback even with a compatible GPU.
    resobj=out/'facility-resource.o'
    windres=os.getenv('CANITY_WINDRES') or str(cc.with_name('windres.exe'))
    subprocess.run([windres,root/'res/canity.rc','-O','coff','-o',resobj],cwd=root,check=True)
    objs.append(resobj)
    if a.tier_sweep:
        tierexe=out/'facility-tier-test.exe'
        subprocess.run([cc,*flags,root/'tests/test_facility_tiers_native.c',*objs,
                        '-Wl,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatShowCursor','-lgdi32','-luser32','-lwinmm','-o',tierexe],cwd=root,check=True)
        for lang in [0,1]:
            for mode in ['cpu','combine']:
                folder=out/f'tiers-{lang}-{mode}';folder.mkdir(exist_ok=True)
                with tempfile.TemporaryDirectory(prefix='facility-tiers-') as profile:
                    env=dict(os.environ,CANITY_DATA_DIR=profile,CANITY_DEPTH_MODE=mode)
                    if a.capture:env['CANITY_PANEL_DUMP']='1'
                    for phase in ['warm','cold']:
                        r=subprocess.run([tierexe,str(int(mode=='combine')),str(lang),phase],env=env,cwd=folder,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
                        (folder/('receipt-'+phase+'.txt')).write_bytes(r.stdout)
                        print(r.stdout.decode(errors='replace').strip(),flush=True)
                        if r.returncode:return r.returncode
        return 0
    exe=out/'facility-panel-test.exe'
    subprocess.run([cc,*flags,root/'tests/test_facility_panels_native.c',*objs,
                    '-Wl,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatShowCursor','-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,check=True)
    result={}
    for size in [1,2,5]:
        for lang in [0,1]:
            for mode in ['cpu','combine']:
                folder=out/f'{size}-{lang}-{mode}';folder.mkdir(exist_ok=True)
                with tempfile.TemporaryDirectory(prefix='facility-panels-') as profile:
                    env=dict(os.environ,CANITY_DATA_DIR=profile,CANITY_DEPTH_MODE=mode)
                    if a.capture and size==2 and lang==1:env['CANITY_PANEL_DUMP']='1'
                    r=subprocess.run([exe,str(int(mode=='combine')),str(lang),str(size)],env=env,cwd=folder,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
                    (folder/'receipt.txt').write_bytes(r.stdout);print(r.stdout.decode(errors='replace').splitlines()[:2],flush=True)
                    if r.returncode:print(r.stdout.decode(errors='replace'));return r.returncode
                    result[size,lang,mode]={s.split()[0]:s.split()[1] for s in r.stdout.decode().splitlines()[1:] if len(s.split())==3}
            for page in ['entry','supplies','codex','skills','lock3','calibration','extract']:
                assert result[size,lang,'cpu'][page]!=result[size,lang,'combine'][page],(size,lang,page)
    print('PASS: 12 actual route/locale/resolution combinations, keyboard and pointer entry, six lock types, 3 archive tabs; no foreground interaction.')
    return 0
if __name__=='__main__':sys.exit(main())
