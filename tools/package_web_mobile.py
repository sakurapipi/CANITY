"""Extract the browser/touch distribution from the latest local playable package."""
from pathlib import Path
import hashlib
import json
import shutil
from zipfile import ZipFile, ZIP_DEFLATED

ROOT=Path(__file__).resolve().parents[1]

REQUIRED_WEB_FILES = ('index.html', 'index.js', 'index.wasm')


def require_web_package(package, source_info):
    if source_info.get('web_included') is not True:
        raise SystemExit('Latest package is Windows-only. Repackage with --include-web first.')
    web_hashes = source_info.get('web_sha256')
    for name in REQUIRED_WEB_FILES:
        candidate = package/name
        if (not isinstance(web_hashes, dict) or not candidate.is_file() or
                hashlib.sha256(candidate.read_bytes()).hexdigest() != web_hashes.get(name)):
            raise SystemExit('Latest package is missing a current web asset: ' + name)
    missing_music = [scene for scene in ('menu', 'explore', 'chase', 'safe', 'victory', 'defeat')
                     if not (package/'music'/f'{scene}.mp3').is_file()]
    if missing_music:
        raise SystemExit('Latest package is missing required browser music: ' + ', '.join(missing_music))


def main():
    package=Path((ROOT/'work/latest_playable_path.txt').read_text(encoding='utf-8').strip())
    receipt = package.with_name(package.name+'_QA')/'build-info.json'
    if not receipt.is_file():
        receipt = package/'build-info.json'  # packages made before 2.5.9
    source_info=json.loads(receipt.read_text(encoding='utf-8'))
    notes=source_info.get('handoff','')
    if not notes or Path(notes).name!=notes:
        raise SystemExit('Latest package must declare a local handoff filename.')
    require_web_package(package, source_info)
    target=package.parent/(package.name+'_网页手机版')
    target.mkdir(exist_ok=False)
    for name in ('index.html','index.js','index.wasm','music','LICENSE','OFL-NotoSansSC.txt','minimp3-LICENSE.txt',notes):
        src=package/name
        if src.is_dir(): shutil.copytree(src,target/name)
        elif src.is_file(): shutil.copy2(src,target/name)
    info=source_info
    (target/'使用说明.txt').write_text(
        f'CANITY {info["game_version"]} 网页触控版\n\n'
        '在本目录使用 HTTP 静态服务器打开 index.html；保留 index.js、index.wasm 和 music/。\n'
        '手机使用同一网络访问主机地址，推荐横屏。此包不是 Android/iOS 安装包。\n'
        '原包的 Windows 运行和验收结果不代表网页或实体手机已验收。\n', encoding='utf-8-sig')
    manifest={k:info[k] for k in ('built_at','source','source_tree_sha256','save_version','game_version','map_size','container_slots','sprite_capacity')}
    manifest['platform']='web/mobile touch'
    manifest['game_launched']=False
    manifest['acceptance_tests_run']=False
    manifest['acceptance_verdict']='not_run'
    manifest['assets_sha256']={p.relative_to(target).as_posix():hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(target.rglob('*')) if p.is_file()}
    qa=target.with_name(target.name+'_QA')
    qa.mkdir(exist_ok=False)
    (qa/'build-info.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    archive=target.parent/(target.name+'.zip')
    with ZipFile(archive,'x',compression=ZIP_DEFLATED,compresslevel=6) as z:
        for p in sorted(target.rglob('*')):
            if p.is_file(): z.write(p,target.name+'/'+p.relative_to(target).as_posix())
    print(target)
    print(archive)

if __name__=='__main__': main()
