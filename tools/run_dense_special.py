# Exact frozen-object runner. It never builds the game or changes the
# integration checkout, and will not start unless every source+include hash
# matches the explicitly selected SHA. Run only in a coordinator CPU window.
import json,os,subprocess,sys
from pathlib import Path
sys.dont_write_bytecode=True
assert len(sys.argv)==4,"runner <integration-root> <sha> <layout|endless|both>"
local=Path.cwd()
root=Path(sys.argv[1]); expected=sys.argv[2]; which=sys.argv[3]
assert which in ('layout','endless','both')
cache=root/'work/codex-build'
out=local/'work/dense-special'/expected
out.mkdir(parents=True,exist_ok=True)
assert subprocess.check_output(['git','-C',str(root),'rev-parse','HEAD'],text=True).strip()==expected
assert not subprocess.check_output(['git','-C',str(root),'diff','HEAD','--','src','include'],text=True).strip()
sys.path.insert(0,str(root/'tools'))
from build_cache import include_digest,file_digest
from build_sources import game_sources
profile=json.loads((cache/'compile-profile.json').read_text(encoding='utf8'))
assert include_digest(root)==profile['configuration']['includes']
assert set(profile['sources'])==set(p.relative_to(root).as_posix() for p in game_sources(root))
objects=[]
for src,digest in profile['sources'].items():
    assert file_digest(root/src)==digest,(src,'stale source object')
    path=cache/(src.replace('/','_')+'.o')
    assert path.is_file() and path.stat().st_size,src
    objects.append(path)
flags=profile['configuration']['flags']
compiler=profile['configuration']['compiler']['path']
libs=['-lgdi32','-luser32','-lwinmm']
wraps=['-Wl,--wrap='+w for w in ('PlatShowCursor','PlatSetCapture','PlatSetCursorPos','PlatFocused','SpatialLayoutApplyEndlessAnomalies')]
print('source exact',expected,len(objects),profile['configuration']['includes'],flush=True)
summary={}
for name in ('layout','endless'):
    if which not in (name,'both'):continue
    src=local/'tests'/('test_dense_'+name+'_native.c')
    exe=out/(name+'.exe')
    with (out/(name+'-link.log')).open('wb') as log:
        link=subprocess.run([compiler,str(src),*flags,*map(str,objects),*libs,*wraps,'-o',str(exe)],cwd=root,stdout=log,stderr=subprocess.STDOUT)
    result={'link':link.returncode,'test_sha256':file_digest(src)}
    if link.returncode:
        print(name,'link',link.returncode,(out/(name+'-link.log')).read_text(errors='replace'),flush=True)
    else:
        # Unique data directory for every invocation, never the user's save.
        import tempfile
        save=Path(tempfile.mkdtemp(prefix=name+'-profile-',dir=out))
        env=dict(os.environ,CANITY_DATA_DIR=str(save),CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='1')
        with (out/(name+'.csv')).open('wb') as stdout,(out/(name+'.log')).open('wb') as stderr:
            run=subprocess.run([str(exe)],cwd=save,env=env,stdout=stdout,stderr=stderr,timeout=600)
        result.update(run=run.returncode,profile=str(save))
        print(name,'returncode',run.returncode,(out/(name+'.log')).read_text(errors='replace')[-4000:],flush=True)
    summary[name]=result
(out/('receipt-'+which+'.json')).write_text(json.dumps({'sha':expected,'sources':len(objects),'includes':profile['configuration']['includes'],'suites':summary},indent=2),encoding='utf8')
sys.exit(int(any(v['link'] or v.get('run',1) for v in summary.values())))
