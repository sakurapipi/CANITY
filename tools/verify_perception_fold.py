"""Native fixed-camera before/after, real D3D11 resource, no HWND or player data.
Example: python tools/verify_perception_fold.py --before ../CANITY253_Horror2_integrate
Requires MinGW w64devkit, Pillow and numpy; output: work/sanity-fold/.
"""
from pathlib import Path
import argparse, concurrent.futures, hashlib, json, os, shutil, statistics as st
import subprocess, tempfile
from build_sources import game_sources
from PIL import Image, ImageDraw
import numpy as np

root=Path(__file__).resolve().parents[1]
out=root/'work/sanity-fold'; cache=out/'objects'
flags=['-Iinclude','-std=c99','-O2','-Wall','-Wextra','-Werror']
ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--before',type=Path,required=True)
ap.add_argument('--jobs',type=int,default=4)
ap.add_argument('--cc',type=Path,default=os.getenv('CANITY_GCC') or shutil.which('gcc') or Path.home()/'tools/w64devkit/w64devkit/bin/gcc.exe')
a=ap.parse_args();gcc=a.cc.resolve();src=root/'tests/test_perception_fold_native.c'
for p in [cache,out]:p.mkdir(parents=True,exist_ok=True)
build_id=str(gcc)+str(gcc.stat().st_mtime_ns)+str(flags)

def sha(inputs):
    h=hashlib.sha256()
    for name,data in inputs:h.update(name.encode());h.update(data)
    return h.hexdigest()[:23]

def build(tree,arm):
    # Share identical objects across trees using the true compiler-emitted TU
    # dependency list. A changed .inc only rebuilds the units it can affect.
    def obj(path):
        rel=path.relative_to(tree).as_posix()
        mp=cache/(sha([('path',(build_id+rel).encode())])+'.json')
        def fk(deps):
            return sha([(build_id,b''),*((s,(tree/s).read_bytes()) for s in sorted(deps))])
        for deps in (json.loads(mp.read_text()) if mp.exists() else []):
            if all((tree/p).is_file() for p in deps):
                target=cache/(fk(deps)+'.o')
                if target.exists() and rel in deps and target.with_suffix('.root').read_text()==hashlib.sha256(path.read_bytes()).hexdigest():return target
        o=mp.with_suffix('.tmp.o');d=mp.with_suffix('.d')
        subprocess.run([gcc,*flags,'-MMD','-MF',d,'-c',rel,'-o',o],cwd=tree,check=True)
        deptext=d.read_text().replace('\\\n',' ')
        # GCC outputs a Windows target drive before ':'; sources are relative paths.
        deps=sorted(set(deptext.split(': ',1)[1].split()))
        key=fk(deps);target=cache/(key+'.o');o.replace(target)
        target.with_suffix('.root').write_text(hashlib.sha256(path.read_bytes()).hexdigest())
        old=json.loads(mp.read_text()) if mp.exists() else []
        mp.write_text(json.dumps([deps,*[s for s in old if s!=deps]]))
        return target
    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:objs=list(pool.map(obj,game_sources(tree)))
    res=out/(arm+'-resources.o');subprocess.run([gcc.with_name('windres.exe'),tree/'res/canity.rc','-O','coff','-o',res],cwd=tree,check=True)
    exe=out/(arm+'.exe')
    subprocess.run([gcc,*flags,src,*objs,res,'-Wl,--wrap=PlatSetCursorPos,--wrap=PlatSetCapture,--wrap=PlatShowCursor','-lgdi32','-luser32','-lwinmm','-o',exe],cwd=tree,check=True)
    return exe

