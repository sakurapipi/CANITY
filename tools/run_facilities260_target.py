"""Run T05/T06 against the requested local source revision (never user saves).
The --reuse directory, if supplied, is read-only. Objects are only reused for
identical GCC flags, compiler timestamp and the contents of ALL depfile inputs."""
import argparse,concurrent.futures,hashlib,os,subprocess,tempfile
from pathlib import Path
from build_sources import game_sources
def main():
    ap=argparse.ArgumentParser();ap.add_argument('--gcc',required=True,type=Path);ap.add_argument('--out',required=True,type=Path)
    ap.add_argument('--source',type=Path);ap.add_argument('--reuse',type=Path,action='append',default=[]);ap.add_argument('--jobs',type=int,default=2)
    ap.add_argument('--lane',choices=['facilities','shelf','p5world','p5input','p5walk','p6geometry','p6txn','p6reclaim'],default='facilities')
    a=ap.parse_args();home=Path(__file__).resolve().parents[1];root=(a.source or home).resolve();out=a.out.resolve();a.reuse=[x.resolve() for x in a.reuse];out.mkdir(exist_ok=True,parents=True)
    objs=out/'obj';objs.mkdir(exist_ok=True);gcc=a.gcc.resolve();env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
    flags=['-std=c99','-Iinclude','-O2','-Wall','-Wextra','-Werror','-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_256_RC5=1']
    def sig(dep):
        s=hashlib.sha256((str(gcc.stat().st_mtime_ns)+repr(flags)).encode());parts=dep.read_text().replace(chr(92)+'\n','').split(': ',1)[-1].split()
        for key in parts:
            if key.endswith(('.h','.inc','.c')):s.update((root/key).read_bytes())
        return s.hexdigest()
    def build(p):
        rel=p.relative_to(root).as_posix();name=rel.replace('/','_')+'.o'
        for base in [objs,*a.reuse]:
            if not base:continue
            o=base/name
            try:
                if o.exists() and o.with_suffix('.sig').read_text()==sig(o.with_suffix('.d')):return o
            except (FileNotFoundError,OSError):pass
        o=objs/name;dep=o.with_suffix('.d')
        subprocess.run([gcc,*flags,'-MMD','-MF',dep,'-MT','obj','-c',rel,'-o',o],cwd=root,env=env,check=True)
        o.with_suffix('.sig').write_text(sig(dep));return o
    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:objects=list(pool.map(build,game_sources(root)))
    rsp=out/'objects.rsp';rsp.write_text('\n'.join('"'+p.as_posix()+'"' for p in objects));res=out/'resources.o'
    subprocess.run([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',res],cwd=root,env=env,check=True)
    source='test_p5_input_native.c' if a.lane=='p5input' else 'test_p5_world_native.c' if a.lane=='p5world' else 'test_p1_shelf.c' if a.lane=='shelf' else 'test_facilities260_native.c'
    if a.lane=='p5walk':source='test_p5_world_walk.c'
    if a.lane=='p6geometry':source='test_p6_world_geometry.c'
    if a.lane=='p6txn':source='test_p6_world_transactions.c'
    if a.lane=='p6reclaim':source='test_p6_reclaim.c'
    wrappers=['-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos'] if a.lane=='shelf' else ['-Wl,--wrap=PlatFocused']
    if a.lane in ('p5input','p5walk'):wrappers=['-Wl,--wrap=PlatFocused,--wrap=PlatKeyDown,--wrap=PlatShowCursor,--wrap=PlatMinimized']
    if a.lane=='p6txn':wrappers=['-Wl,--wrap=PlatFocused,--wrap=GenerateLevel,--wrap=MapValidate,--wrap=Blocked,--wrap=AirResumeLayout,--wrap=AudioPlayWorld']
    testflags=['-DCANITY_P6_GEOMETRY=1'] if a.lane=='p6geometry' and root==home else []
    if a.lane=='p6reclaim' and os.environ.get('CANITY_P6_STRICT')=='1':testflags.append('-DCANITY_P6_RECLAIM=1')
    exe=out/(a.lane+'.exe');subprocess.run([gcc,*flags,*testflags,str(home/'tests'/source),'@'+str(rsp),res,*wrappers,'-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,env=env,check=True)
    prof=Path(tempfile.mkdtemp(prefix='isolated-',dir=out));env.update(CANITY_DATA_DIR=str(prof),CANITY_SAVE_DIR=str(prof),APPDATA=str(prof),LOCALAPPDATA=str(prof),USERPROFILE=str(prof),CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='1',CANITY_AUDIO='off')
    cmd=[exe]
    if a.lane in ('p6geometry','p6reclaim'):cmd += [os.environ.get('CANITY_P6_SAMPLE','30'),os.environ.get('CANITY_P6_STRICT','1' if root==home else '0'),str(out/'geometry.csv')]
    p=subprocess.run(cmd,cwd=prof,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=1800 if a.lane in ('p5world','p6geometry','p6reclaim') else 240)
    (out/'result.log').write_bytes(p.stdout);print(p.stdout.decode('utf8','replace'),end='');raise SystemExit(p.returncode)
if __name__=='__main__':main()
