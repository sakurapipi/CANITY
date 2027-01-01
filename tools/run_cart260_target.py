"""Local native P1 minecart acceptance. Never read or overwrite a real profile."""
import concurrent.futures, hashlib,json,os,subprocess,tempfile,argparse,re
from pathlib import Path
from build_sources import game_sources
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--gcc',required=True);ap.add_argument('--out',type=Path,required=True);ap.add_argument('--jobs',type=int,default=3);ap.add_argument('--lifecycle-only',action='store_true');ap.add_argument('--compile-only',action='store_true');a=ap.parse_args()
 root=Path(__file__).resolve().parents[1];out=a.out.resolve();out.mkdir(parents=True,exist_ok=True);objs=out/'obj';objs.mkdir(exist_ok=True)
 gcc=Path(a.gcc).resolve();env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
 flags=['-std=c99','-Iinclude','-O2','-Wall','-Wextra','-Werror','-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_256_RC5=1'];state=out/'object-signatures.json'
 new={};h=str(gcc.stat().st_mtime_ns)+repr(flags)
 def digest_files(paths):
  sh=hashlib.sha256(h.encode())
  for path in paths:sh.update((root/path).read_bytes())
  return sh.hexdigest()
 def build(p):
  k=p.relative_to(root).as_posix();o=objs/(k.replace('/','_')+'.o');sig=o.with_suffix('.sig');dep=o.with_suffix('.d')
  def dep_list():
   parts=dep.read_text().replace(chr(92)+'\n','').split(': ',1)[-1].split()
   return [v for v in parts if v.endswith(('.h','.inc','.c'))]
  if o.exists() and sig.exists() and dep.exists() and sig.read_text()==digest_files(dep_list()):return o
  subprocess.run([gcc,*flags,'-MMD','-MF',dep,'-MT','obj','-c',k,'-o',o],cwd=root,env=env,check=True)
  sig.write_text(digest_files(dep_list()));return o
 with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:objects=list(pool.map(build,game_sources(root)))
 state.write_text(json.dumps(new));print('geometry/actor production objects built:',len(objects),flush=True)
 if a.compile_only:return
 res=out/'resources.o';subprocess.run([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',res],cwd=root,env=env,check=True)
 exe=out/'cart260.exe';rsp=out/'link.rsp';rsp.write_text('\n'.join('"'+str(p).replace('\\','/')+'"' for p in objects))
 subprocess.run([gcc,*flags,'tests/test_cart260_native.c','@'+str(rsp),res,'-Wl,--wrap=PlatFocused,--wrap=PlatMinimized,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos','-lgdi32' ,'-luser32','-lwinmm','-o',exe],cwd=root,env=env,check=True)
 prof=Path(tempfile.mkdtemp(prefix='cart260-',dir=out));env.update(CANITY_DATA_DIR=str(prof),CANITY_DATA_DIR_AUTO='0',APPDATA=str(prof),LOCALAPPDATA=str(prof),CANITY_PLAN20_PROFILE='1',CANITY_AUDIO='off',CANITY_DEPTH_MODE='cpu')
 res=subprocess.run([exe,*(["--lifecycle"] if a.lifecycle_only else [])],cwd=prof,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=240);(out/('lifecycle.txt' if a.lifecycle_only else 'receipt.txt')).write_bytes(res.stdout);print(res.stdout.decode('utf8','replace'));raise SystemExit(res.returncode)
if __name__=='__main__':main()
