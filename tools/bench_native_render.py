"""Repeatable native frame A/B; no HWND, no present, no user save, no changing the foreground.

Set CC to w64devkit gcc or use --cc. Use --tree BASE --tree CANDIDATE for ABBA.
Objects are rebuilt from pristine inputs (or re-used under their content keys).
Raw CSV, per-arm frame percentiles/medians and hashes are persisted in --out.
No FPS limiter/wait is exercised by this renderer-only harness.
"""
from pathlib import Path
import argparse, csv, hashlib, json, math, os, shutil, statistics, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
from itertools import product
TOOL = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL/'tools'))
from build_sources import game_sources
from run_plan20_trials import isolated_env

def git(root, *args):
    return subprocess.check_output(['git','-C',str(root),*args],text=True,encoding='utf-8').strip()
def digest(data): return hashlib.sha256(data).hexdigest()
def filehash(p): return digest(p.read_bytes())
def build(root,gcc,cache,src,workers):
    # Whole-project headers/embedded .inc files key EVERY translation unit; source
    # paths do not affect the key (different worktrees can reuse identical sources).
    flags=['-Iinclude','-std=c99','-O2','-Wall','-Wextra','-Werror']
    h=hashlib.sha256()
    h.update(str(gcc).encode()); h.update(str(gcc.stat().st_mtime_ns).encode())
    h.update(subprocess.check_output([gcc,'--version'])); h.update(str(flags).encode())
    for p in sorted(p for f in [root/'include',root/'src'] for p in f.rglob('*') if p.is_file() and p.suffix.lower()!='.c'):
        h.update(p.relative_to(root).as_posix().encode());h.update(p.read_bytes())
    base=h.digest()
    def obj(p):
        name=p.relative_to(root).as_posix().replace('/','_')
        k=digest(base+name.encode()+p.read_bytes())
        o=cache/(name+'-'+k[:20]+'.o')
        if not o.is_file():
            subprocess.run([gcc,*flags,'-c',p,'-o',o],cwd=root,check=True)
        return o
    with ThreadPoolExecutor(max_workers=workers) as pool: objs=list(pool.map(obj,game_sources(root)))
    exe=cache/(digest(base+src.read_bytes()+''.join(p.name for p in objs).encode())[:20]+'.exe')
    if not exe.is_file():
        subprocess.run([gcc,*flags,src,*objs,'-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,check=True)
    return exe

def q(a,p):
    a=sorted(a); return round(a[max(0,math.ceil(len(a)*p)-1)],3)
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--tree',action='append',type=Path,help='exact game checkout to compile; repeat for A/B')
    ap.add_argument('--cc',default=os.getenv('CC') or shutil.which('gcc') or str(Path.home()/'tools/w64devkit/w64devkit/bin/gcc.exe'))
    ap.add_argument('--out',type=Path,required=True);ap.add_argument('--cache',type=Path)
    ap.add_argument('--samples',type=int,default=48);ap.add_argument('--warm',type=int,default=10);ap.add_argument('--rounds',type=int,default=2)
    ap.add_argument('--stress',default='0,1',help='0=normal, 1=low-sanity; 2/3 add a staged 3-Hunter room');ap.add_argument('--res',default='5,6',help='5=1080p, 6=1440p')
    ap.add_argument('--tiers',default='0,2',help='0=High, 2=Low')
    ap.add_argument('--snapshots',action='store_true',help='PPM of each frozen composed scene, written after timed frames')
    ap.add_argument('--jobs',type=int,default=4)
    a=ap.parse_args();roots=[p.resolve() for p in (a.tree or [TOOL])]
    out=a.out.resolve();out.mkdir(exist_ok=True,parents=True);cache=(a.cache.resolve() if a.cache else out/'build');cache.mkdir(exist_ok=True,parents=True)
    gcc=Path(shutil.which(a.cc) or a.cc).resolve()
    if not 1<=len(roots)<=2:ap.error('one or two --tree paths required')
    if a.rounds<1 or a.samples<2 or a.samples>4096 or a.warm<2:ap.error('invalid sample counts')
    src=TOOL/'tests/bench_native_render.c'
    arms=[];meta=[]
    for i,r in enumerate(roots):
        present=git(r,'status','--porcelain','--','src','include')
        if present: raise SystemExit('Refusing uncommitted production edits: '+str(r))
        exe=build(r,gcc,cache,src,a.jobs)
        meta.append(dict(tree=str(r),head=git(r,'rev-parse','HEAD'),exe_sha256=filehash(exe),harness_sha256=filehash(src),compiler=subprocess.check_output([gcc,'--version']).decode().splitlines()[0]))
        arms.append(exe)
    (out/'builds.json').write_text(json.dumps(meta,indent=2))
    print('Builds:',json.dumps(meta),flush=True)
    allrows={};hseen={};scene_maps={}
    with (out/'samples.csv').open('w',newline='') as sf,(out/'blocks.csv').open('w',newline='') as bf:
        sw=csv.writer(sf);bw=csv.writer(bf)
        sw.writerow(['arm','res_index','tier','stress','round','frame','cpu_ms'])
        bw.writerow(['arm','width','height','tier','stress','round','room_seed','map_fnv64','frame_fnv64','world_fnv64','x','y','doll','stress_value','p50_ms','p95_ms','p99_ms'])
        for res,tier,stress in product(*(list(map(int,x.split(','))) for x in [a.res,a.tiers,a.stress])):
            for rnd in range(a.rounds):
                for i in (range(len(arms)) if rnd%2==0 else reversed(range(len(arms)))):
                    with tempfile.TemporaryDirectory(dir=out,prefix='isolated-') as tmp:
                        d,e=isolated_env(Path(tmp),'off')
                        e.update(APPDATA=str(d),LOCALAPPDATA=str(d))
                        cmd=[str(arms[i]),str(res),str(tier),str(stress),str(a.warm),str(a.samples)]
                        if a.snapshots and rnd==0: cmd.append(str(out/f'arm{i}-{res}-{tier}-{stress}.ppm'))
                        rr=subprocess.run(cmd,cwd=d,env=e,timeout=max(60,a.samples*2),capture_output=True,check=True)
                        lines=rr.stdout.decode('ascii').strip().splitlines()
                    receipt=lines[0].split()
                    if len(receipt)!=13 or receipt[0]!='SCENE': raise RuntimeError('bad scene receipt: '+repr(lines[:1]))
                    w,h,rt,rs,seed,mh,fh,wh,x,y,doll,stressval=receipt[1:]
                    assert (int(w),int(h))=={5:(1920,1080),6:(2560,1440)}[res]
                    assert (tier,stress)==(int(rt),int(rs))
                    ident=(seed,mh,x,y,doll)
                    if scene_maps.setdefault((res,tier,stress),ident)!=ident:raise RuntimeError('scene mismatch between arms/rounds')
                    key=(i,res,tier,stress)
                    if hseen.setdefault(key,(fh,wh))!=(fh,wh):raise RuntimeError('frame changed across identical isolated repetitions')
                    ms=list(map(float,lines[1:]));assert len(ms)==a.samples and min(ms)>0
                    allrows.setdefault(key,[]).extend(ms)
                    sw.writerows((i,res,tier,stress,rnd,n,v) for n,v in enumerate(ms));sf.flush()
                    stats=[q(ms,p) for p in (.5,.95,.99)]
                    bw.writerow([i,w,h,tier,stress,rnd,seed,mh,fh,wh,x,y,doll,stressval,*stats]);bf.flush()
                    print(f'arm {i}, {w}x{h}, tier {tier}, stress {stress}, round {rnd}: {stats} ms',flush=True)
    with (out/'summary.csv').open('w',newline='') as f:
        sw=csv.writer(f);sw.writerow(['arm','width','height','tier','stress','samples','p50_ms','p95_ms','p99_ms','mean_ms'])
        for (i,r,t,s),ms in sorted(allrows.items()):
            sw.writerow([i, *( (1920,1080) if r==5 else (2560,1440)),t,s,len(ms),*[q(ms,p) for p in (.5,.95,.99)],round(statistics.mean(ms),3)])
    print(out/'summary.csv',flush=True)

if __name__=='__main__':main()
