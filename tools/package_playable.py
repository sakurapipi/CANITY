"""Package an already compiled local game; does not run it, test it or push git.

Default package is Lite: copy canity.exe + external music/ (MP3, chart, manifest).
For a Full single EXE, first build with build_validate.py --embed-music, then
pass --single-exe --embed-music.

python tools/build_validate.py --build-only
python tools/build_web.py                 # optional browser build
python tools/package_playable.py --include-web
"""
from pathlib import Path
from datetime import datetime
import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
from zipfile import ZipFile, ZIP_DEFLATED

from build_sources import game_sources
from build_cache import (file_digest, include_digest, is_validation_input, native_resource_digest,
                         validation_digest, validation_input_paths)
from run_plan20_trials import ARMS

ROOT = Path(__file__).resolve().parents[1]
SCENES = ('menu', 'explore', 'chase', 'safe', 'victory', 'defeat')



def source_file_hashes(root):
    """Raw checkout bytes and a CRLF-neutral digest of the same text inventory."""
    raw, lf = {}, {}
    for directory in ('src', 'include', 'tools', 'tests', 'l10n', 'third_party'):
        for path in sorted((root/directory).rglob('*')):
            if path.is_file() and path.suffix in ('.c', '.h', '.inc', '.py', '.tsv', '.json'):
                name = path.relative_to(root).as_posix()
                data = path.read_bytes()
                raw[name] = hashlib.sha256(data).hexdigest()
                lf[name] = hashlib.sha256(data.replace(b'\r\n', b'\n')).hexdigest()
    return raw, lf


def source_tree_digest(files):
    canonical = json.dumps(files, sort_keys=True, separators=(',', ':')).encode('utf-8')
    return hashlib.sha256(canonical).hexdigest()


def write_windows_launcher(path):
    # Never choose/create a profile here. Direct and BAT starts must exercise
    # precisely the same native default or caller-supplied CANITY_DATA_DIR.
    path.write_bytes(('@echo off\r\nsetlocal\r\n'
                      'if not defined CANITY_MUSIC set "CANITY_MUSIC=files"\r\n'
                      'start "" /wait "%~dp0canity.exe"\r\n'
                      'exit /b %errorlevel%\r\n').encode('ascii'))


def write_renewal_launcher(path, mode=None, profile_name="CANITY-253-Renewal-Local"):
    """Local candidate only. Never share preview or retail saves by default."""
    lines = ['@echo off', 'setlocal', 'if not defined LOCALAPPDATA exit /b 1',
             f'if not defined CANITY_DATA_DIR set "CANITY_DATA_DIR=%LOCALAPPDATA%\\{profile_name}"',
             'set "CANITY_DATA_DIR_AUTO=0"', 'set "CANITY_DEPTH_LOCAL=1"',
             'set "CANITY_PLAN20_PROFILE=0"',
             'if not exist "%CANITY_DATA_DIR%\\" mkdir "%CANITY_DATA_DIR%"',
             'if not exist "%CANITY_DATA_DIR%\\" exit /b 1']
    if mode:
        lines.append(f'set "CANITY_DEPTH_MODE={mode}"')
    lines += ['start "" /D "%~dp0." "%~dp0canity.exe"', 'exit /b %errorlevel%']
    path.write_bytes(('\r\n'.join(lines)+'\r\n').encode('ascii'))


