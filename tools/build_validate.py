"""ASCII-only, incremental C99 build and real-runtime validation.

默认构建是 Lite：不把 music/*.mp3 嵌进 EXE，运行时从外部 music/ 目录读取。
可选 --embed-music 生成 Full 单文件 EXE（体积约 +7 MB）。

工具链解析（本地与 CI 同源）：
  CANITY_GCC      gcc 可执行路径；未设则在 PATH 里找 gcc
  CANITY_WINDRES  windres 可执行路径；未设则在 PATH 里找 windres
本地以前把这个路径写死在源码里 —— 那样脚本没法入库，CI 也跑不了。
"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import argparse
import os
import shutil
import subprocess
import sys
import json
import tempfile
import time

root = Path(__file__).resolve().parents[1]
os.chdir(root)
sys.path.insert(0,str(root / "l10n"))
from cjk_coverage import verify as verify_cjk_coverage
if not verify_cjk_coverage(root):
    raise SystemExit("CJK atlas coverage is incomplete; see l10n/bake_cjk_atlas.py")

parser = argparse.ArgumentParser()
parser.add_argument('--build-only', action='store_true')
parser.add_argument('--local-renewal', action='store_true',
                    help='Build a candidate EXE with an isolated default local profile.')
parser.add_argument('--embed-music', action='store_true',
                    help='Full build: embed the six MP3s into the EXE (larger). '
                         'Default is Lite with external music/ files.')
parser.add_argument('--local-horror2', action='store_true', help='Build the separately isolated second local candidate.')
parser.add_argument('--local-horror3', action='store_true', help='Third independently isolated Windows candidate.')
parser.add_argument('--local-horror4', action='store_true', help='Fourth independently isolated Windows candidate.')
parser.add_argument('--local-256-rc1', action='store_true', help='CANITY 2.56 RC1 isolated local candidate.')
parser.add_argument('--local-256-rc2', action='store_true', help='CANITY 2.56 RC2 isolated local candidate.')
parser.add_argument('--local-256-rc3', action='store_true', help='CANITY 2.56 RC3 isolated local candidate.')
parser.add_argument('--local-256-rc4', action='store_true', help='CANITY 2.56 RC4 isolated local candidate.')
parser.add_argument('--local-259-beta', action='store_true', help='2.5.9 Beta, isolated local profile for all four Windows entry points.')
parser.add_argument('--local-258-rc3', action='store_true', help='2.5.8 eight sectors, isolated profile.')
parser.add_argument('--local-258-rc2', action='store_true', help='2.5.8 atrium, isolated profile.')
parser.add_argument('--local-258-rc1', action='store_true', help='2.5.8 closed stairs, isolated profile.')
parser.add_argument('--local-257-rc3', action='store_true', help='Local 2.57 RC3 isolated build.')
parser.add_argument('--local-257-rc2', action='store_true', help='Local 2.57 RC2 isolated build.')
parser.add_argument('--local-257-rc1', action='store_true', help='Local 2.57 RC1 with isolated profile.')
parser.add_argument('--local-256-rc5', action='store_true', help='CANITY 2.56 RC5 isolated local candidate.')
args = parser.parse_args()
if args.local_259_beta and any(val for key,val in vars(args).items()
                              if key.startswith('local_') and key!='local_259_beta'):
    parser.error('Select a single local profile.')
if sum((args.local_horror2,args.local_horror3,args.local_horror4)) > 1:
    parser.error('Select exactly one local Horror candidate.')
if args.local_horror2 or args.local_horror3 or args.local_horror4 or args.local_256_rc1 or args.local_256_rc2 or args.local_256_rc3 or args.local_256_rc4 or args.local_256_rc5:
    args.local_renewal = True


def tool(env_name, exe):
    """CANITY_<X> 环境变量优先，其次 PATH。找不到就明确失败。"""
    v = os.environ.get(env_name)
    if v:
        p = Path(v)
        if p.is_file():
            return str(p)
        raise SystemExit('ERROR: %s points at a missing file: %s' % (env_name, v))
    w = shutil.which(exe)
    if w:
        return w
    raise SystemExit('ERROR: cannot find %s; set %s to its full path' % (exe, env_name))


GCC = tool('CANITY_GCC', 'gcc')
WINDRES = tool('CANITY_WINDRES', 'windres')

# 唯一的源文件清单来源：CI 与 Release 都读它，避免三边命令漂移。
sys.path.insert(0, str(root / 'tools'))
from build_sources import game_sources, test_canity_sources  # noqa: E402
from run_plan20_trials import ARMS as PLAN20_ARMS, has_arm_receipt, isolated_env as plan20_env
from build_cache import file_digest, inputs_digest, include_digest, tool_identity, read_profile, write_profile, validation_digest, native_resource_digest  # noqa: E402
from ensure_volume_shader import ensure_volume_shader  # noqa: E402

# The generated include identity is part of the native compile profile.
ensure_volume_shader(root)

cache = root / 'work' / 'codex-build'
cache.mkdir(parents=True, exist_ok=True)

compile_flags = ['-Iinclude', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror']
if args.local_renewal:
    compile_flags.append('-DCANITY_LOCAL_RENEWAL=1')
if args.local_horror2:
    compile_flags.append('-DCANITY_LOCAL_HORROR2=1')
if args.local_horror3:
    compile_flags.append('-DCANITY_LOCAL_HORROR3=1')
if args.local_horror4:
    compile_flags.append('-DCANITY_LOCAL_HORROR4=1')
if args.local_256_rc1:
    compile_flags.append('-DCANITY_LOCAL_256_RC1=1')
if args.local_256_rc2:
    compile_flags.append('-DCANITY_LOCAL_256_RC2=1')
if args.local_256_rc3:
    compile_flags.append('-DCANITY_LOCAL_256_RC3=1')
if args.local_256_rc4:
    compile_flags.append('-DCANITY_LOCAL_256_RC4=1')
if args.local_256_rc5:
    compile_flags.append('-DCANITY_LOCAL_256_RC5=1')
sources = game_sources(root)
profile_path = cache / 'compile-profile.json'
previous = read_profile(profile_path)
if args.local_259_beta:
    compile_flags.extend(['-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_259_BETA=1'])
elif args.local_258_rc3:
    compile_flags.extend(['-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_258_RC3=1'])
elif args.local_258_rc2:
    compile_flags.extend(['-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_258_RC2=1'])
if args.local_258_rc1:
    compile_flags.extend(['-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_258_RC1=1'])
if args.local_257_rc3:
    compile_flags.extend(['-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_257_RC3=1'])
if args.local_257_rc2:
    compile_flags.extend(['-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_257_RC2=1'])
if args.local_257_rc1:
    compile_flags.extend(['-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_257_RC1=1'])
configuration = dict(compiler=tool_identity(GCC), flags=compile_flags, working_directory=str(root),
                     includes=include_digest(root))
source_hashes = {src.relative_to(root).as_posix(): file_digest(src) for src in sources}
rebuild_all = previous.get('configuration') != configuration
previous_sources = previous.get('sources', {})
if not isinstance(previous_sources, dict):
    previous_sources = {}


results=[]
def execute(cmd,env=None,timeout=300,cwd=None):
    start=time.monotonic()
    try:
        proc=subprocess.run([str(x) for x in cmd],env=env,cwd=cwd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=timeout)
        output,code=proc.stdout,proc.returncode
    except subprocess.TimeoutExpired as exc:
        output=(exc.stdout or b'')+b'\nTIMEOUT\n';code=124
    except OSError as exc:
        output=str(exc).encode('utf-8');code=127
    return output,code,round(time.monotonic()-start,3)

def run(cmd,env=None,label=None,timeout=300,cwd=None,evidence_type=None,arm_receipt=None,required_output=(),completed=None):
    command=[str(x) for x in cmd];label=label or ' '.join(command[:2])
    log=cache/('validation-%03d.log'%len(results))
    output,code,elapsed=completed if completed is not None else execute(command,env,timeout,cwd)
    if arm_receipt and code==0 and not has_arm_receipt(arm_receipt,output):
        output+=f'\nMissing final native assertion receipt for {arm_receipt}.\n'.encode('ascii')
        code=1
    if code==0:
        missing=[line for line in required_output if line not in output]
        if missing:
            output+=b'\nMissing runtime output: '+b'; '.join(missing)+b'\n'
            code=1
    log.write_bytes(output)
    results.append(dict(stage=label,returncode=code,seconds=elapsed,log=log.relative_to(root).as_posix(),log_sha256=file_digest(log)))
    if evidence_type:results[-1]["evidence_type"]=evidence_type
    if output:print(output.decode('utf-8',errors='replace'),end='',flush=True)
    if code:print('FAILED: %s (%d); continuing independent stages'%(label,code),flush=True)
    return code==0

def finish():
    report=dict(passed=all(item['returncode']==0 for item in results),build_only=args.build_only,embed_music=bool(args.embed_music),acceptance_tests_run=not args.build_only,
                source_inputs_sha256=inputs_digest(root,sources),include_sha256=include_digest(root),validation_inputs_sha256=validation_digest(root),stages=results)
    (cache/'validation-summary.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(('BUILD SUMMARY' if args.build_only else 'VALIDATION SUMMARY')+': %d passed / %d failed'%(sum(r['returncode']==0 for r in results),sum(r['returncode']!=0 for r in results)))
    raise SystemExit(0 if report['passed'] else 1)


print('toolchain: gcc=%s' % GCC, flush=True)
print('toolchain: windres=%s' % WINDRES, flush=True)

# ---- 资源：图标、清单或 windres 改变也不能复用旧资源 ----
res_o = root / 'res' / 'canity_res.o'
rc = root / 'res' / 'canity.rc'
resources = dict(compiler=tool_identity(WINDRES), inputs=native_resource_digest(root, args.embed_music),
                 embed_music=bool(args.embed_music))
if not res_o.exists() or previous.get('resources') != resources:
    rc_flags = ['-D', 'CANITY_EMBED_MUSIC'] if args.embed_music else []
    resources_ok=run([WINDRES, *rc_flags, rc, '-O', 'coff', '-o', res_o],label='resources')
else:
    resources_ok=True

# ---- 增量编译 ----
objects = []
objects_ok=True
compiled_sources = {} if rebuild_all else dict(previous_sources)
# Compile independent objects concurrently on request. The main thread alone
# records receipts, updates the cache and preserves the original link order.
jobs=max(1,min(int(os.environ.get('CANITY_BUILD_JOBS','1')),os.cpu_count() or 1,8))
with ThreadPoolExecutor(max_workers=jobs) as pool:
    pending=[]
    for src in sources:
        source_key=src.relative_to(root).as_posix()
        obj=cache/(source_key.replace('/','_')+'.o')
        cmd=[GCC,'-c',src,*compile_flags,'-o',obj]
        rebuild=not obj.exists() or rebuild_all or previous_sources.get(source_key)!=source_hashes[source_key]
        pending.append((source_key,obj,cmd,pool.submit(execute,cmd) if rebuild else None))
    for source_key,obj,cmd,task in pending:
        if task is not None:
            if not run(cmd,label='compile '+source_key,completed=task.result()):
                objects_ok=False
                continue
            compiled_sources[source_key]=source_hashes[source_key]
            write_profile(profile_path,dict(configuration=configuration,sources=compiled_sources,resources=resources))
        objects.append(obj)

libs = ['-lgdi32', '-luser32', '-lwinmm']
game_ok=objects_ok and resources_ok and run([GCC,*objects,res_o,*libs,'-mwindows','-o',root/'canity_verify.exe'],label='link game')
if game_ok:
    write_profile(profile_path,dict(configuration=configuration,sources=source_hashes,resources=resources))
    print('C99 game build: PASS',flush=True)
else:
    profile_path.unlink(missing_ok=True)
    print('C99 game build: FAILED; old executable is not approved for packaging',flush=True)
if args.build_only:finish()

# Each executable is run only after its own successful compilation.
# Windows 10 version 1903 and later support a per-process UTF-8 ACP.
# Link the exact game resource so the test cannot pass by relying on host ACP.
if os.name=='nt' and sys.getwindowsversion().build>=18362 and game_ok:
    unicode_save=cache/'test_save_unicode.exe'
    if run([GCC,'tests/test_save_unicode_native.c',*objects,res_o,*compile_flags,*libs,'-o',unicode_save],
           label='compile native Unicode save'):
        for case,marker in (('ASCII','plain'),('CJK','\u4e2d\u6587'),('emoji','\U0001f317')):
            with tempfile.TemporaryDirectory(prefix='runtime-save-'+marker+'-',dir=cache) as temp:
                env=dict(os.environ,CANITY_DATA_DIR=temp,CANITY_DATA_DIR_AUTO='0',
                         CANITY_QA_SAVE_UNICODE='1',CANITY_PLAN20_PROFILE='0',
                         APPDATA=temp,LOCALAPPDATA=temp,TEMP=temp,TMP=temp)
                if run([unicode_save,'write'],env,label='native Unicode save and backup '+case,
                       required_output=(b'Unicode save and backup: PASS',)):
                    run([unicode_save,'cold-load'],env,label='native Unicode cold Continue '+case,
                        required_output=(b'Unicode cold Continue: PASS',))

wrist=cache/'test_wrist.exe'
if run([GCC,'tests/test_wrist.c',*compile_flags,'-o',wrist],label='compile wrist targeting'):
    run([wrist],label='11x11 wrist targeting and unlock transitions')

smoke=cache/'test_canity.exe'
if run([GCC,*test_canity_sources(root),'-Iinclude','-std=c99','-Wall','-Wextra','-o',smoke,'-lm'],label='compile offline contracts'):
    run([smoke],label='offline contracts')

rules=cache/'test_v5_rules.exe'
rule_sources=['tests/test_v5_rules.c','src/perception.c','src/map_topology.c','src/room_material.c','src/monster_rules.c','src/room_template.c','src/config_256.c']
if run([GCC,*rule_sources,'-Iinclude','-std=c99','-Wall','-Wextra','-o',rules,'-lm'],label='compile gameplay rules'):
    run([rules],label='gameplay rules')

pacing=cache/'test_desktop_pacing.exe'
if run([GCC,'tests/test_desktop_pacing.c',*compile_flags,'-o',pacing,'-lm'],label='compile desktop frame pacing'):
    run([pacing],label='native desktop frame pacing',required_output=(b'frame pacing: PASS',))

# Run the native framebuffer policy against all presets/tier combinations.
surface=cache/'test_render_surface_native.exe'
if run([GCC,'tests/test_render_surface.c','src/domain/render/render_surface.c',
        *compile_flags,'-o',surface,'-lm'], label='compile native render surface'):
    run([surface],label='native render surface',required_output=(b'checks passed',))

# Capture only synthetic in-memory chunks. Fault injection is confined to this
# executable; the game uses the unwrapped allocator.
carry=cache/'test_save_carry.exe'
carry_sources=['tests/test_save_carry.c','src/save/save_carry.c','src/save/save_container.c']
if run([GCC,*carry_sources,*compile_flags,'-Wl,--wrap=malloc,--wrap=free','-o',carry],label='compile save carry ownership'):
    run([carry],label='save carry ownership')

# Real save-backend behavior with in-memory filesystem/Steam doubles. The
# production backend handles the capacity, conflict and restore branches.
cloud=cache/'test_save_cloud_backend.exe'
cloud_sources=['tests/test_save_cloud_backend.c','src/save/save_backend.c','src/save/save_container.c','src/save/save_validate.c','src/save/p6_validate.c','src/save/save_snapshot.c','src/save/save_transaction.c','src/save/evolution_wire.c','src/save/event_wire.c']
if run([GCC,*cloud_sources,'-DSAVE_BACKEND_TEST','-Iinclude','-std=c99','-Wall','-Wextra','-o',cloud],label='compile cloud backend contracts'):
    run([cloud],label='cloud backend contracts')

# Run every runtime domain in its own process/directory so a failing assertion
# cannot hide another domain or contaminate its save state.
suites=('base','evolution','events','phase','hatch','collapse','throwing','core','ui','localization','update','progress','actors','world','warden','map_rooms','rooms','save','delivery','existing_save','legacy_fixtures')
aggregate_label='runtime aggregate launcher'
aggregate_kind='native child-process orchestration; repeats named assertions, not new cases'
aggregate_suites=tuple(s for s in suites if s not in ('existing_save','legacy_fixtures'))
runtime=cache/'test_runtime.exe'
test_srcs=['tests/test_runtime.c']+sorted(str(q) for q in (root/'tests/domains').glob('*.c'))
if objects_ok and run([GCC,*test_srcs,*objects,'-Iinclude','-std=c99','-Wall','-Wextra',*libs,'-o',runtime],label='compile runtime domains'):
    for suite in suites:
        with tempfile.TemporaryDirectory(prefix='runtime-'+suite+'-',dir=cache) as temp:
            env=dict(os.environ,CANITY_DATA_DIR=temp,CANITY_PLAN20_PROFILE="1")
            if suite=='existing_save':
                # CI always has a deterministic synthetic input. A private user
                # save is optional and explicitly identified, never implied.
                source=Path(os.environ.get('CANITY_EXISTING_SAVE') or root/'tests/fixtures/saves/synthetic_v44.sav')
                copied=Path(temp)/'input.sav'
                try:shutil.copy2(source,copied)
                except OSError as exc:
                    results.append(dict(stage='runtime existing_save fixture',returncode=2,error=str(exc)))
                    continue
                env['CANITY_EXISTING_SAVE']=str(copied)
                print('existing_save input: '+('explicit user copy' if os.environ.get('CANITY_EXISTING_SAVE') else 'synthetic v44 contract fixture'),flush=True)
            run([runtime,'--suite',suite],env,label='runtime '+suite,timeout=180)
    # The legacy no-argument entry must launch clean children, not just return
    # zero. Its reused suites do not increase the unique case count.
    with tempfile.TemporaryDirectory(prefix='runtime-aggregate-',dir=cache) as temp:
        env=dict(os.environ,CANITY_DATA_DIR=temp,CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='1')
        for key in ('CANITY_EXISTING_SAVE','CANITY_EVIDENCE_DIR','CANITY_SHOT','CANITY_PLAN20_TRIAL'):
            env.pop(key,None)
        receipts=[f'CANITY runtime suite {suite}: PASS ('.encode('ascii')
                  for suite in aggregate_suites]
        # Allow the launcher to enforce its own 180 s per-child timeout and
        # cleanly finish every other lane before this outer guard can fire.
        run([runtime],env,label=aggregate_label,timeout=60+190*len(aggregate_suites),
            evidence_type=aggregate_kind,
            required_output=(*receipts,b'CANITY runtime integration: PASS ('))
else:
    for stage in ('runtime '+suite for suite in suites):
        results.append(dict(stage=stage,returncode=2,error='runtime executable unavailable after compilation failure'))
    results.append(dict(stage=aggregate_label,returncode=2,evidence_type=aggregate_kind,
                        error='runtime executable unavailable after compilation failure'))

# Design experiments are distinct named *executions*, not source-file inventory
# or compiler successes. Runtime harnesses use the same object files as the EXE.
prod_obj=dict(zip((s.relative_to(root).as_posix() for s in sources),objects)) if objects_ok else {}
flags=['-Iinclude','-std=c99','-Wall','-Wextra','-Werror']

# Shared creature artwork must retain the official v2.5.0 bakes.
shapes=cache/'test_evolution_shape_native.exe'
if objects_ok and run([GCC,'tools/checks/evolution_shape_probe.c',*objects,*flags,*libs,'-o',shapes],
                      label='compile native official v2.5.0 creature bakes'):
    with tempfile.TemporaryDirectory(prefix='native-evo-shapes-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([shapes],env,label='native official v2.5.0 creature bakes',cwd=directory,timeout=45,
            required_output=(b'148 v2.5.0 creature bakes and portraits match;',),
            evidence_type='production sprite bake; official per-slot identities across four tiers; locked discovery tested separately')


motion=cache/'test_creature_motion_native.exe'
if objects_ok and run([GCC,'tests/bench_creature_depth.c',*objects,*flags,*libs,'-o',motion],
                      label='compile native two-and-a-half-D creature motion'):
    for mode in (2,1):
        with tempfile.TemporaryDirectory(prefix='native-creature-motion-',dir=cache) as parent:
            directory,env=plan20_env(Path(parent),'off')
            env['CANITY_CREATURE_RELIEF']=str(mode)
            receipts=(b'PASS native-art-route 10 views 10 relief 1 raster 2560x1440',
                      b'CREATURE MODE '+str(mode).encode('ascii'))
            if mode==2:
                receipts+=(b'GAIT max-step',)
            run([motion],env,label='native two-and-a-half-D creature motion '+str(mode),cwd=directory,timeout=45,
                required_output=receipts,
                evidence_type='native 2K motion/occlusion/grounding; fixture timings are not performance acceptance')


hunter=cache/'test_hunter_perception_native.exe'
if objects_ok and run([GCC,'tests/test_hunter_perception_native.c',*objects,*flags,*libs,'-o',hunter],
                      label='compile native hearing and attack routes'):
    with tempfile.TemporaryDirectory(prefix='native-hunter-routes-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([hunter],env,label='native hearing and attack routes',cwd=directory,timeout=45,
            required_output=(b'Native hearing and attack routes: 142/142 passed',),
            evidence_type='production 120 Hz acoustic clue, search, cover, contact and stun routes')
    with tempfile.TemporaryDirectory(prefix='native-hunter-save-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        env['CANITY_QA_TRACKING_SAVE']='1'
        run([hunter,'--save-roundtrip'],env,label='acoustic pursuit save and Continue',cwd=directory,
            required_output=(b'isolated StartGame > hear > SaveGame > LoadSettings > Continue: 7/7',),
            evidence_type='production generated floor and isolated native save, same-process Continue')


orbit=cache/'test_creature_orbit_native.exe'
if objects_ok and run([GCC,'tests/bench_creature_orbit.c',*objects,*flags,*libs,'-o',orbit],
                      label='compile native continuous creature orbit'):
    with tempfile.TemporaryDirectory(prefix='native-creature-orbit-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        env['CANITY_CREATURE_RELIEF']='3'
        run([orbit],env,label='native continuous creature orbit',cwd=directory,timeout=60,
            required_output=(b'PASS native 2K 360 creature camera orbit mode 3',),
            evidence_type='native 2K camera turn, face/side/back reconstruction, pose/occlusion')

music_cache=cache/'test_music_cache_native.exe'
if objects_ok and run([GCC,'tests/test_music_cache_native.c',*objects,*flags,*libs,'-o',music_cache],
                      label='compile native music cache'):
    for mode in ('files','builtin'):
        run([music_cache,mode],dict(os.environ,CANITY_AUDIO_DIR=str(root/'music'),CANITY_MUSIC=mode),
            label='native music cache '+mode,required_output=(b'native music cache: PASS',))

exit_input=cache/'test_exit_input_native.exe'
exit_objects=[obj for key,obj in prod_obj.items() if key!='src/gamepad.c']
exit_wrap=['-Wl,--wrap='+key for key in ('PlatFocused','PlatMinimized','PlatKeyDown','PlatShowCursor')]
if objects_ok and run([GCC,'tests/test_exit_input_native.c',*exit_objects,*flags,*exit_wrap,*libs,'-o',exit_input],
                      label='compile native exit input regression'):
    with tempfile.TemporaryDirectory(prefix='p20-exit-input-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([exit_input],env,label='native exit input regression',cwd=directory,timeout=60,
            evidence_type='native input and settlement path; mock XInput and Win32 key state')
theme=cache/'test_theme_native.exe'
if objects_ok and run([GCC,'tests/test_theme_native.c',*objects,*flags,*libs,'-o',theme],
                      label='compile native four-tier presentation'):
    with tempfile.TemporaryDirectory(prefix='native-themes-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([theme],env,label='native four-tier presentation',cwd=directory,timeout=60,
            required_output=(b'Native four-tier display:',),
            evidence_type='real native routes/menu paint under isolated profiles; no gameplay tier changes')

music_mood=cache/'test_music_mood_native.exe'
if objects_ok and run([GCC,'tests/test_music_mood_native.c',*objects,*flags,
                       '-Wl,--wrap=MusicMoodPublish',*libs,'-o',music_mood],
                      label='compile native sanity music'):
    with tempfile.TemporaryDirectory(prefix='sanity-music-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([music_mood,root/'music'],env,label='native sanity music',cwd=directory,timeout=45,
            required_output=(b'Native music thresholds/menu/mute/transport:',),
            evidence_type='original PCM; no output device, exact thresholds, gain, timing and original melodies')

story_input=cache/'test_story_input_native.exe'
story_wrap=['-Wl,--wrap='+key for key in ('PlatFocused','PlatMinimized','PlatKeyDown','PlatShowCursor')]
if objects_ok and run([GCC,'tests/test_story_input_native.c',*exit_objects,*flags,*story_wrap,*libs,'-o',story_input],
                      label='compile B-17 controller regression'):
    with tempfile.TemporaryDirectory(prefix='story-controller-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([story_input],env,label='B-17 controller regression',cwd=directory,timeout=60,
            evidence_type='native controller dispatch; mock XInput, isolated profile')
ui_a11y=cache/'test_ui_a11y_native.exe'
ui_a11y_wrap=['-Wl,--wrap='+key for key in ('PlatFocused','PlatKeyDown','PlatShowCursor',
    'PlatSetCapture','PlatCenterCursor','PlatWindowSize','PlatAcquireTarget',
    'DrawTextWin','DrawTextSmallLiteralWin','DrawTextMediumLiteralWin','UiDrawLiteralAtScale',
    'UiDrawFloatingText','MusicPrepareForCalibration')]
if objects_ok and run([GCC,'tests/test_ui_a11y_native.c',*objects,*flags,*ui_a11y_wrap,*libs,'-o',ui_a11y],
                      label='compile native UI accessibility regression'):
    with tempfile.TemporaryDirectory(prefix='native-ui-a11y-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([ui_a11y],env,label='native UI accessibility regression',cwd=directory,timeout=60,
            evidence_type='production HUD, settings and help rendering with isolated native runtime')

gpu_ui=cache/'test_presentation_settings_native.exe'
if objects_ok and run([GCC,'tests/test_presentation_settings_native.c',*objects,*flags,
                       '-Wl,--wrap=UiFitSettingLine,--wrap=PlatShowCursor,--wrap=PlatGpuWallPreviewEnabled,--wrap=PlatGpuWallRoute,--wrap=PlatGpuWallDisposition',
                       *libs,'-o',gpu_ui],
                      label='compile native presentation settings'):
    with tempfile.TemporaryDirectory(prefix='native-gpu-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([gpu_ui],env,label='native presentation settings',cwd=directory,timeout=60,
            required_output=(b'Native presentation settings:',),
            evidence_type='isolated native Windows HWND, bilingual mouse/keyboard, preference reload and fallback route')

hotfix_specs=(
    ('fieldbook_pointer', ('UiDrawLiteralAtScale','UiRow','UiDossierPortrait','DrawEvolutionPortrait','DrawTextWin','PlatShowCursor'),
     'Win32 fieldbook pointer and discovery:', 'hidden real HWND client and screen coordinates, Bilingual Guide and Codex gate'),
    ('fieldbook', ('UiDrawLiteralAtScale','UiDossierPortrait'), 'Survival fieldbook:',
     'native bilingual fieldbook layout, sprites, remapped input, pointer navigation and scroll reachability'),
    ('tree_visual', ('PlatAcquireTarget','PlatShowCursor','PlatFocused','UiFitSettingLine','UiRoleText'),
     'Native skill paths/rank ink:', 'native graph pixels, localized path endpoints, purchase hits and save reloads'),
    ('language_preference', ('__imp_GetUserDefaultUILanguage',), 'System language preference:',
     'cold process, production settings and serialization, injected Win32 display language'),
    ('bank_selector', (), 'Outside risk selector:', 'production bank input, fresh Classic and draft rollback'),
    ('shop_pointer', ('PlatFocused','PlatKeyDown','PlatShowCursor','PlatCenterCursor','PlatSetCapture',
                      'PlatWindowSize','PlatAcquireTarget','FrameRectWin'),
     'Windows native shop pointer:', 'Win32 messages, presentation scaling and shop card paint'),
)
for name,wrappers,receipt,kind in hotfix_specs:
    hotfix_exe=cache/f'test_{name}_native.exe'
    hotfix_wrap=['-Wl,--wrap='+key for key in wrappers]
    if objects_ok and run([GCC,f'tests/test_{name}_native.c',*objects,*flags,*hotfix_wrap,*libs,
                           '-o',hotfix_exe],label='compile native '+name+' regression'):
        with tempfile.TemporaryDirectory(prefix='native-'+name+'-',dir=cache) as parent:
            directory,env=plan20_env(Path(parent),'off')
            run([hotfix_exe],env,label='native '+name+' regression',cwd=directory,timeout=60,
                evidence_type=kind,required_output=(receipt.encode('ascii'),))

daily_extraction=cache/'test_daily_extraction_native.exe'
if objects_ok and run([GCC,'tests/test_daily_extraction_native.c',*objects,*flags,
                       '-Wl,--wrap=DrawTextSmallLiteralWin',*libs,'-o',daily_extraction],
                      label='compile native economy and daily extraction regression'):
    with tempfile.TemporaryDirectory(prefix='native-daily-extraction-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([daily_extraction],env,label='native economy and daily extraction regression',cwd=directory,timeout=60,
            evidence_type='native economy and controls; isolated synthetic profile')

rc1_verify=cache/'test_rc1_256_native.exe'
if objects_ok and run([GCC,'tests/test_rc1_256_native.c',*objects,*flags,*libs,'-o',rc1_verify],
                      label='compile native 2.56 RC1 verification'):
    with tempfile.TemporaryDirectory(prefix='native-rc1-256-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        report_file=root/'work'/'rc1_1600_seed_comparison.md'
        run([rc1_verify,str(report_file),str(directory)],env,label='native 2.56 RC1 1600-seed & rules verification',
            cwd=root,timeout=180,
            evidence_type='native 2.56 RC1 paired 1600-seed, same-seed repro, v48 migration and rules',
            required_output=(b'0 failed',))

rc2_verify=cache/'test_rc2_256_native.exe'
if objects_ok and run([GCC,'tests/test_rc2_256_native.c',*objects,*flags,*libs,'-o',rc2_verify],
                      label='compile native 2.56 RC2 verification'):
    with tempfile.TemporaryDirectory(prefix='native-rc2-256-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        report_file=root/'work'/'rc2_7x4_verification.md'
        run([rc2_verify,str(report_file)],env,label='native 2.56 RC2 7x4 & arbiter verification',
            cwd=root,timeout=120,
            evidence_type='native 2.56 RC2 7x4 monster tiers, arbiter, visual diffs and codex',
            required_output=(b'0 failed',))

rc3_verify=cache/'test_rc3_256_native.exe'
if objects_ok and run([GCC,'tests/test_rc3_256_native.c',*objects,*flags,*libs,'-o',rc3_verify],
                      label='compile native 2.56 RC3 verification'):
    with tempfile.TemporaryDirectory(prefix='native-rc3-256-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        report_file=root/'work'/'rc3_tactical_wrench_verification.md'
        run([rc3_verify,str(report_file)],env,label='native 2.56 RC3 tools, wrench & roles verification',
            cwd=root,timeout=120,
            evidence_type='native 2.56 RC3 14x7 matrix, 7 combos, 4-tier wrench, 10 env actions, 4 roles & wheel',
            required_output=(b'0 failed',))

rc4_verify=cache/'test_rc4_256_native.exe'
if objects_ok and run([GCC,'tests/test_rc4_256_native.c',*objects,*flags,*libs,'-o',rc4_verify],
                      label='compile native 2.56 RC4 verification'):
    with tempfile.TemporaryDirectory(prefix='native-rc4-256-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        report_file=root/'work'/'rc4_environment_verification.md'
        manifest_file=root/'work'/'rc4_asset_manifest.md'
        run([rc4_verify,str(report_file),str(manifest_file)],env,label='native 2.56 RC4 environment, F1-F8 & 194-asset verification',
            cwd=root,timeout=120,
            evidence_type='native 2.56 RC4 F1-F8 facilities, 8 hides, 12 containers, 18 objects & 194-asset manifest',
            required_output=(b'0 failed',))

rc5_verify=cache/'test_rc5_256_native.exe'
if objects_ok and run([GCC,'tests/test_rc5_256_native.c',*objects,*flags,*libs,'-o',rc5_verify],
                      label='compile native 2.56 RC5 verification'):
    with tempfile.TemporaryDirectory(prefix='native-rc5-256-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        report_file=root/'work'/'rc5_system_evolution_verification.md'
        run([rc5_verify,str(report_file)],env,label='native 2.56 RC5 menus, modes, B-17, archive & skills verification',
            cwd=root,timeout=120,
            evidence_type='native 2.56 RC5 direct main menu, 6 modes, B-17, 8-index archive, training isolation & skills',
            required_output=(b'0 failed',))

rc5_route=cache/'test_rc5_modes_route_native.exe'
if objects_ok and run([GCC,'tests/test_rc5_modes_route_native.c',*objects,*flags,*libs,'-o',rc5_route],
                      label='compile native 2.56 RC5 extended modes route'):
    with tempfile.TemporaryDirectory(prefix='native-rc5-route-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([rc5_route],env,label='native RC5 extended campaign, training, classic, endless and menu routes',
            cwd=directory,timeout=150,evidence_type='gameplay input and persisted profile with scripted positions, not human play',
            required_output=(b'failures=0',))

realtime_test=cache/'test_realtime_fixtures_native.exe'
if objects_ok and run([GCC,'tests/test_realtime_fixtures_native.c',*objects,*flags,'-Wl,--wrap=PlatFocused',*libs,'-o',realtime_test],
                      label='compile live modal and lure-device acceptance'):
    with tempfile.TemporaryDirectory(prefix='native-realtime-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([realtime_test],env,label='shop and locks tick real actors; environmental lure behavior',
            cwd=directory,timeout=90,evidence_type='scripted native input, structured test floor and live production AI',
            required_output=(b'Realtime fixtures PASS',))

airlock_test=cache/'test_airlock257_native.exe'
if objects_ok and run([GCC,'tests/test_airlock257_native.c',*objects,*flags,'-Wl,--wrap=PlatFocused',*libs,'-o',airlock_test],
                      label='compile native 2.57 airlock'):
    with tempfile.TemporaryDirectory(prefix='native-257-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([airlock_test],env,label='native 2.57 airlock, grid, services, resume and extraction',
            cwd=directory,timeout=150,evidence_type='staged player positions, scripted input and disk resume',
            required_output=(b'Airlock 257 PASS',))

vertical_test=cache/'test_vertical258_native.exe'
if objects_ok and run([GCC,'tests/test_vertical258_rc3_native.c',*objects,*flags,'-Wl,--wrap=PlatFocused',*libs,'-o',vertical_test],
                      label='compile vertical sectors'):
    with tempfile.TemporaryDirectory(prefix='native-258-decks-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([vertical_test],env,label='vertical sectors, endless rotation and stair saves',
            cwd=directory,timeout=300,evidence_type='native generation, no accelerated gameplay',
            required_output=(b'Vertical 258 PASS',))

wire_test=cache/'test_circuit258_seeds_native.exe'
if objects_ok and run([GCC,'tests/test_circuit258_seeds_native.c',*objects,*flags,'-Wl,--wrap=PlatFocused',*libs,'-o',wire_test],
                      label='compile independent circuit topology'):
    with tempfile.TemporaryDirectory(prefix='native-258-grid-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([wire_test],env,label='native independent feeder topology and legacy restoration',
            cwd=directory,timeout=240,evidence_type='64 seeded production maps: reachability, wire continuity, spacing, save reconstruction',
            required_output=(b'Circuit258 PASS 64 native maps',))

rc5_receipts=cache/'test_rc5_receipts_native.exe'
if objects_ok and run([GCC,'tests/test_rc5_receipts_native.c',*objects,*flags,*libs,'-o',rc5_receipts],
                      label='compile native daily receipt fault and date rollback'):
    with tempfile.TemporaryDirectory(prefix='native-rc5-receipts-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([rc5_receipts],env,label='native dated receipt atomic write and cross-date rollback',
            cwd=directory,timeout=60,evidence_type='real Win32 sharing denial and simulated local calendar dates',
            required_output=(b'0 failures',))

rc5_preview=cache/'test_rc5_preview_native.exe'
preview_wrappers=['-Wl,--wrap='+name for name in (
    'UiFitSettingLine','UiRoleText','PlatAcquireTarget','PlatShowCursor','PlatFocused','MakeFootstepNoise')]
if objects_ok and run([GCC,'tests/test_rc5_preview_native.c',*objects,*flags,*preview_wrappers,*libs,'-o',rc5_preview],
                      label='compile native skill synthesis production comparison'):
    with tempfile.TemporaryDirectory(prefix='native-rc5-preview-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([rc5_preview],env,label='native skill preview production movement, resource ticks and bilingual rendering',
            cwd=directory,timeout=80,evidence_type='4 actual roles x 3 difficulties, real frame logic, 3 sizes x 2 languages',
            required_output=(b'0 failures',))

rhythm_start=cache/'test_rhythm_startup_native.exe'
rhythm_wrappers=['-Wl,--wrap='+name for name in (
    'PlatFocused','PlatKeyDown','PlatShowCursor','MusicPrepareForCalibration',
    'MusicSeekSeconds','MusicCurrentScene','AudioOutputLatencySeconds')]
if objects_ok and run([GCC,'tests/test_rhythm_startup_native.c',*objects,*flags,*rhythm_wrappers,*libs,'-o',rhythm_start],
                      label='compile native rhythm startup timing'):
    with tempfile.TemporaryDirectory(prefix='native-rhythm-start-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([rhythm_start],env,label='native rhythm startup, score clock and acceleration invariants',
            cwd=directory,timeout=60,evidence_type='actual UI input/score logic, modeled audio seek and host latency',
            required_output=(b'0 failures',))

# Remaining-plan completion contracts. Link the exact production objects;
# preserve each native test's independent isolated profile and actual inputs.
cover_wrappers=['PlatShowCursor','PlatSetCapture','PlatSetCursorPos','PlatFocused']
completion_specs=[
    ('preview260_integration',cover_wrappers,240,b'failures=0','48 maps, relays, annex booth, seal, disk resume and one-time field order settlement'),
    ('alcove_interaction',cover_wrappers,90,b'0 failed','actual E interaction and markers 0/256/257/258/259'),
    ('dense_layout',cover_wrappers+['SpatialLayoutApplyEndlessAnomalies'],300,b'failures=0','72 actual paired generated floors, physical walking and old/new save/continue'),
    ('dense_endless',cover_wrappers+['SpatialLayoutApplyEndlessAnomalies'],300,b'48 probes, 0 failures','48 anomaly/boon cases; actual MUTE stems additionally covered by completion menu/MUTE'),
    ('completion_modes',['DailySeedToday','PlatFocused','PlatMinimized','PlatKeyDown','PlatShowCursor'],95,b'failures=0','actual story/campaign/daily entry, input, save and actor ticks; date/positions controlled'),
]
for name,wrappers,deadline,receipt,evidence in completion_specs:
    exe=cache/('test_'+name+'_native.exe')
    if objects_ok and run([GCC,'tests/test_'+name+'_native.c',*objects,*flags,
                           *['-Wl,--wrap='+key for key in wrappers],*libs,'-o',exe],
                          label='compile completion '+name):
        with tempfile.TemporaryDirectory(prefix='completion-'+name+'-',dir=cache) as parent:
            directory,env=plan20_env(Path(parent),'off')
            env.update(APPDATA=str(directory),LOCALAPPDATA=str(directory),TEMP=str(directory),TMP=str(directory))
            run([exe],env,label='completion '+name,cwd=directory,timeout=deadline,evidence_type=evidence,
                required_output=(receipt,))

# Isolate all three independent save runs. The cold processes within each
# pair must see exactly the same scratch files, never the owner's profile.
dossier_live=cache/'test_dossier_live_native.exe'
if objects_ok and run([GCC,'tests/test_dossier_live_native.c',*objects,*flags,*libs,'-o',dossier_live],
                      label='compile completion dossier live/save'):
    for phases in (('logic',),('write','read','future-file'),('legacy-write','legacy-read')):
        with tempfile.TemporaryDirectory(prefix='completion-dossier-',dir=cache) as parent:
            directory,env=plan20_env(Path(parent),'off')
            env.update(CANITY_QA_DOSSIER='1',CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='0',
                       APPDATA=str(directory),LOCALAPPDATA=str(directory),TEMP=str(directory),TMP=str(directory))
            for phase in phases:
                run([dossier_live,phase],env,label='completion dossier '+phase,cwd=directory,timeout=100,
                    evidence_type='real actor observations/counters, cold durable sidecar, future schema refusal and legacy saves',
                    required_output=(('actor focused '+phase+':').encode('ascii'),))

# Actual authored sound routing with no audio device and six genuine isolated
# save fixtures for the WebAudio follow-up. Publish a fresh manifest only when
# the native run and all six saves succeed; do not reuse stale artifacts.
menu_mute=cache/'test_completion_menu_mute_native.exe'
mute_manifest=cache/'completion-mute-fixtures.json'
mute_manifest.unlink(missing_ok=True)
if objects_ok and run([GCC,'tests/test_completion_menu_mute_native.c',*objects,res_o,*flags,
                       *['-Wl,--wrap='+key for key in ('MusicSetRoomAmbienceMuted','MusicMoodPublish','PlaySfx','AudioPlayWorld')],
                       *libs,'-o',menu_mute],label='compile completion menu/MUTE'):
    with tempfile.TemporaryDirectory(prefix='completion-menu-mute-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        fixture_dir=Path(tempfile.mkdtemp(prefix='completion-mute-fixtures-',dir=cache))
        env.update(CANITY_QA_MUTE_SAVE_DIR=str(fixture_dir),APPDATA=str(directory),LOCALAPPDATA=str(directory),
                   TEMP=str(directory),TMP=str(directory))
        if run([menu_mute],env,label='completion menu/MUTE',cwd=directory,timeout=95,
               evidence_type='actual MusicGameFrame, five distinct cue onsets, two-level MUTE route/stems, event warning and 6 genuine saves',
               required_output=(b'Completion menu/MUTE',)):
            required={f'{floor}-{mode}.sav' for floor in (11,36) for mode in ('open','mute','crisis')}
            paths={f.name:f for f in fixture_dir.glob('*.sav') if f.is_file() and f.stat().st_size>0}
            ok=set(paths)==required
            results.append(dict(stage='completion WebAudio genuine save fixtures',returncode=0 if ok else 1,
                                seconds=0,evidence_type='six synthetic SaveGame snapshots; native authored route state for Web'))
            if ok:
                mute_manifest.write_text(json.dumps(dict(directory=str(fixture_dir),source_inputs_sha256=inputs_digest(root,sources),
                    validation_inputs_sha256=validation_digest(root),fixtures={n:file_digest(paths[n]) for n in sorted(paths)}),indent=2),encoding='utf-8')

# Actual seven-theme fixture scenes + observed archive model/audio/glyph UI
# under both real native renderer routes. CPU exports genuine isolated saves
# for the Web input and calibration regressions; only this invocation's files
# qualify for the linked browser gate.
rooms_manifest=cache/'completion-rooms-fixtures.json'
rooms_manifest.unlink(missing_ok=True)
if objects_ok and resources_ok:
    completion_sha=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()
    room_out=Path(tempfile.mkdtemp(prefix='completion-rooms-fixtures-',dir=cache))
    room_results=[]
    combine_label='Combine (D3D11 WARP software)' if os.environ.get('CANITY_TEST_D3D_WARP')=='1' else 'Combine (hardware)'
    for gpu in (0,1):
        room_results.append(run([sys.executable,'-X','utf8','tools/run_completion_rooms.py','--root',root,
                                 '--out',room_out,'--sha',completion_sha,'--gpu',str(gpu)],
                                label='completion actual rooms/archive '+(combine_label if gpu else 'CPU'),
                                cwd=root,timeout=600,evidence_type='real generated 7 themes x 3 scene classes, EN/ZH archive mesh/rotation/voice/glyphs',
                                required_output=(b'runs failures 0',)))
    if all(room_results):
        base=room_out/completion_sha[:12]
        room_cases={f'dense-0/material{m}-kind{k}.sav' for m in range(7) for k in range(3)}
        room_cases.update('archive-%d-0/archive-profile.sav'%z for z in (0,1))
        room_paths={name:base/name for name in room_cases}
        ok=all(f.is_file() and f.stat().st_size>0 for f in room_paths.values())
        results.append(dict(stage='completion rooms Web genuine save fixtures',returncode=0 if ok else 1,
                            seconds=0,evidence_type='21 actual generated scene saves and two observed archive profiles'))
        if ok:
            rooms_manifest.write_text(json.dumps(dict(root=str(room_out),commit=completion_sha,
                source_inputs_sha256=inputs_digest(root,sources),validation_inputs_sha256=validation_digest(root),
                fixtures={name:file_digest(room_paths[name]) for name in sorted(room_paths)}),indent=2),encoding='utf-8')

trials=cache/'test_plan20_prototypes.exe'
trial_ok=objects_ok and run([GCC,'tests/plan20_prototypes_native.c',*objects,*flags,*libs,'-o',trials],
                            label='compile Plan20 runtime harness')
for arm in PLAN20_ARMS:
    label='plan20 runtime '+arm
    if not trial_ok:
        results.append(dict(stage=label,returncode=2,error='runtime harness unavailable'))
        continue
    with tempfile.TemporaryDirectory(prefix='p20-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),arm)
        run([trials,arm],env,label=label,timeout=60,cwd=directory,
            evidence_type='native full-game objects; controlled runtime; not a playthrough',arm_receipt=arm)

fixture_specs={
    'economy':(['src/economy.c','src/wallet.c','src/plan20_ledger.c','src/telemetry.c','src/config_256.c'],
               'native production accounting objects with synthetic gameplay inputs'),
    'ghost':(['src/domain/evolution/ghost_shift.c'],
             'native production ghost state machine; ownership and other-silence fixtures'),
}
for name,(keys,kind) in fixture_specs.items():
    exe=cache/('test_plan20_'+name+'_fixture.exe')
    ok=objects_ok and run([GCC,'tests/plan20_'+name+'_native.c',*(prod_obj[k] for k in keys),*flags,'-o',exe],
                          label='compile Plan20 '+name+' fixture')
    label='plan20 fixture '+name
    if not ok:
        results.append(dict(stage=label,returncode=2,error='fixture unavailable'))
        continue
    with tempfile.TemporaryDirectory(prefix='p20-fixture-',dir=cache) as parent:
        directory,env=plan20_env(Path(parent),'off')
        run([exe],env,label=label,timeout=60,cwd=directory,evidence_type=kind)

run([sys.executable,'-X','utf8','-m','unittest','discover','-s','tools/tests','-p','test_*.py'],label='maintenance tool regressions')

for script in ('partition_check.py','content_check.py','skill_layout_check.py','hotkey_check.py','stub_scan.py'):
    run([sys.executable,'-X','utf8','tools/'+script],label=script)
finish()
