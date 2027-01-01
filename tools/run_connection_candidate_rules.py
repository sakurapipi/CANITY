"""Check changed cooperative rules against the exact object set of a built local candidate.
This explicitly selects three specializations. The historical full matrix is never run here.
"""
from pathlib import Path
import argparse,hashlib,json,os,subprocess,tempfile
from build_connection_final import GCC
from build_sources import game_sources
ROOT=Path(__file__).resolve().parents[1]
FLAGS=['-Iinclude','-std=c99','-O2','-Wall','-Wextra','-Werror','-DCANITY_CONNECTION_FINAL=1']
WRAP='-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld'
LIBS=['-lgdi32','-luser32','-lwinmm','-lws2_32','-lm']
def main():
    ap=argparse.ArgumentParser();ap.add_argument('package',type=Path);ap.add_argument('--out',type=Path,required=True);a=ap.parse_args()
    m=json.loads((a.package/'final_build_manifest.json').read_text(encoding='utf8'))
    assert not m['tracked_changes'] and subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip()==m['source_commit']
    objs=[]
    for f in game_sources(ROOT,'server'):
        p=ROOT/'work/final-build'/(f.relative_to(ROOT).as_posix().replace('/','_')+'.o')
        with p.open('rb') as h:assert hashlib.file_digest(h,'sha256').hexdigest()==m['linked_object_sha256'][p.name],f
        if f.name!='server_main.c':objs.append(p)
        else: original_entry=p
    with tempfile.TemporaryDirectory(prefix='canity-candidate-rules-') as td:
        t=Path(td);rsp=t/'obj.rsp';rsp.write_text('\n'.join('"'+p.as_posix()+'"' for p in objs),encoding='utf8')
        renamed=t/'dedicated_main.o'
        objcopy=Path(GCC).with_name('objcopy.exe')
        subprocess.run([objcopy,'--redefine-sym','main=CanityAuditUnusedDedicatedMain',original_entry,renamed],cwd=ROOT,check=True)
        results={}
        for test,suffix,own_wrap in [('connection_final_audit',['--pressure-only'],True),('connection_coop_slice',[],False),('connection_economy_focused',[],False)]:
            d=t/test;d.mkdir();exe=t/(test+'.exe')
            subprocess.run([GCC,*FLAGS,ROOT/'tools'/(test+'.c'),'@'+str(rsp),*([] if own_wrap else [renamed]),WRAP+(',--wrap=PlatKeyDown' if test=='connection_coop_slice' else ''),*LIBS,'-o',exe],cwd=ROOT,check=True)
            env=dict(os.environ,CANITY_DATA_DIR=str(d),CANITY_DATA_DIR_AUTO='0',CANITY_NET_LOOPBACK_ONLY='1',USERPROFILE=str(d),APPDATA=str(d),LOCALAPPDATA=str(d),CANITY_AUDIO='off')
            args=[exe,*suffix] if test!='connection_economy_focused' else [exe,d]
            cp=subprocess.run(args,cwd=d,env=env,capture_output=True,encoding='utf8',errors='replace',timeout=120)
            print(test,cp.returncode,cp.stdout.strip().splitlines()[-2:],cp.stderr,flush=True)
            results[test]=dict(exitcode=cp.returncode,stdout=cp.stdout,stderr=cp.stderr)
        # A historical writer produced this tracked fixture; neither load from nor write to a user save.
        original=ROOT/'tests/fixtures/saves/sav_v2_4_1.sav'
        hist=hashlib.sha256(original.read_bytes()).hexdigest()
        assert hist=='762ea93355ad3241487ae446c7a757892a7796b01deec9a74c3ed0e0844f9eba'
        d=t/'archive';d.mkdir();(d/'canity0.sav').write_bytes(original.read_bytes())
        env=dict(os.environ,CANITY_DATA_DIR=str(d),CANITY_DATA_DIR_AUTO='0',USERPROFILE=str(d),APPDATA=str(d),LOCALAPPDATA=str(d),CANITY_AUDIO='off')
        exe=t/'archive.exe';subprocess.run([GCC,*FLAGS,ROOT/'tools/connection_native_archive.c','@'+str(rsp),'-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos',*LIBS,'-o',exe],cwd=ROOT,check=True)
        for step in ('native_archive_continue','native_archive_resave_reopen'):
            cp=subprocess.run([exe],cwd=d,env=env,capture_output=True,encoding='utf8',errors='replace',timeout=30)
            results[step]=dict(exitcode=cp.returncode,stdout=cp.stdout,stderr=cp.stderr);print(step,cp.returncode,cp.stdout,flush=True)
        assert hashlib.sha256(original.read_bytes()).hexdigest()==hist
    a.out.parent.mkdir(parents=True,exist_ok=True);a.out.write_text(json.dumps(dict(source=m['source_commit'],matched_shared_objects=len(objs),results=results),indent=2),encoding='utf8')
    return int(any(x['exitcode'] for x in results.values()))
if __name__=='__main__':raise SystemExit(main())