def windows_instructions(version, save_version, single_exe, web, acceptance, focused):
    # QA and validation metadata remain in the sibling archive only.
    lines = [f'CANITY v{version}（存档格式 v{save_version}）', '',
             '请完整解压，再启动 canity.exe。',
             '音乐已嵌入主程序。' if single_exe else '请保留 music 文件夹和其他随包文件。',
             r'默认存档目录为 %LOCALAPPDATA%\CANITY\saves。自定义 CANITY_DATA_DIR 优先。']
    if not single_exe:
        lines.append('开始游戏.bat、纯CPU启动.cmd 和 GPU Combine 启动.cmd 与直接启动共用同一套存档。')
    lines += ['', '旧启动器存档',
              r'旧版渲染启动器可能把存档保存在 %LOCALAPPDATA%\CANITY-2.53-Local。',
              '使用默认目录启动时，发现可导入的旧存档会提示选择。确认后先备份，再复制到空槽，保留原档。',
              '选择“否”跳过，选择“取消”下次再询问。需要重新查看时，在游戏目录运行 canity.exe --recover-253。',
              '没有空槽时不会覆盖进度。请先备份。可在设置中切换存档槽。']
    if web:
        lines += ['', '附加网页版可通过 HTTP 打开 index.html，请保留 index.js、index.wasm 和 music 文件夹。']
    return '\n'.join(lines) + '\n'


def strip_reproducibly(strip, exe):
    # MinGW strip rewrites the COFF timestamp with wall time, so even a second
    # pack of the exact same tested executable otherwise invalidates its receipt.
    with exe.open('rb') as f:
        if f.read(2) != b'MZ':
            raise SystemExit('Not a Windows executable.')
        f.seek(60); offset, = struct.unpack('<I', f.read(4)); f.seek(offset)
        if f.read(4) != b'PE\0\0':
            raise SystemExit('Not a Windows PE file.')
        f.seek(4, 1); timestamp, = struct.unpack('<I', f.read(4))
    subprocess.run([str(strip), '--strip-unneeded', str(exe)], check=True,
                   env=dict(os.environ, SOURCE_DATE_EPOCH=str(timestamp)))


def require_current_native_resources(root, profile):
    resources = profile.get('resources')
    if (not isinstance(resources, dict) or type(resources.get('embed_music')) is not bool or
            resources.get('inputs') != native_resource_digest(root, resources['embed_music'])):
        raise SystemExit('Native resources changed or were not recorded; rebuild before packaging.')


def require_embedded_music(profile, binary, tracks):
    # Do not treat the command-line switch as proof. The profile records the
    # windres build mode; checking the payloads also catches a stale Lite EXE.
    if (profile.get('resources') or {}).get('embed_music') is not True:
        raise SystemExit('Full package requires an embedded-music build; rebuild with --embed-music.')
    image = binary.read_bytes()
    for track in tracks:
        data = track.read_bytes()
        if not data or data not in image:
            raise SystemExit('Full executable is missing the current music payload: ' + track.name)


def copy_external_music(folder, needed, single_exe, include_web):
    # Web Music fetches these URLs even when the native EXE embeds its own set.
    if single_exe and not include_web:
        return
    music = folder/'music'
    music.mkdir()
    for path in needed:
        shutil.copy2(path, music/path.name)


def copy_focused_evidence(root, folder, stages):
    rows = []
    source_dir = (root / 'work/codex-build').resolve()
    for index, stage in enumerate(stages):
        if not stage['stage'].startswith('plan20 '):
            continue
        src = (root / stage['log']).resolve()
        if src.parent != source_dir or not re.fullmatch(r'validation-\d+\.log', src.name):
            raise SystemExit('Unexpected Plan 2.0 log path: ' + stage['stage'])
        dst = folder / 'evidence' / f'plan20-{index:03}.log'
        dst.parent.mkdir(exist_ok=True)
        shutil.copyfile(src, dst)
        digest = file_digest(dst)
        if stage.get('log_sha256') != digest:
            raise SystemExit('Plan 2.0 log missing its matching validation digest: ' + stage['stage'])
        rows.append(dict(stage=stage['stage'], evidence_type=stage['evidence_type'],
                         returncode=stage['returncode'], seconds=stage['seconds'],
                         log=dst.relative_to(folder).as_posix(), log_sha256=digest))
    if rows:
        (folder/'evidence/plan20.json').write_text(json.dumps({'runs':rows,
            'scope':'Executed native test processes, not interactive gameplay or balance approval.'},
            ensure_ascii=False, indent=2)+'\n', encoding='utf-8')
    return len(rows)


