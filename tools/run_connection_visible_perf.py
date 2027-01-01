"""Time only visible peers with render objects actually used to link the indicated local package."""
from pathlib import Path
import argparse, hashlib, json, os, subprocess, tempfile
from build_connection_final import GCC
from build_sources import game_sources

def sha(p):
    with p.open('rb') as f: return hashlib.file_digest(f,'sha256').hexdigest()

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('package',type=Path);ap.add_argument('--out',type=Path,required=True)
    a=ap.parse_args();root=Path(__file__).resolve().parents[1];cache=root/'work'/'final-build'
    manifest=json.loads((a.package/'final_build_manifest.json').read_text(encoding='utf8'))
    commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()
    assert manifest['source_commit']==commit and not manifest['tracked_changes'],'benchmark must match candidate'
    objs=[cache/(p.relative_to(root).as_posix().replace('/','_')+'.o') for p in game_sources(root,'win32')]
    for p in objs: assert sha(p)==manifest['linked_object_sha256'][p.name],p.name
    res=cache/'canity_final_res.o'
    assert sha(res)==manifest['linked_object_sha256'][res.name]
    audit={'source':commit,'matched_link_inputs':len(objs)+1,'method':'RenderFrame time only; not displayed vsynced gameplay or a network load test.','results':{}}
    failed=False
    with tempfile.TemporaryDirectory(prefix='canity-visible-peer-render-') as td:
        temp=Path(td);exe=temp/'render.exe';rsp=temp/'objects.rsp'
        rsp.write_text('\n'.join('"'+p.as_posix()+'"' for p in [*objs,res]),encoding='utf8')
        subprocess.run([GCC,'-Iinclude','-Itests','-std=c99','-O2','-Wall','-Wextra','-Werror','-DCANITY_CONNECTION_FINAL=1',str(root/'tools/connection_perf_smoke.c'),'@'+str(rsp),'-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos','-lgdi32','-luser32','-lwinmm','-lws2_32','-lm','-o',str(exe)],cwd=root,check=True)
        for gpu in range(2):
            target='combine' if gpu else 'cpu';d=temp/target;d.mkdir();report=d/'timing.json'
            env=dict(os.environ,LOCALAPPDATA=str(d),APPDATA=str(d),USERPROFILE=str(d),CANITY_DATA_DIR=str(d),CANITY_DATA_DIR_AUTO='0',CANITY_NET_LOOPBACK_ONLY='1',CANITY_AUDIO='off')
            rc=subprocess.run([str(exe),str(gpu),str(report)],env=env,cwd=root,timeout=120).returncode
            audit['results'][target]=dict(status=rc,metrics=json.loads(report.read_text()) if report.exists() else None)
            failed|=bool(rc)
    a.out.parent.mkdir(parents=True,exist_ok=True);a.out.write_text(json.dumps(audit,indent=2),encoding='utf8')
    return int(failed)
if __name__=='__main__':raise SystemExit(main())