def go():
    arms={'old':build(a.before.resolve(),'old'),'new':build(root,'new')}
    ratios=[100,60,45,30,15,5]; metrics={}; receipts={}; imgs={}
    for rnd,order in enumerate([['old','new'],['new','old']]):
        for route in ['cpu','combine']:
            for arm in order:
                folder=out/(arm+'-'+route);folder.mkdir(exist_ok=True)
                with tempfile.TemporaryDirectory(prefix='fold-profile-') as prof:
                    r=subprocess.run([arms[arm],str(int(route=='combine')),str(rnd)],cwd=folder,env=dict(os.environ,CANITY_DATA_DIR=prof,CANITY_DEPTH_MODE=route,CANITY_GPU_WALL_TEST_LOG='1'),capture_output=True,text=True,errors='replace')
                    gl=Path(prof)/'gpu-wall-preview.log'
                    if gl.exists():shutil.copyfile(gl,folder/f'gpu-{rnd}.txt')
                (folder/f'run{rnd}.txt').write_text(r.stdout+r.stderr);print(route,arm,rnd,r.returncode,r.stdout.splitlines()[:1],r.stderr[-400:],flush=True);r.check_returncode()
                for line in r.stdout.splitlines():
                    if line.startswith('MS '):
                        _,rs,idx,vt=line.split()
                        if int(idx)>=2:metrics.setdefault((arm,route,int(rs)),[]).append(float(vt))
                    elif line.startswith(('QUALITY','OFF','ROUTE')):receipts[arm,route,rnd,line.rsplit(' ',1)[0]]=line.rsplit(' ',1)[1]
    report={}
    for route in ['cpu','combine']:
        for rk in ['OFF','QUALITY 2','QUALITY 3']:
            for rnd in [0,1]:assert receipts['old',route,rnd,rk]==receipts['new',route,rnd,rk],(route,rk)
        rows=[]
        for rr in ratios:
            def im(arm,k):
                return np.array(Image.open(out/(arm+'-'+route)/f'world-{rr:03d}-{k:02d}.ppm'),dtype='int16')
            def band(delta):
                return np.concatenate((delta[:,:delta.shape[1]//5].ravel(),delta[:,-delta.shape[1]//5:].ravel()))
            vals=[];centre=0;high_equal=True
            for k in range(5):
                left,right=im('old',k),im('new',k); delta=np.abs(right-left);h,w,_=delta.shape
                centre=max(centre,int(delta[h*3//10:h*7//10,w*4//10:w*6//10].max()))
                vals.append(float(band(delta).mean()));high_equal &= not bool(delta.any())
            assert centre==0 and (high_equal if rr==100 else not high_equal),(route,rr,centre,high_equal)
            if rr==100:
                path=f'hud-{rr:03d}-00.ppm'
                assert (out/('old-'+route)/path).read_bytes()==(out/('new-'+route)/path).read_bytes()
            hudname=f'hud-{rr:03d}-00.ppm'
            hud=[np.asarray(Image.open(out/(arm+'-'+route)/hudname)) for arm in ('old','new')]
            # Real UI toast foreground RGB (not its translucent backdrop).
            letters=[np.all(h==[255,112,96],axis=2) for h in hud]
            assert letters[0].sum()>12 and np.array_equal(*letters),(route,rr,'caption strokes')
            ms={arm:[round(float(np.percentile(metrics[arm,route,rr],pr)),3) for pr in [50,95]] for arm in arms}
            rows.append({'sanity':rr,'edge_AB_mean':round(st.mean(vals),3),'edge_AB_sequence':[round(v,3) for v in vals],'central_AB_max':centre,'ms_p50_p95':ms})
            imgs[route,rr]=Image.open(out/('new-'+route)/f'world-{rr:03d}-00.ppm').copy()
        assert all(hi['edge_AB_mean']>lo['edge_AB_mean'] for lo,hi in zip(rows,rows[1:])),rows
        report[route]=rows
    board=Image.new('RGB',(1080,690),'#0d0d0f');draw=ImageDraw.Draw(board)
    for i,route in enumerate(['cpu','combine']):
        for j,rr in enumerate(ratios):
            x=(j%3)*360;y=(i*2+j//3)*172
            board.paste(imgs[route,rr].resize((272,153),Image.Resampling.LANCZOS),(x,y+15))
            draw.text((x+6,y),f'{route.upper()} | sanity {rr}%',fill='#f1ead9')
    board.save(out/'native-sanity-contact.jpg',quality=92)
    (out/'metrics.json').write_text(json.dumps(report,indent=2))
    for mode,rows in report.items():
        for r in rows: print(mode,r)
if __name__=='__main__':go()
