"""Paired cold/warm Windows frame stability. Use --tree twice for old/new ABBA.
Never launch the game on the interactive desktop. Jobs are for build only."""
from pathlib import Path
import argparse, csv, hashlib, json, math, os, shutil, statistics, subprocess, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from itertools import product
import bench_native_render as bench

ROOT=Path(__file__).resolve().parents[1]
FLAGS=['-Iinclude','-std=c99','-O2','-Wall','-Wextra','-Werror']
WRAP=['-Wl,--wrap='+name for name in ['Render3D','DrawViewModel','UiDreamFrame','PlatPresentFrame']]
LIBS=['-lgdi32','-luser32','-lwinmm']
COLUMNS=['render_ms','world_ms','hand_ms','eyes_ms','gdi_ms','flush_ms','loop_ms']

def build(root,gcc,cache,src,jobs):
    if bench.git(root,'status','--porcelain','--','src','include'):
        raise SystemExit(f'Uncommitted production changes: {root}')
    h=hashlib.sha256()
    h.update(str(gcc).encode());h.update(str(gcc.stat().st_mtime_ns).encode());h.update(subprocess.check_output([gcc,'--version']));h.update(str(FLAGS).encode())
    for p in sorted(p for f in [root/'include',root/'src'] for p in f.rglob('*') if p.is_file() and p.suffix.lower()!='.c'):
        h.update(p.relative_to(root).as_posix().encode());h.update(p.read_bytes())
    base=h.digest()
    def object_path(p):
        name=p.relative_to(root).as_posix().replace('/','_')
        k=hashlib.sha256(base+name.encode()+p.read_bytes()).hexdigest()
        o=cache/(name+'-'+k[:20]+'.o')
        if not o.is_file():
            subprocess.run([gcc,*FLAGS,'-c',p,'-o',o],cwd=root,check=True)
        return o
    with ThreadPoolExecutor(max_workers=jobs) as pool:objs=list(pool.map(object_path,bench.game_sources(root)))
    key=hashlib.sha256(base+src.read_bytes()+''.join(p.name for p in objs).encode()+str(WRAP+LIBS).encode()).hexdigest()
    exe=cache/('frame-tail-'+key[:20]+'.exe')
    if not exe.is_file():
        subprocess.run([gcc,*FLAGS,src,*objs,*WRAP,*LIBS,'-o',exe],cwd=root,check=True)
    return exe
def summary(ms):
    v=sorted(ms);n=len(v)
    worst=math.ceil(n*.01)
    return [n,*[bench.q(v,p) for p in [.5,.95,.99]],round(v[-1],3),
        round(1000/statistics.mean(v[-worst:]),2) if v[-worst:][0]>0 else None,
        sum(x>16.667 for x in v),sum(x>25 for x in v),sum(x>33.333 for x in v),sum(x>50 for x in v)]
