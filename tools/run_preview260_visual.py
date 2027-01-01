"""Headless T09/T10 for a *matching* native build. Writes only isolated QA receipts.
Use --root and --objects to exercise an integrated candidate, not an older EXE.
"""
import argparse, os, json, subprocess, sys, tempfile, shutil, hashlib
from pathlib import Path
from PIL import Image, ImageOps, ImageDraw
from build_sources import game_sources
from build_cache import file_digest, include_digest

def main():
    ap=argparse.ArgumentParser(description=__doc__);here=Path(__file__).resolve().parents[1]
    ap.add_argument("--root",type=Path,default=here);ap.add_argument("--objects",type=Path)
    ap.add_argument("--output",type=Path);ap.add_argument("--task",choices=["all","room","ui","facilities"],default="all");args=ap.parse_args()
    root=args.root.resolve();cache=args.objects or root/"work/codex-build";out=args.output or root/"work/p1-visual"
    out=out.resolve();out.mkdir(parents=True,exist_ok=True)
    profile=json.loads((cache/"compile-profile.json").read_text("utf8"));cfg=profile["configuration"];gcc=Path(cfg["compiler"]["path"])
    if cfg["includes"]!=include_digest(root):raise SystemExit("refusing stale native headers")
    objects=[]
    for source in game_sources(root):
        key=source.relative_to(root).as_posix();o=cache/(key.replace("/","_")+".o")
        if not o.is_file() or profile["sources"].get(key)!=file_digest(source):raise SystemExit("refusing stale native object: "+key)
        objects.append(str(o))
    revision=subprocess.run(["git","rev-parse","HEAD"],cwd=root,capture_output=True,text=True,check=True).stdout.strip()
    subject={"gitAtLink":revision,"nativeCompiler":str(gcc),"headers":cfg["includes"],
             "compiledSources":hashlib.sha256(json.dumps(profile["sources"],sort_keys=True).encode()).hexdigest(),
             "compileProfile":hashlib.sha256((cache/"compile-profile.json").read_bytes()).hexdigest(),
             "captureHarness":{f.name:file_digest(f) for f in (here/"tests").glob("test_preview260_*c")}}
    (out/"subject.json").write_text(json.dumps(subject,indent=2),encoding="utf-8")
    res=out/"res.o";subprocess.run([gcc.with_name("windres.exe"),"res/canity.rc","-O","coff","-o",res],cwd=root,check=True)
    wraps=["PlatFocused","PlatShowCursor","PlatSetCapture","PlatSetCursorPos"]
    bad=0
    for name,src in (("ui","test_preview260_readability_native.c"),("room","test_preview260_station_motion.c"),("facilities","test_preview260_facility_frames.c")):
        if args.task not in ("all",name):continue
        names=wraps+(["PlatAcquireTarget","PlatWindowSize","UiFitSettingLine","UiDrawLiteralAtScale","UiTrack"] if name=="ui" else [])
        exe=out/(name+".exe")
        subprocess.run([gcc,*cfg["flags"],here/"tests"/src,*objects,res,*["-Wl,--wrap="+s for s in names],"-lgdi32","-luser32","-lwinmm","-o",exe],cwd=root,check=True)
        for route in (["ui"] if name=="ui" else ["cpu","combine"]):
            wd=out/(route+"-facilities" if name=="facilities" else route);wd.mkdir(exist_ok=True);home=tempfile.mkdtemp(prefix="profile-",dir=wd)
            env=dict(os.environ,USERPROFILE=home,LOCALAPPDATA=home,APPDATA=home,CANITY_DATA_DIR=home,CANITY_SAVE_DIR=home,CANITY_DATA_DIR_AUTO="0",CANITY_PLAN20_PROFILE="1",CANITY_DEPTH_MODE=route if route in ("cpu","combine") else "cpu",CANITY_AUDIO="off")
            p=subprocess.run([exe]+([] if name=="ui" else [str(int(route=="combine"))]),cwd=wd,env=env,capture_output=True,timeout=200)
            log=p.stdout+p.stderr;(wd/"receipt.txt").write_bytes(log);print(route,p.returncode,log.decode("utf8","replace")[-2400:],flush=True);bad|=p.returncode!=0
            clip=wd/"station-controls.rgb"
            if name=="room" and clip.is_file() and clip.stat().st_size==480*270*3*108:
                ff=shutil.which("ffmpeg")
                if ff:
                    subprocess.run([ff,"-nostdin","-hide_banner","-loglevel","error","-y","-f","rawvideo","-pixel_format","rgb24","-video_size","480x270","-framerate","30","-i",str(clip),"-an","-c:v","libx264","-crf","17","-threads","1","-pix_fmt","yuv420p",str(wd/"station-controls.mp4")],check=True)
                    clip.unlink()
            images=[]
            for f in sorted(wd.glob("*.ppm")):
                with Image.open(f) as im:
                    im.save(f.with_suffix(".png"),optimize=False);thumb=im.copy();thumb.thumbnail((240,155));images.append((f.stem,thumb))
                f.unlink()
            if not images:continue
            cols=4 if name=="ui" else 5;w,h=240,177;sheet=Image.new("RGB",(cols*w,((len(images)+cols-1)//cols)*h),(25,27,28));d=ImageDraw.Draw(sheet)
            for i,(title,im) in enumerate(images):
                x=i%cols*w;y=i//cols*h;sheet.paste(im,(x,y));d.text((x+4,y+151),title,fill="white")
            sheet.save(wd/"contact-sheet.jpg",quality=90)
            if name=="room":
                frames=[im.resize((480,270)) for _,im in images]
                frames[0].save(wd/"pose-sequence.webp",save_all=True,append_images=frames[1:],duration=220,loop=0,quality=90)
    return int(bad)
if __name__=="__main__":raise SystemExit(main())
