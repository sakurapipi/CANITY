"""Relink the accepted darkness probe and an additional 7-family cross-lane probe to the exact final Windows objects. No visible window, no save access."""
import argparse,json,os,re,subprocess,sys
from pathlib import Path
from PIL import Image,ImageDraw
R=Path(__file__).resolve().parents[2];sys.path.insert(0,str(R/'tools'));from build_sources import game_sources

def main():
 p=argparse.ArgumentParser();p.add_argument('out',type=Path);a=p.parse_args();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
 cfg=json.loads((R/'work/codex-build/compile-profile.json').read_text(encoding='utf8'))['configuration'];gcc=os.environ.get('CANITY_GCC') or cfg['compiler']['path']
 env=dict(os.environ,PATH=str(Path(gcc).parent)+os.pathsep+os.environ['PATH'],CANITY_DATA_DIR_AUTO='0',CANITY_DEPTH_MODE='combine',CANITY_DEPTH_LOCAL='1',CANITY_PLAN20_PROFILE='0')
 src=(R/'tests/test_monster_decay_lighting_native.c').read_text(encoding='utf8').replace('"../src/render.c"','"'+(R/'src/render.c').as_posix()+'"')
 start=src.index('        for(int t=0;');end=src.index('    }\n    ShutdownWorkers',start)
 check=r'''
        unsigned *empty=malloc((size_t)renderW*renderH*sizeof *empty);CHECK(empty!=NULL);
        for(int fam=0;fam<7;fam++)for(int j=0;j<2;j++)for(int light=0;light<2;light++){
            int t=j?3:1,m=(fam*2+j)%10;GenerateThemeTextures(fam);CHECK(themeId==fam);ensureWear3();
            ThreatTierRestore(1,t,0);camera3.eye[2]=m<7?.62f:.34f;camera3.tone[2]=light?1:0;
            for(int visible=0;visible<2;visible++){
                vertCount=0;sceneFailed=0;architecture3();
                if(visible)actor3(m,-1,posX+(m<7?1.75f:1.24f),posY,3.33f,.2f,.21f,1,0);
                CHECK(!sceneFailed);if(cpu){CHECK(software3());}else{CHECK(PlatVolumeDraw(verts,vertCount,&camera3,&wearAtlas3[0][0][0][0],s_wallAtlasGeneration,pixels,renderW,renderH));CHECK(PlatGpuWallDisposition()==PLAT_GPU_WALL_DISP_VOLUME);}
                if(!visible){memcpy(empty,pixels,(size_t)renderW*renderH*sizeof *empty);continue;}
                int delta=0;for(int k=0;k<renderW*renderH;k++)delta+=empty[k]!=pixels[k];CHECK(delta>=100);
                char file[88];snprintf(file,sizeof file,"scene-%d-%d-%d-%d.ppm",fam,j,light,cpu);CHECK(capture(file));printf("DISPLAY family=%d monster=%d tier=%d lights=%d cpu=%d different_actor_pixels=%d\n",fam,m,t,light,cpu,delta);
            }
        }free(empty);
'''
 objs=[R/'work/codex-build'/(s.relative_to(R).as_posix().replace('/','_')+'.o') for s in game_sources(R) if s!=R/'src/render.c']
 report={'sha':subprocess.check_output(['git','rev-parse','HEAD'],cwd=R,text=True).strip()}
 for name,c,expected in [('original-unlit-40',src,80),('scenery-actors',src[:start]+check+src[end:],56)]:
  d=out/name;d.mkdir();prof=d/'depth-test-isolated';prof.mkdir();e=dict(env,**{k:str(prof) for k in ['CANITY_DATA_DIR','LOCALAPPDATA','APPDATA']});cp=d/'native.c';cp.write_text(c,encoding='utf8');exe=d/'probe.exe'
  cmd=[gcc,'-I'+str(R/'include'),'-I'+str(R/'tests'),'-std=c99','-O2','-Wall','-Wextra','-Werror',cp,*objs,R/'res/canity_res.o','-Wl,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatShowCursor','-lgdi32','-luser32','-lwinmm','-o',exe]
  rr=subprocess.run(cmd,cwd=R,env=e,capture_output=True);(d/'compiler.log').write_bytes(rr.stderr+rr.stdout);rr.check_returncode()
  rr=subprocess.run([exe],cwd=d,env=e,capture_output=True,timeout=200);(d/'native.log').write_bytes(rr.stdout+rr.stderr);rr.check_returncode();shots=list(d.glob('*.ppm'));assert len(shots)==expected
  report[name]={'frames':len(shots)}
  if name=='scenery-actors':
   changes=[int(n) for n in re.findall(rb'different_actor_pixels=(\d+)',rr.stdout)];assert len(changes)==56
   report[name]['minimum_visible_actor_pixels']=min(changes)
   board=Image.new('RGB',(8*140,7*151),'#0c1013');pen=ImageDraw.Draw(board)
   for fam in range(7):
    for j in range(2):
     for light in range(2):
      for cpu in range(2):
       x=(j*4+light*2+cpu)*140;y=fam*151;im=Image.open(d/f'scene-{fam}-{j}-{light}-{cpu}.ppm');board.paste(im.resize((140,133),Image.Resampling.LANCZOS),(x,y));pen.text((x+3,y+134),f'F{fam} T{4 if j else 2} {"lit" if light else "unlit"} {"CPU" if cpu else "GPU"}',fill='#dde2d9')
   board.save(out/'actor-surfaces.jpg',quality=91)
 (out/'combined-scenes.json').write_text(json.dumps(report,indent=2),encoding='utf8')
 print(report)
if __name__=='__main__':main()