def main():
    a=argparse.ArgumentParser(description=__doc__)
    a.add_argument('--tree',action='append',required=True,type=Path)
    a.add_argument('--out',required=True,type=Path);a.add_argument('--cache',type=Path)
    a.add_argument('--cc',default=os.getenv('CC') or shutil.which('gcc') or str(Path.home()/'tools/w64devkit/w64devkit/bin/gcc.exe'))
    a.add_argument('--jobs',type=int,default=4)
    a.add_argument('--scenes',default='0,1');a.add_argument('--hwnd',default='1')
    a.add_argument('--cycle',type=int,default=48);a.add_argument('--gap',type=int,default=36);a.add_argument('--warm',type=int,default=96);a.add_argument('--rounds',type=int,default=2)
    a.add_argument('--build-only',action='store_true')
    args=a.parse_args()
    if len(args.tree)>2 or args.rounds<1 or args.cycle<12 or args.gap<0 or args.warm<2 or args.cycle+args.gap+args.warm>4096:
        a.error('invalid tree count or timing config')
    out=args.out.resolve();cache=args.cache.resolve() if args.cache else out/'build'
    out.mkdir(parents=True,exist_ok=True);cache.mkdir(parents=True,exist_ok=True)
    gcc=Path(shutil.which(args.cc) or args.cc).resolve()
    roots=[p.resolve() for p in args.tree]
    src=ROOT/'tests/bench_native_frame_stability.c'
    arms=[]
    for r in roots:
        exe=build(r,gcc,cache,src,args.jobs)
        arms.append(dict(head=bench.git(r,'rev-parse','HEAD'),tree=str(r),exe=str(exe),harness_sha256=bench.filehash(src),exe_sha256=bench.filehash(exe)))
    print('READY',json.dumps(arms),flush=True)
    (out/'builds.json').write_text(json.dumps(arms,indent=2))
    if args.build_only:return
    allstats={};scene_identity={};hashes={}
    with (out/'raw.csv').open('w',newline='') as ff,(out/'rounds.csv').open('w',newline='') as rf:
        cw,rw=csv.writer(ff),csv.writer(rf)
        cw.writerow(['scene','hwnd','round','arm','frame','phase','swing',*COLUMNS])
        rw.writerow(['scene','hwnd','round','arm','order','frame_hash','start_unix','end_unix','cold_p99_ms','warm_p99_ms','boot_target_ms','boot_assets_ms','boot_level_ms','boot_setup_ms','boot_total_ms','first_frame_ms'])
        for scene,hwnd in product(*[list(map(int,x.split(','))) for x in [args.scenes,args.hwnd]]):
            for rnd in range(args.rounds):
                for order,i in enumerate(range(len(arms)) if rnd%2==0 else reversed(range(len(arms)))):
                    if bench.git(roots[i],'rev-parse','HEAD')!=arms[i]['head']:
                        raise RuntimeError('checkout changed mid-benchmark')
                    with tempfile.TemporaryDirectory(dir=out,prefix='isolated-') as tmp:
                        d,e=bench.isolated_env(Path(tmp),'off');e.update(APPDATA=str(d),LOCALAPPDATA=str(d))
                        for remove in ['CANITY_STYLE','CANITY_UI','WRENCH_STRIKE_TEST','CANITY_AUTO','CANITY_TRACE','CANITY_DATA_DIR_AUTO']:
                            e.pop(remove,None)
                        cmd=[arms[i]['exe'],*map(str,[scene,hwnd,args.cycle,args.gap,args.warm])]
                        t0=time.time()
                        result=subprocess.run(cmd,cwd=d,env=e,timeout=max(90,args.warm),capture_output=True)
                        t1=time.time()
                    if result.returncode:raise RuntimeError((cmd,result.returncode,result.stdout[:200],result.stderr[:400]))
                    rec,*lines,boot,digest=result.stdout.decode().strip().splitlines()
                    expected=['SCENE',str(scene),str(hwnd),'2560','1440','2560',str(1800 if hwnd==2 else 1440),str(int(hwnd!=2))]
                    receipt=rec.split()
                    if receipt[:8]!=expected or receipt[-1]!='0':raise RuntimeError(rec)
                    if scene_identity.setdefault((scene,hwnd),rec)!=rec:raise RuntimeError(f'scene mismatch: {rec}')
                    if hashes.setdefault((scene,hwnd,i),digest)!=digest:raise RuntimeError(f'frame hash mismatch within one arm: {digest}')
                    boot=boot.split()
                    if len(boot)!=6 or boot[0]!='BOOT':raise RuntimeError(f'bad boot timing receipt: {boot}')
                    if len(lines)!=args.cycle+args.gap+args.warm:raise RuntimeError('wrong sample count')
                    phase_ms=[[],[],[]]
                    for n,line in enumerate(lines):
                        frame,phase,swing,*values=line.split(',');values=[float(x) for x in values];ph=int(phase)
                        if n!=int(frame):raise RuntimeError('trace is not ordered')
                        cw.writerow([scene,hwnd,rnd,i,n,phase,swing,*values]);phase_ms[ph].append(values[0])
                        # First cold sample has no between-frame interval.
                        for metric,v in zip(COLUMNS,values):
                            if ph==1 or (metric=='loop_ms' and not n):continue
                            allstats.setdefault((scene,hwnd,i,ph,'all',metric),[]).append(v)
                            if scene:allstats.setdefault((scene,hwnd,i,ph,'swing' if int(swing) else 'idle',metric),[]).append(v)
                    cold,warm=summary(phase_ms[0]),summary(phase_ms[2])
                    rw.writerow([scene,hwnd,rnd,i,order,digest.removeprefix('HASH '),t0,t1,cold[3],warm[3],*boot[1:],phase_ms[0][0]])
                    print('scene',scene,'hwnd',hwnd,'arm',i,'round',rnd,'cold/warm [n p50 p95 p99 max 1%low]',cold[:6],warm[:6],flush=True)
                    ff.flush();rf.flush()
    with (out/'summary.csv').open('w',newline='') as ff:
        cw=csv.writer(ff)
        cw.writerow(['scene','hwnd','arm','phase','subset','metric','n','p50_ms','p95_ms','p99_ms','max_ms','worst_1_percent_fps','gt_16_67','gt_25','gt_33_33','gt_50'])
        for k,values in sorted(allstats.items()):cw.writerow([*k,*summary(values)])
    print(out/'summary.csv',flush=True)
if __name__=='__main__':main()
