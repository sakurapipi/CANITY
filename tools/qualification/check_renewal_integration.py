"""Validate the unshortened bilingual guide and both native renderers without taking the desktop.

After python tools/build_validate.py, run:
python tools/qualification/check_renewal_integration.py C:/temp/canity-evidence-new
The destination must not exist. No saves or preferences outside that directory are read.
Unmocked GPU coverage requires compatible D3D11 hardware. Captures are PPM, not a playthrough.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from build_sources import game_sources


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("out", type=Path)
    args = ap.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    profile = json.loads((ROOT / "work/codex-build/compile-profile.json").read_text(encoding="utf-8"))
    gcc = os.environ.get("CANITY_GCC") or shutil.which("gcc") or profile["configuration"]["compiler"]["path"]
    sources = game_sources(ROOT)
    env = dict(os.environ, CANITY_DATA_DIR_AUTO="0", CANITY_DEPTH_LOCAL="1",
               CANITY_DEPTH_MODE="combine", CANITY_PLAN20_PROFILE="0")
    env["PATH"] = str(Path(gcc).parent) + os.pathsep + env.get("PATH", "")
    data = out / "depth-test-independent"
    data.mkdir()
    env["CANITY_DATA_DIR"] = str(data)
    manifest = {"scope": "production logic/render paths under controlled inputs; not full playthrough",
                "commit": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
                "reports": {}, "images": {}}

    def run_logged(command, cwd, log, run_env):
        proc = subprocess.run(command, cwd=cwd, env=run_env, capture_output=True, timeout=180)
        log.write_bytes(proc.stdout + proc.stderr)
        proc.check_returncode()

    for test in ("renewal_guide_native", "volume_native", "volume_gallery"):
        target = out / test
        target.mkdir()
        objs = [ROOT / "work/codex-build" / (p.relative_to(ROOT).as_posix().replace("/", "_") + ".o")
                for p in sources if not (test == "volume_gallery" and p == ROOT / "src/render.c")]
        exe = target / "test.exe"
        cmd = [gcc, "-Iinclude", "-std=c99", "-Wall", "-Wextra", "-Werror", "-O2",
               ROOT / "tests" / f"test_{test}.c", *objs, ROOT / "res/canity_res.o",
               "-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos",
               "-lgdi32", "-luser32", "-lwinmm", "-o", exe]
        run_logged(cmd, ROOT, target / "compile.log", env)
        if test == "renewal_guide_native":
            for lang in ("en", "zh"):
                isolated = target / f"renewal-guide-fixture-{lang}"
                isolated.mkdir()
                fake = dict(env, LOCALAPPDATA=str(isolated), APPDATA=str(isolated), CANITY_DATA_DIR=str(isolated))
                run_logged([exe, lang], isolated, target / f"{lang}.log", fake)
            continue
        run_logged([exe], target, target / "checks.log", env)
        images = sorted(target.glob("*.ppm"))
        count = 80 if test == "volume_gallery" else 20
        if len(images) != count:
            raise SystemExit(f"{test}: expected {count} image receipts, got {len(images)}")
        for image in images:
            manifest["images"][image.relative_to(out).as_posix()] = hashlib.sha256(image.read_bytes()).hexdigest()
    for log in sorted(out.rglob("*.log")):
        manifest["reports"][log.relative_to(out).as_posix()] = hashlib.sha256(log.read_bytes()).hexdigest()
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print(f"PASS controlled bilingual 20-step guide, one-time award, both renderers, {len(manifest['images'])} images")


if __name__ == "__main__":
    main()
