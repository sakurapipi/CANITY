"""Observe the actual native architecture triangles, ignoring every colour and material.
Same-node legal corridor/layout, same two cameras and viewport. This is an audit
metric, not a stylistic pass/fail threshold. Unchanged stage-I art is intentional.
"""
import argparse,itertools,json,os,struct,subprocess,sys
from collections import Counter
from pathlib import Path
R=Path(__file__).resolve().parents[2];sys.path.insert(0,str(R/'tools'));from build_sources import game_sources

def distribution(p):
 raw=p.read_bytes()
 assert len(raw)>0 and len(raw)%36==0
 pts=[tuple(round(v*1000) for v in xyz) for xyz in struct.iter_unpack('<3f',raw)]
 return Counter(tuple(sorted(pts[i:i+3])) for i in range(0,len(pts),3))

def main():
 p=argparse.ArgumentParser();p.add_argument('out',type=Path);p.add_argument('--objects',type=Path,default=R);a=p.parse_args();b=a.objects.resolve();o=a.out.resolve();o.mkdir(parents=True,exist_ok=False)
 cfg=json.loads((b/'work/codex-build/compile-profile.json').read_text(encoding='utf8'))['configuration']
 gcc=os.environ.get('CANITY_GCC') or cfg['compiler']['path'];env={**os.environ,'PATH':str(Path(gcc).parent)+os.pathsep+os.environ['PATH']}
 source=(b/'tests/test_aged_wall_native.c').read_text(encoding='utf8')
 old='    unsigned geometry=digest(verts,sizeof *verts*(size_t)vertCount);'
 assert source.count(old)==1
 source=source.replace(old,"""    char out[80];snprintf(out,sizeof out,"geometry-%d-%d-%d.bin",fam,view,cpu);
    FILE* f=fopen(out,"wb");CHECK(f!=0);
    for(int v=0;v<vertCount;++v){float xyz[]={verts[v].p.x,verts[v].p.y,verts[v].p.z};CHECK(fwrite(xyz,sizeof(float),3,f)==3);}CHECK(fclose(f)==0);
"""+old).replace('#define CANITY_WALL_SOURCE "../src/render.c"','#define CANITY_WALL_SOURCE "'+(b/'src/render.c').as_posix()+'"')
 # Prove this fixture's own geometry can actually submit; do not warm via unrelated
 # random room props/actors from StartGame, which can independently choose a fallback.
 source=source.replace('for(int n=0;n<100&&PlatGpuWallDisposition()!=PLAT_GPU_WALL_DISP_VOLUME;n++){Render3D();Sleep(12);}',
     'begin();architecture3();for(int n=0;n<400&&PlatGpuWallDisposition()!=PLAT_GPU_WALL_DISP_VOLUME;n++){draw(0);Sleep(15);}')
 src=o/'observe_triangles.c';src.write_text(source,encoding='utf8')
 objs=[b/'work/codex-build'/(s.relative_to(b).as_posix().replace('/','_')+'.o') for s in game_sources(b) if s!=b/'src/render.c']
 exe=o/'triangles.exe';cmd=[gcc,'-I'+str(b/'include'),'-I'+str(b/'tests'),'-std=c99','-O2','-Wall','-Wextra','-Werror',src,*objs,b/'res/canity_res.o','-Wl,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatShowCursor','-lgdi32','-luser32','-lwinmm','-o',exe]
 rr=subprocess.run(cmd,cwd=b,env=env,capture_output=True);(o/'compiler.log').write_bytes(rr.stderr+rr.stdout);rr.check_returncode()
 profile=o/'depth-test-isolated';profile.mkdir();env.update({k:str(profile) for k in ['CANITY_DATA_DIR','LOCALAPPDATA','APPDATA','USERPROFILE']});env.update(CANITY_DATA_DIR_AUTO='0',CANITY_DEPTH_MODE='combine',CANITY_DEPTH_LOCAL='1',CANITY_PLAN20_PROFILE='0',CANITY_GPU_WALL_TEST_LOG='1')
 rr=subprocess.run([exe],cwd=o,env=env,capture_output=True,timeout=240);(o/'probe.log').write_bytes(rr.stdout+rr.stderr);rr.check_returncode()
 matrix={}
 for view in range(2):
  t={}
  for fam in range(7):
   x=o/f'geometry-{fam}-{view}-0.bin';y=o/f'geometry-{fam}-{view}-1.bin'
   assert x.read_bytes()==y.read_bytes(),'backend geometry differs in the controlled test'
   t[fam]=distribution(x)
  pairs={f'{i}/{j}':{'left':t[i].total(),'right':t[j].total(),'shared':(t[i]&t[j]).total(),'overlap':round((t[i]&t[j]).total()/(t[i]|t[j]).total(),5)} for i,j in itertools.combinations(t,2)}
  vals=[x['overlap'] for x in pairs.values()]
  matrix[str(view)]={'pairs':pairs,'mean_jaccard':sum(vals)/len(vals),'min':min(vals),'max':max(vals)}
 out={'commit':subprocess.check_output(['git','rev-parse','HEAD'],cwd=b,text=True).strip(),'definition':'Winding-independent 3D position multisets quantized to 0.001 cell. Material, UV, colour and normals excluded. Retaining game collisions and the shared floor should create a non-zero overlap.','views':matrix}
 (o/'architecture.json').write_text(json.dumps(out,indent=2),encoding='utf8');print({v:round(z['mean_jaccard'],3) for v,z in matrix.items()})
if __name__=='__main__': main()