def require_focused_stages(stages):
    names = [s['stage'] for s in stages if s['stage'].startswith('plan20 ')]
    expected = {'plan20 runtime '+arm for arm in ARMS} | {'plan20 fixture economy', 'plan20 fixture ghost'}
    if not expected.issubset(names) or len(names) != len(set(names)):
        raise SystemExit('Incomplete or duplicated Plan 2.0 runs: ' + ', '.join(sorted(expected - set(names))))


def _matches_receipt_digest(value, expected):
    return isinstance(value, str) and isinstance(expected, str) and value.lower() == expected.lower()


def verified_window(acceptance, exe_hash, source_commit):
    if not acceptance or not acceptance.get('native_window_run'):
        return False
    proof = acceptance.get('native_window_evidence')
    if (acceptance['native_window_run'] is not True or not isinstance(proof, dict) or
            proof.get('native_window_run') is not True or
            not _matches_receipt_digest(proof.get('exe_sha256'), exe_hash)):
        raise SystemExit('Window receipt does not match this packaged EXE.')
    if source_commit and not _matches_receipt_digest(proof.get('source_commit'), source_commit):
        raise SystemExit('Window receipt does not match this source commit.')
    return True


def verified_window_coverage(acceptance, exe_hash, source_commit, launcher_hash=None):
    """Label receipt scope, not interactive play or an independent attestation.

    Older receipts only bind the binary/commit. Entry schema 1 adds a fresh
    observed process ID and nonempty window title per entry, and the exact BAT
    hash when an observed launch used it. The smoke runner observes Windows;
    packaging validates the resulting claims against the artifacts it writes.
    """
    proof = (acceptance or {}).get('native_window_evidence')
    has_entry_schema = isinstance(proof, dict) and 'entry_schema' in proof
    if not verified_window(acceptance, exe_hash, source_commit):
        if has_entry_schema:
            raise SystemExit('Entrypoint receipt supplied without a successful native window run.')
        return 'not_run'
    if not has_entry_schema:
        return 'legacy_window_unscoped'
    if type(proof['entry_schema']) is not int or proof['entry_schema'] != 1:
        raise SystemExit('Unsupported native entrypoint receipt schema.')
    rows = proof.get('entries')
    if not isinstance(rows, list) or not 1 <= len(rows) <= 2:
        raise SystemExit('Expected one or two native entrypoint observations.')

    pids, entries = set(), set()
    for row in rows:
        if not isinstance(row, dict):
            raise SystemExit('Malformed native entrypoint observation.')
        entry, pid, title = row.get('entry'), row.get('pid'), row.get('window')
        if (entry not in ('direct', 'launcher') or entry in entries or
                type(pid) is not int or pid <= 0 or pid in pids or
                row.get('native_window_run') is not True or
                not isinstance(title, str) or not title.strip()):
            raise SystemExit('Missing, duplicate or invalid native entrypoint observation.')
        pids.add(pid)
        entries.add(entry)

    if 'direct' not in entries:
        raise SystemExit('Native entrypoint receipt must include direct EXE observation.')
    if 'launcher' in entries:
        if not _matches_receipt_digest(proof.get('launcher_sha256'), launcher_hash):
            raise SystemExit('Window receipt does not match this packaged BAT launcher.')
        return 'direct_exe_and_bat'
    return 'direct_exe'


def _git_bytes(root, *args):
    try:
        result = subprocess.run(['git', '--no-optional-locks', *args], cwd=root, capture_output=True, check=True)
    except (OSError, subprocess.CalledProcessError) as exc:
        raise SystemExit('Cannot verify the requested source commit in this checkout.') from exc
    return result.stdout


def _git_paths(output):
    return {os.fsdecode(name) for name in output.split(b'\0') if name}


