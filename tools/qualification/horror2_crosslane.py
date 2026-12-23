"""Supplementary integration checks on the already cold-built Windows candidate; no live desktop or user profiles.
Each probe relinks the final candidate objects/resource, checks process status and actual capture existence.
The full build driver remains responsible for regular saved-run, perception, story, accessibility and legacy checks.
"""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,subprocess,sys
R=Path(__file__).resolve().parents[2];sys.path.insert(0,str(R/'tools'))
from build_sources import game_sources
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('out',type=Path);a=p.parse_args()
    out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
    cfg=json.loads((R/'work/codex-build/compile-profile.json').read_text(encoding='utf8'))['configuration']
    assert any(x in cfg['flags'] for x in ('-DCANITY_LOCAL_HORROR2=1','-DCANITY_LOCAL_HORROR3=1')),'This is not an isolated Horror2/Horror3 build.'
    gcc=os.environ.get('CANITY_GCC') or shutil.which('gcc') or cfg['compiler']['path'];sources=game_sources(R)
    standard='-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos'
    tests=[('renewal_creatures_native','src/render.c',[],0),('renewal_world','src/render.c',[standard],26),
           ('classic_dossier_native',None,[standard],0),('horror_room_flow','src/loop_frame.c',[standard],28),
           ('aged_wall_native','src/render.c',[standard],28),('aged_wall_native-baseline','src/render.c',[standard,'-DCANITY_WALL_BASELINE=1'],28)]
    record={'commit':subprocess.check_output(['git','rev-parse','HEAD'],cwd=R,text=True).strip(),'checks':{},
            'scope':'Native fixtures with fresh isolated profiles, not full player playthrough'}
    for name,excluded,extra,required_images in tests:
        path=out/name;path.mkdir();profile=path/'depth-test-isolated';profile.mkdir()
        exe=path/'probe.exe'
        env=dict(os.environ, CANITY_DATA_DIR=str(profile), CANITY_DATA_DIR_AUTO='0', CANITY_DEPTH_LOCAL='1',CANITY_DEPTH_MODE='combine',
                 CANITY_PLAN20_PROFILE='0', APPDATA=str(profile),LOCALAPPDATA=str(profile))
        env['PATH']=str(Path(gcc).parent)+os.pathsep+env.get('PATH','')
        objs=[R/'work/codex-build'/(s.relative_to(R).as_posix().replace('/','_')+'.o') for s in sources if not(excluded and s==R/excluded)]
        cmd=[gcc,'-Iinclude','-std=c99','-O2','-Wall','-Wextra','-Werror',R/'tests'/('test_'+name.removesuffix('-baseline')+'.c'),*objs,R/'res/canity_res.o',*extra,'-lgdi32','-luser32','-lwinmm','-o',exe]
        for cmd,cwd,log in [(cmd,R,'compile.log'),([exe],path,'check.log')]:
            r=subprocess.run(cmd,env=env,cwd=cwd,capture_output=True,timeout=260);(path/log).write_bytes(r.stdout+r.stderr);r.check_returncode()
        images=list(path.glob('*.ppm'))
        if len(images)!=required_images:raise ValueError(f'{name}: expected {required_images} native .ppm frames; got {len(images)}')
        record['checks'][name]={'log_sha256':hashlib.sha256((path/'check.log').read_bytes()).hexdigest(),'images':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in images}}
        if name.startswith('aged_wall_native'):
            log=(path/'check.log').read_text(encoding='utf8',errors='replace')
            record['checks'][name]['timings']=[x for x in log.splitlines() if 'fixture median=' in x]
            m=re.findall(r'((?:cpu|d3d11)[^ ]*?\.ppm) tris=(\d+) mesh=([0-9a-f]+) image=',log)
            if len(m)!=28:raise ValueError('Missing per-view geometry receipts: '+name)
            geometry={x:(int(t),h) for x,t,h in m}
            for f,(triangles,digest) in geometry.items():
                if f.startswith('cpu') and geometry.get('d3d11'+f[3:])!=(triangles,digest):
                    raise ValueError('Mismatch between two renderer geometry streams: '+f)
            record['checks'][name]['geometry']=geometry
        print(name,':',(path/'check.log').read_text(encoding='utf8',errors='replace').splitlines()[-1],flush=True)
    wall=record['checks']['aged_wall_native'];old=record['checks']['aged_wall_native-baseline']
    if wall['images'].keys()!=old['images'].keys() or any(wall['images'][k]==old['images'][k] for k in wall['images']):
        raise ValueError('Wall art did not change in all paired theme / native backend / camera captures')
    (out/'manifest.json').write_text(json.dumps(record,indent=2),encoding='utf8')
if __name__=='__main__':main()