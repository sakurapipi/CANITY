"""Native P5 production framebuffer matrix using isolated saves.
 --source allows the same harness to replay the final integrated checkout.
 No fallback to a cached release. The shared compile helper validates each .d.
"""
from pathlib import Path
import argparse, hashlib, json, os, subprocess, sys, tempfile
from PIL import Image,ImageDraw
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--gcc',type=Path,required=True);parser.add_argument('--out',type=Path,required=True)
parser.add_argument('--source',type=Path);parser.add_argument('--reuse',type=Path);parser.add_argument('--jobs',type=int,default=2)
a=parser.parse_args();root=(a.source or Path(__file__).resolve().parents[1]).resolve()
out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
gcc=a.gcc.resolve();obj=out/'native-objects'
cmd=[sys.executable,'-Xutf8',root/'tools/run_facilities260_target.py','--gcc',gcc,'--out',obj,'--jobs',str(a.jobs),'--lane','p5input']
if a.reuse:cmd+=['--reuse',a.reuse.resolve()]
subprocess.run(cmd,cwd=root,check=True)
exe=out/'p5-ui.exe';flags=['-Iinclude','-Itests','-std=c99','-O2','-Wall','-Wextra','-Werror','-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_256_RC5=1']
wrap='PlatFocused,PlatShowCursor,PlatSetCapture,PlatSetCursorPos,PlatWindowSize,UiTrack,UiReadingAt'.split(',')
subprocess.run([gcc,*flags,'tests/test_p5_ui_visual.c','@'+str(obj/'objects.rsp'),obj/'resources.o',*['-Wl,--wrap='+k for k in wrap],'-lwinmm','-luser32','-lgdi32','-o',exe],cwd=root,check=True)
receipt={'revision':subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip(),
         'exeSHA256':hashlib.sha256(exe.read_bytes()).hexdigest(),'platforms':{}}
for index,route in enumerate(('cpu','combine')):
    d=out/route;d.mkdir(exist_ok=True);save=tempfile.mkdtemp(prefix='isolated-',dir=d)
    env=dict(os.environ,CANITY_PLAN20_PROFILE='1',CANITY_DATA_DIR_AUTO='0',CANITY_AUDIO='off',CANITY_DEPTH_MODE=route,CANITY_SAVE_DIR=save,CANITY_DATA_DIR=save,LOCALAPPDATA=save,APPDATA=save,USERPROFILE=save)
    p=subprocess.run([exe,str(index)],cwd=d,env=env,capture_output=True,timeout=300)
    (d/'results.txt').write_bytes(p.stdout+p.stderr)
    images=[]
    for f in sorted(d.glob('*.ppm')):
        with Image.open(f) as im:
            im.save(f.with_suffix('.png'),compress_level=3)
            if '1280x720' in f.stem and f.stem.endswith('-zh'):
                t=im.copy();t.thumbnail((280,157));images.append((f.stem,t))
        f.unlink()
    if images:
        sheet=Image.new('RGB',(840,(len(images)+2)//3*180),(18,24,29));dr=ImageDraw.Draw(sheet)
        for i,(k,t) in enumerate(images):
            x=i%3*280;y=i//3*180;sheet.paste(t,(x,y));dr.text((x+2,y+158),k,fill='white')
        sheet.save(d/'overview.jpg',quality=87)
    receipt['platforms'][route]={'exit':p.returncode,'png':len(list(d.glob('*.png')))}
    print(route,p.returncode,p.stdout.decode('utf8','replace')[-250:],flush=True)
(out/'matrix.json').write_text(json.dumps(receipt,indent=2),'utf8')
sys.exit(any(v['exit'] for v in receipt['platforms'].values()))