def verify_source_commit(root, commit, packaged_paths=()):
    """An optional Git claim must match HEAD and its packaged/validated inputs."""
    if not commit:
        return False
    if not re.fullmatch(r'[0-9a-fA-F]{40}', commit):
        raise SystemExit('source commit must be a complete Git SHA')
    if _git_bytes(root, 'rev-parse', '--show-prefix').strip():
        raise SystemExit('Source commit must describe the package checkout root.')
    head = _git_bytes(root, 'rev-parse', '--verify', 'HEAD').decode('ascii').strip()
    if head != commit.lower():
        raise SystemExit('Requested source commit does not match this checkout HEAD.')

    repo = root.resolve()
    extras = set()
    for path in packaged_paths:
        try:
            relative = Path(os.path.abspath(path)).relative_to(repo)
            if path.is_file() and path.resolve() != repo/relative:
                raise ValueError('linked packaged input')
            extras.add(relative.as_posix())
        except ValueError as exc:
            if path.is_file():
                raise SystemExit('A packaged input is external or linked: ' + path.name) from exc
    current = {path.relative_to(root).as_posix() for path in validation_input_paths(root)}
    current.update(path for path in extras if (root/path).is_file())
    committed = _git_paths(_git_bytes(root, 'ls-tree', '-r', '-z', '--full-tree', '--name-only', head))
    tracked_changes = _git_paths(_git_bytes(root, 'diff', '--name-only', '-z', '--no-renames', head, '--'))
    drift = (current - committed) | {path for path in tracked_changes if path in extras or is_validation_input(path)}
    if drift:
        sample = ', '.join(sorted(drift)[:5])
        raise SystemExit('Packaged or validated inputs do not match the requested source commit: ' + sample)
    return True



def write_archive(folder, archive):
    with ZipFile(archive, 'x', compression=ZIP_DEFLATED, compresslevel=6) as output:
        for path in sorted(folder.rglob('*')):
            if path.is_file():
                output.write(path, folder.name+'/'+path.relative_to(folder).as_posix())


