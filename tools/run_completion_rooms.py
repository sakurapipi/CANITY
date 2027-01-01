import argparse,json,os,sys,subprocess,tempfile,hashlib
from pathlib import Path
from PIL import Image
p=argparse.ArgumentParser(description="Re-run real dense fixture and archive UI evidence with exact Windows game objects.")
p.add_argument('--root',type=Path,required=True,help='Checked-out game source root')
p.add_argument('--out',type=Path,required=True,help='Private evidence root; SHA subdirectory created here')
p.add_argument('--cache',type=Path,help='Exact native compile-profile/object cache; default ROOT/work/codex-build')
p.add_argument('--sha',required=True,help='Expected exact source SHA')
p.add_argument('--gpu',type=int,choices=(0,1),default=0,help='0 CPU, 1 D3D11 Combine (hardware by default, test-only WARP on hosted runners)')
p.add_argument('--mode',choices=['dense','archive','both'],default='both')
a=p.parse_args()
root=a.root.resolve()
out=a.out.resolve()/a.sha[:12]
out.mkdir(parents=True,exist_ok=True)
assert subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()==a.sha
sys.path.insert(0,str(root/'tools'));from build_sources import game_sources;from build_cache import file_digest,include_digest
cache=a.cache.resolve() if a.cache else root/'work/codex-build';profile=json.loads((cache/'compile-profile.json').read_text('utf8'));cfg=profile['configuration'];gcc=Path(cfg['compiler']['path']);assert cfg['includes']==include_digest(root)
objects=[]
for src in game_sources(root):
    key=src.relative_to(root).as_posix();obj=cache/(key.replace('/','_')+'.o');assert obj.is_file() and profile['sources'][key]==file_digest(src),key;objects.append(obj)
base=root/'tests';res=out/f'resources-{a.gpu}.o';subprocess.run([os.environ.get('CANITY_WINDRES',str(gcc.with_name('windres.exe'))),'res/canity.rc','-O','coff','-o',res],cwd=root,check=True)
wrap=['PlatFocused','PlatShowCursor','PlatSetCapture','PlatSetCursorPos'];failures=0
# Never change cached production objects or the executable being packaged.
def probe_object(key, define):
    obj = out / f'{define}-{a.gpu}.o'
    subprocess.run([gcc, *cfg['flags'], '-D'+define+'=1', '-c', key, '-o', obj], cwd=root, check=True)
    original = cache / (key.replace('/', '_') + '.o')
    return original, obj

replacements = dict([probe_object('src/audio.c', 'CANITY_TEST_MIXER')])
warp = a.gpu and os.environ.get('CANITY_TEST_D3D_WARP') == '1'
if warp:
    replacements.update([probe_object('src/platform/plat_win32.c', 'CANITY_TEST_D3D_WARP')])
print('room renderer:', 'D3D11 WARP software' if warp else 'D3D11 hardware' if a.gpu else 'CPU', flush=True)
for mode in (['dense','archive'] if a.mode=='both' else [a.mode]):
    name='dense-visual' if mode=='dense' else 'archive-ui';source='test_completion_dense_visual.c' if mode=='dense' else 'test_completion_archive_ui.c';extra=[] if mode=='dense' else ['ArchivePreviewDraw','AudioArchivePlay','AudioArchiveStop','CjkRows'];exe=out/f'{name}-{a.gpu}.exe'
    linked=[replacements.get(obj, obj) for obj in objects]
    cmd=[gcc,*cfg['flags'],'-DCANITY_TEST_MIXER=1','-Itests',base/source,*linked,res,'-Wl,'+','.join('--wrap='+x for x in wrap+extra),*([root.parent/'builds/Final5/obj/assets.o',root.parent/'builds/Final5/peer.a',*'-liphlpapi -ldnsapi -lcrypt32 -lbcrypt -lsecur32 -luserenv -lntdll -lws2_32'.split()] if '-DCANITY_PEER3' in cfg['flags'] else ['-lws2_32']),'-lgdi32','-luser32','-lwinmm','-o',exe]
    subprocess.run(cmd,cwd=root,check=True)
    runs=[(a.gpu,1-int(bool(a.gpu)))] if mode=='dense' else [(z,a.gpu) for z in (1,0)]
    for args in runs:
        wd=out/((f'dense-{a.gpu}' if mode=='dense' else f'archive-{args[0]}-{a.gpu}'));wd.mkdir(exist_ok=True);home=Path(tempfile.mkdtemp(prefix='profile-',dir=wd));env=dict(os.environ,CANITY_DATA_DIR=str(home),CANITY_PLAN20_PROFILE='1',CANITY_DATA_DIR_AUTO='0',APPDATA=str(home),LOCALAPPDATA=str(home),CANITY_AUDIO='off',CANITY_DEPTH_MODE='combine' if a.gpu else 'cpu')
        proc=subprocess.run([exe,*map(str,args)],cwd=wd,env=env,capture_output=True,timeout=100);log=proc.stdout+proc.stderr;(wd/'receipt.txt').write_bytes(log);print(wd,proc.returncode,log.decode('utf8','replace'),flush=True);failures+=bool(proc.returncode)
        for f in wd.glob('*.ppm'):
            Image.open(f).save(f.with_suffix('.png'));f.unlink()
print('target',a.sha,'cache verified',len(objects),'runs failures',failures,flush=True);raise SystemExit(failures)
