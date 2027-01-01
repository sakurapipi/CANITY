"""P6 native input/cold settings path. Isolated per invocation; no player saves."""
from pathlib import Path
import argparse, os, subprocess, sys, tempfile, hashlib, shutil, struct
from build_sources import game_sources

def corrupt_chunk(raw,shorten):
    # Valid outer FNV envelope, deliberately malformed known P6 extension.
    magic,ver,stamp,_sum,_size=struct.unpack_from('<IIIII',raw)
    container,n,reserved=struct.unpack_from('<III',raw,20)
    desc=[];body=[];at=32+8*n;seen=False
    for i in range(n):
        cid,schema,size=struct.unpack_from('<HHI',raw,32+i*8)
        data=raw[at:at+size];at+=size
        if cid==0x17:
            seen=True
            if shorten:data=data[:-1]
            else:schema+=1
        desc.append(struct.pack('<HHI',cid,schema,len(data)));body.append(data)
    assert seen and at==len(raw)
    payload=struct.pack('<III',container,n,reserved)+b''.join(desc)+b''.join(body)
    h=2166136261
    for byte in payload:h=((h^byte)*16777619)&0xffffffff
    return struct.pack('<IIIII',magic,ver,stamp,h,len(payload))+payload

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--gcc', type=Path, required=True);p.add_argument('--out', type=Path, required=True)
    p.add_argument('--p5-fixture',type=Path);p.add_argument('--jobs',default='2');p.add_argument('--reuse-objects', action='store_true')
    a=p.parse_args();root=Path(__file__).resolve().parents[1]
    out=a.out.resolve();out.mkdir(parents=True,exist_ok=True);gcc=a.gcc.resolve()
    env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
    if not a.reuse_objects:
        subprocess.run([sys.executable,'tools/run_cart260_target.py','--compile-only','--gcc',str(gcc),'--out',str(out),'--jobs',a.jobs],cwd=root,check=True,env=env)
    objects=tuple(out/'obj'/(p.relative_to(root).as_posix().replace('/','_')+'.o') for p in game_sources(root))
    assert all(p.is_file() for p in objects)
    rsp=out/'input6.rsp';rsp.write_text('\n'.join('"'+x.as_posix()+'"' for x in objects))
    resource=out/'input6.res.o';subprocess.run([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',resource],cwd=root,env=env,check=True)
    exe=out/'input6.exe';subprocess.run([gcc,'-Iinclude','-std=c99','-Wall','-Wextra','-Werror',
        '-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_256_RC5=1','tests/test_p6_input.c','@'+str(rsp),resource,
        '-Wl,--wrap=PlatFocused,--wrap=PlatMinimized,--wrap=PlatKeyDown,--wrap=PlatTicksMs,--wrap=PlatShowCursor',
        '-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,env=env,check=True)
    isolated=Path(tempfile.mkdtemp(prefix='p6-native-input-',dir=out))
    env.update({name:str(isolated) for name in ('CANITY_DATA_DIR','CANITY_SAVE_DIR','APPDATA','LOCALAPPDATA','USERPROFILE')})
    env.update(CANITY_DATA_DIR_AUTO='0', CANITY_AUDIO='off', CANITY_PLAN20_PROFILE='1')
    # The pad harness replaces just the XInput reader, not the input policy.
    pad=out/'p6-pad-help.exe'
    pad_rsp=out/'p6-pad-help.rsp'
    pad_rsp.write_text('\n'.join('"'+x.as_posix()+'"' for x in objects if x.name!='src_gamepad.c.o'))
    subprocess.run([gcc,'-Iinclude','-std=c99','-O2','-Wall','-Wextra','-Werror',
        '-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_256_RC5=1','tests/test_p6_pad_help.c','@'+str(pad_rsp),resource,
        '-Wl,--wrap=PlatFocused,--wrap=PlatKeyDown,--wrap=PlatShowCursor',
        '-lgdi32','-luser32','-lwinmm','-o',pad],cwd=root,env=env,check=True)
    home=Path(tempfile.mkdtemp(prefix='p6-pad-',dir=out))
    pad_env=dict(env,**{k:str(home) for k in ('CANITY_DATA_DIR','CANITY_SAVE_DIR','APPDATA','LOCALAPPDATA','USERPROFILE')})
    run=subprocess.run([pad],cwd=home,env=pad_env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=60)
    (out/'pad-help.txt').write_bytes(run.stdout)
    print(run.stdout.decode('utf8','replace'),flush=True)
    failed=run.returncode
    for mode in ('write','read'):
        run=subprocess.run([exe,mode],cwd=isolated,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=120)
        (out/(mode+'.txt')).write_bytes(run.stdout)
        print(run.stdout.decode('utf8','replace'),flush=True);failed|=run.returncode
    if not failed:
        source=next(isolated.glob('canity-p20-*.sav'))
        raw=source.read_bytes()
        for shorten in (False,True):
            corrupt=Path(tempfile.mkdtemp(prefix='p6-invalid-',dir=out))
            bad=corrupt/source.name
            before=corrupt_chunk(raw,shorten);bad.write_bytes(before)
            env.update({name:str(corrupt) for name in ('CANITY_DATA_DIR','CANITY_SAVE_DIR','APPDATA','LOCALAPPDATA','USERPROFILE')})
            run=subprocess.run([exe,'invalid'],cwd=corrupt,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=120)
            (out/('invalid-%d.txt'%shorten)).write_bytes(run.stdout)
            print(run.stdout.decode('utf8','replace'),flush=True);failed|=run.returncode
            assert bad.read_bytes()==before
    if a.p5_fixture:
        original=a.p5_fixture.resolve()
        before=hashlib.sha256(original.read_bytes()).hexdigest()
        isolated=Path(tempfile.mkdtemp(prefix='p6-p5-copy-',dir=out))
        shutil.copyfile(original,isolated/'canity0.sav')
        env.update({name:str(isolated) for name in ('CANITY_DATA_DIR','CANITY_SAVE_DIR','APPDATA','LOCALAPPDATA','USERPROFILE')})
        env.pop('CANITY_PLAN20_PROFILE',None)
        run=subprocess.run([exe,'legacy'],cwd=isolated,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=120)
        (out/'legacy.txt').write_bytes(run.stdout)
        print(run.stdout.decode('utf8','replace'),flush=True);failed|=run.returncode
        assert before==hashlib.sha256(original.read_bytes()).hexdigest()
    return failed
if __name__=='__main__': raise SystemExit(main())