def main():
    version = re.search(r'^#define\s+CANITY_VERSION_STR\s+"([^"]+)"',
                        (ROOT/'include/common.h').read_text(encoding='utf-8-sig'), re.M)[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=Path.home()/'Desktop'/'GAME1')
    parser.add_argument('--local-renewal', action='store_true',
                        help='Write isolated local candidate launchers instead of retail/preview profile launchers.')
    parser.add_argument('--include-web', action='store_true')
    parser.add_argument('--single-exe', action='store_true',
                        help='Only for a Full build made with build_validate.py --embed-music')
    parser.add_argument('--embed-music', action='store_true',
                        help='Assert that the compiled EXE already embeds MP3 resources (Full build)')
    parser.add_argument('--label', default=f'CANITY_v{version}')
    parser.add_argument('--notes', type=Path, default=Path(f'docs/RELEASE-v{version}.md'))
    parser.add_argument("--acceptance-report", type=Path)
    parser.add_argument("--source-commit", default=os.environ.get("GITHUB_SHA"),
                        help="Require this Git HEAD and matching package inputs (defaults to GITHUB_SHA if set)")
    parser.add_argument('--local-horror2', action='store_true', help='Package the separately isolated second local candidate.')
    parser.add_argument('--local-horror3', action='store_true', help='Third independently isolated Windows candidate.')
    parser.add_argument('--local-horror4', action='store_true', help='Fourth independently isolated Windows candidate.')
    args = parser.parse_args()
    if sum((args.local_horror2,args.local_horror3,args.local_horror4)) > 1:
        parser.error('Select exactly one local Horror candidate.')
    if args.local_horror2 or args.local_horror3 or args.local_horror4:
        args.local_renewal = True
    profile_name = ('CANITY-253-Horror4-Local' if args.local_horror4 else
                    'CANITY-253-Horror3-Local' if args.local_horror3 else
                    'CANITY-253-Horror2-Local' if args.local_horror2 else 'CANITY-253-Renewal-Local')
    if args.single_exe and not args.embed_music:
        raise SystemExit('默认是 Lite 构建：EXE 不含 MP3，必须保留 music/ 目录。'
                         '只有用 build_validate.py --embed-music 重建后才可使用 --single-exe --embed-music。')
    static = [ROOT/relative for relative in ('LICENSE', 'l10n/OFL-NotoSansSC.txt', str(args.notes),
              'third_party/minimp3/minimp3-LICENSE.txt')]
    workflow_doc = ROOT/'docs/标准化创作工作流.md'
    binary = ROOT/'canity_verify.exe'
    profile_file = ROOT/'work/codex-build/compile-profile.json'
    if not binary.is_file() or not profile_file.is_file():
        raise SystemExit('先运行 build_validate.py --build-only，生成当前运行程序。')
    profile = json.loads(profile_file.read_text(encoding='utf-8'))
    isolated_259 = '-DCANITY_LOCAL_259_BETA=1' in profile.get('configuration',{}).get('flags',[])
    if isolated_259:
        if args.local_renewal or args.single_exe:
            parser.error('Beta uses its own isolated profile and the four standard launch methods.')
        profile_name = 'CANITY-259-Beta-Local'
    if not args.single_exe and not args.local_renewal:
        for name in ('纯CPU启动.cmd', 'GPU Combine 启动.cmd'):
            helper = ROOT/'tools/launch-depth'/name
            if not helper.is_file():
                raise SystemExit('Missing Windows launcher: '+name)
            static.append(helper)
    commit_verified = verify_source_commit(ROOT, args.source_commit, [*static, workflow_doc])
    acceptance = json.loads(args.acceptance_report.read_text(encoding="utf-8-sig")) if args.acceptance_report else None
    if args.acceptance_report:
        if not isinstance(acceptance,dict) or acceptance.get('validation_inputs_sha256') != validation_digest(ROOT):
            raise SystemExit('验证报告与当前源码、测试或工作流不匹配，请重新验证。')
        if (acceptance.get('build_only') is not False or acceptance.get('passed') is not True or
                not acceptance.get('stages') or any(s.get('returncode') != 0 for s in acceptance['stages'])):
            raise SystemExit('不能把仅编译或失败报告作为通过验收证据。')
        require_focused_stages(acceptance['stages'])
    has_local_default = '-DCANITY_LOCAL_RENEWAL=1' in profile.get('configuration',{}).get('flags',[])
    has_horror2_default = '-DCANITY_LOCAL_HORROR2=1' in profile.get('configuration',{}).get('flags',[])
    has_horror3_default = '-DCANITY_LOCAL_HORROR3=1' in profile.get('configuration',{}).get('flags',[])
    has_horror4_default = '-DCANITY_LOCAL_HORROR4=1' in profile.get('configuration',{}).get('flags',[])
    if has_horror4_default != args.local_horror4:
        raise SystemExit('Fourth-local-candidate profile mismatch: match --local-horror4 in build and package.')
    if has_horror3_default != args.local_horror3:
        raise SystemExit('Third-local-candidate profile mismatch: match --local-horror3 in build and package.')
    if has_horror2_default != args.local_horror2:
        raise SystemExit('Second-local-candidate profile mismatch: match --local-horror2 in build and package.')
    if has_local_default != (args.local_renewal or isolated_259):
        raise SystemExit('Candidate/retail profile mismatch: use the same --local-renewal flag to build and package.')
    if profile.get('configuration', {}).get('includes') != include_digest(ROOT):
        raise SystemExit('头文件已改变，请先重新编译再打包。')
    for source in game_sources(ROOT):
        key = source.relative_to(ROOT).as_posix()
        if profile.get('sources', {}).get(key) != file_digest(source):
            raise SystemExit('源码已改变，请先重新编译再打包：'+key)
    require_current_native_resources(ROOT, profile)
    needed = [ROOT/'music'/(scene+suffix)
              for scene in SCENES for suffix in ('.mp3', '.chart.json')]
    needed += [ROOT/'music/score-manifest.json']
    for path in needed:
        if not path.is_file():
            raise SystemExit('缺少运行资源，请先生成配乐并运行 tools/encode_music_mp3.py：'+str(path))
    if args.embed_music:
        require_embedded_music(profile, binary, [path for path in needed if path.suffix == '.mp3'])
    web_files = [ROOT/'web/dist'/name for name in ('index.html', 'index.js', 'index.wasm')]
    if args.include_web and not all(path.is_file() for path in web_files):
        raise SystemExit('缺少网页构建，请先运行 build_web.py。')
    stamp = datetime.now().strftime('%Y%m%d_%H%M%S')
    if any(c in args.label for c in ('/', '\\', ':')) or args.label in ('.', '..'):
        raise SystemExit('运行包名称不能包含路径。')
    folder = args.output/(args.label+'_'+stamp)
    folder.mkdir(parents=True, exist_ok=False)
    qa = folder.with_name(folder.name+'_QA')
    qa.mkdir(exist_ok=False)
    if workflow_doc.is_file():
        shutil.copy2(workflow_doc,qa/workflow_doc.name)
    shutil.copy2(binary, folder/'canity.exe')
    copy_external_music(folder, needed, args.single_exe, args.include_web)
    if args.include_web:
        for path in web_files:
            shutil.copy2(path, folder/path.name)
    for source in static:
        if source.is_file():
            shutil.copy2(source, folder/source.name)
    # For QA only. Import utilities must never ship in a player's archive.
    helpers = ('run_plan20_trials.py', 'import_plan20_profile.py')
    if all((ROOT/'tools'/name).is_file() for name in helpers):
        (qa/'tools').mkdir()
        for name in helpers:
            shutil.copy2(ROOT/'tools'/name, qa/'tools'/name)
    compiler = os.environ.get('CANITY_GCC') or profile.get('configuration', {}).get('compiler', {}).get('path') or shutil.which('gcc')
    runtime = []
    strip = Path(compiler).resolve().parent/'strip.exe' if compiler else None
    if not strip or not strip.is_file():
        raise SystemExit('Windows release packaging requires strip.exe alongside the compiler.')
    strip_reproducibly(strip, folder/'canity.exe')
    exe_hash = file_digest(folder/'canity.exe')
    if compiler:
        compiler_bin = Path(compiler).resolve().parent
        objdump = compiler_bin/'objdump.exe'
        if objdump.is_file():
            result = subprocess.run([str(objdump), '-p', str(binary)], capture_output=True,
                                    text=True, encoding='utf-8', errors='replace', check=True)
            pending = re.findall(r'DLL Name:\s*(\S+)', result.stdout)
            seen = set()
            while pending:
                name = pending.pop()
                if name.lower() in seen:
                    continue
                seen.add(name.lower())
                dll = compiler_bin/name
                if not dll.is_file():
                    continue  # Windows system DLLs are supplied by Windows.
                shutil.copy2(dll, folder/name)
                runtime.append(name)
                result = subprocess.run([str(objdump), '-p', str(dll)], capture_output=True,
                                        text=True, encoding='utf-8', errors='replace', check=True)
                pending.extend(re.findall(r'DLL Name:\s*(\S+)', result.stdout))
    launcher_hash = None
    if not args.single_exe:
        launcher = folder/'开始游戏.bat'
        if args.local_renewal:
            write_renewal_launcher(launcher,profile_name=profile_name)
            write_renewal_launcher(folder/'Local-CPU.cmd','cpu',profile_name)
            write_renewal_launcher(folder/'Local-Combine.cmd','combine',profile_name)
        else:
            write_windows_launcher(launcher)
        launcher_hash = file_digest(launcher)
    native_window_coverage = verified_window_coverage(acceptance, exe_hash, args.source_commit, launcher_hash)
    save_header = (ROOT/'include/save.h').read_text(encoding='utf-8-sig')
    save_version = int(re.search(r'^#define\s+SAVE_VERSION\s+(\d+)', save_header, re.M)[1])
    focused = 0
    if acceptance:
        shutil.copy2(args.acceptance_report,qa/'验收摘要.json')
        focused = copy_focused_evidence(ROOT,qa,acceptance['stages'])
    instructions = windows_instructions(version,save_version,args.single_exe,args.include_web,acceptance,focused)
    if args.local_renewal:
        instructions = ('本地独立翻新版（不是 GitHub 新发行版）\n'
                        '请双击 开始游戏.bat，或选择 Local-CPU.cmd / Local-Combine.cmd。\n'
                        '这三个入口默认使用独立测试存档：%LOCALAPPDATA%\\CANITY-253-Renewal-Local。'
                        '直接运行本地候选 EXE 也默认使用同一独立目录。原正式版与旧预览版存档不受影响。\n'
                        '新配置首选 GPU；硬件不支持可回退。用设置中的实际输出状态核实，不只看选择项。\n'
                        '自动回归与专项结果不等于真人完整通关。详见随包本地说明。\n')
    if args.local_horror2 or args.local_horror3 or args.local_horror4:
        instructions = instructions.replace('CANITY-253-Renewal-Local',profile_name)
    if isolated_259:
        instructions = (f'CANITY {version} 本地候选版\n'
                        '完整解压，保留 music 文件夹。直接启动或通过 BAT、CPU、GPU 三个入口均使用同一候选档。\n'
                        f'默认位置为 %LOCALAPPDATA%\\{profile_name}，显式 CANITY_DATA_DIR 优先。\n'
                        '候选版不自动导入旧档，不参与正式档同步。\n')
    (folder/'运行说明.txt').write_text(instructions,encoding='utf-8-sig')
    source_hashes, source_lf_hashes = source_file_hashes(ROOT)
    manifest = {'built_at':datetime.now().isoformat(timespec='seconds'),
                'source':('commit '+args.source_commit) if args.source_commit else 'local working tree; no commit attached',
                'source_git_commit':args.source_commit, 'source_git_verified':commit_verified,
                'source_git_verification_scope':'packaged_and_validation_inputs' if commit_verified else None,
                'save_version':save_version,
                'local_profile':profile_name if args.local_renewal or isolated_259 else None,
                'game_version':version, 'handoff':args.notes.name,
                'map_size':[36,36], 'container_slots':12, 'sprite_capacity':64,
                # Preserve the byte-exact historical receipt; the additional
                # source digest is reproducible across CRLF/LF checkouts.
                'source_tree_sha256':source_tree_digest(source_hashes),
                'source_tree_lf_sha256':source_tree_digest(source_lf_hashes),
                'source_tree_lf_schema':'sha256-file-map-crlf-to-lf-v1',
                'exe_sha256':exe_hash, 'runtime_dlls':runtime,
                'windows_compiled':True, 'web_included':args.include_web,
                'web_sha256':{p.name:file_digest(p) for p in web_files} if args.include_web else {},
                'game_launched':native_window_coverage != 'not_run',
                'native_window_coverage':native_window_coverage, 'acceptance_tests_run':bool(acceptance),
                'acceptance_verdict':'AUTOMATED_PASS; interactive gameplay not implied' if acceptance else 'not_run',
                'plan20_native_runs':focused,
                'plan20_report_sha256':file_digest(qa/'evidence/plan20.json') if focused else None,
                'acceptance_report_sha256':file_digest(args.acceptance_report) if acceptance else None,
                'files':source_hashes}
    archive = folder.parent/(folder.name+'.zip')
    write_archive(folder,archive)
    manifest['player_zip_sha256'] = file_digest(archive)
    (qa/'build-info.json').write_text(json.dumps(manifest, ensure_ascii=False, indent=2)+'\n',encoding='utf-8')
    qa_archive = qa.parent/(qa.name+'.zip')
    write_archive(qa,qa_archive)
    print('QA:',qa_archive)
    latest = ROOT/'work/latest_playable_path.txt'
    latest.parent.mkdir(parents=True, exist_ok=True)
    latest.write_text(str(folder.resolve()), encoding='utf-8')
    print(folder)
    print(archive)
    print('ZIP %.1f MB'%(archive.stat().st_size/1024**2))


if __name__ == '__main__':
    main()
