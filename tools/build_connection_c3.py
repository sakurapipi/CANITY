"""Build script for CANITY 2.6.0 Connection - Round C3 (Online + LAN Client & Dedicated Server).

Compiles the Connection C3 Windows x64 client (CPU + D3D11 Combine + LAN + Online
regional directory, room codes, dedicated handshake & authenticated transport) and the
headless authoritative server binary (--online-server / --lan-host / --c1-demo).
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
OUT_DIR = ROOT.parent / "builds" / "C3"
CACHE = ROOT / "work" / "c3-build"
CACHE.mkdir(parents=True, exist_ok=True)
OUT_DIR.mkdir(parents=True, exist_ok=True)

sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "l10n"))
from build_sources import game_sources
from ensure_volume_shader import ensure_volume_shader
from cjk_coverage import verify as verify_cjk_coverage


def find_tool(env_name, exe_name):
    v = os.environ.get(env_name)
    if v and Path(v).is_file():
        return v
    w = shutil.which(exe_name)
    if w:
        return w
    candidate = Path.home() / "tools" / "w64devkit" / "w64devkit" / "bin" / f"{exe_name}.exe"
    if candidate.is_file():
        return str(candidate)
    raise SystemExit(f"ERROR: cannot locate {exe_name}; set {env_name} or add to PATH")


GCC = find_tool("CANITY_GCC", "gcc")
WINDRES = find_tool("CANITY_WINDRES", "windres")


def run_cmd(cmd, label):
    t0 = time.monotonic()
    p = subprocess.run([str(x) for x in cmd], cwd=str(ROOT), stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    dt = time.monotonic() - t0
    if p.returncode != 0:
        print(f"[FAIL] {label} ({dt:.2f}s):\n" + p.stdout.decode("utf-8", errors="replace"), flush=True)
        return False
    return True


def sha256_file(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def main():
    t_start = time.monotonic()
    print("=== CANITY 2.6.0 Connection C3 (Online + LAN) Build ===")
    print(f"Worktree : {ROOT}")
    print(f"Output   : {OUT_DIR}")
    print(f"GCC      : {GCC}")

    if not verify_cjk_coverage(ROOT):
        raise SystemExit("ERROR: CJK glyph atlas coverage check failed!")
    ensure_volume_shader(ROOT)

    # 1. Resources
    res_o = CACHE / "canity_c3_res.o"
    if not run_cmd([WINDRES, ROOT / "res" / "canity.rc", "-O", "coff", "-o", res_o], "windres"):
        raise SystemExit(1)

    # 2. Collect unified client + server source sets
    client_srcs = game_sources(ROOT, "win32")
    server_srcs = game_sources(ROOT, "server")
    all_srcs = sorted(set(client_srcs) | set(server_srcs))

    flags = ["-Iinclude", "-std=c99", "-O2", "-Wall", "-Wextra", "-Werror", "-DCANITY_CONNECTION_C3=1"]

    jobs = min(os.cpu_count() or 4, 8)
    print(f"Compiling {len(all_srcs)} C99 translation units with {jobs} threads...", flush=True)

    header_mtime = max(p.stat().st_mtime for p in (ROOT / "include").rglob("*.h"))
    obj_map = {}

    def compile_one(src):
        rel = src.relative_to(ROOT).as_posix()
        obj = CACHE / (rel.replace("/", "_") + ".o")
        need_mtime = max(src.stat().st_mtime, header_mtime)
        if obj.exists() and obj.stat().st_mtime >= need_mtime:
            return rel, obj, True
        cmd = [GCC, "-c", src, *flags, "-o", obj]
        ok = run_cmd(cmd, f"cc {rel}")
        return rel, obj, ok

    ok_all = True
    with ThreadPoolExecutor(max_workers=jobs) as pool:
        for rel, obj, ok in pool.map(compile_one, all_srcs):
            if not ok:
                ok_all = False
            obj_map[rel] = obj

    if not ok_all:
        raise SystemExit("ERROR: Compilation failed.")

    # 3. Link Windows x64 Client (CPU + D3D11 Combine + LAN + Online)
    client_objs = [obj_map[s.relative_to(ROOT).as_posix()] for s in client_srcs]
    client_exe = OUT_DIR / "CANITY_2.6_Connection_C3.exe"
    client_libs = ["-lgdi32", "-luser32", "-lwinmm", "-lws2_32"]
    print(f"Linking Client -> {client_exe.name} ...", flush=True)
    if not run_cmd([GCC, *client_objs, res_o, *client_libs, "-mwindows", "-o", client_exe], "link client"):
        raise SystemExit(1)

    # 4. Link Headless Authoritative Online Directory + Dedicated Server
    server_objs = [obj_map[s.relative_to(ROOT).as_posix()] for s in server_srcs]
    server_exe = OUT_DIR / "canity_connection_server_c3.exe"
    server_wraps = (
        "-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,"
        "--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld"
    )
    server_libs = ["-lgdi32", "-luser32", "-lwinmm", "-lws2_32", "-lm"]
    print(f"Linking Headless Online/LAN Server -> {server_exe.name} ...", flush=True)
    if not run_cmd([GCC, *server_objs, server_wraps, *server_libs, "-o", server_exe], "link server"):
        raise SystemExit(1)

    # Copy external music folder beside client EXE
    music_src = ROOT / "music"
    music_dst = OUT_DIR / "music"
    if music_src.is_dir():
        if music_dst.exists():
            shutil.rmtree(music_dst)
        shutil.copytree(music_src, music_dst)

    manifest = {
        "round": "C3",
        "version": "2.6.0-connection-c3",
        "built_at": time.strftime("%Y-%m-%dT%H:%M:%S"),
        "compile_flags": flags,
        "translation_units": len(all_srcs),
        "artifacts": [
            {"path": client_exe.name, "size": client_exe.stat().st_size, "sha256": sha256_file(client_exe)},
            {"path": server_exe.name, "size": server_exe.stat().st_size, "sha256": sha256_file(server_exe)},
        ],
    }
    (OUT_DIR / "c3_build_manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    elapsed = time.monotonic() - t_start
    print(f"=== C3 BUILD PASS ({elapsed:.2f}s) ===", flush=True)
    for a in manifest["artifacts"]:
        print(f"  {a['path']}: {a['size']:,} B  sha256={a['sha256'][:16]}...", flush=True)


if __name__ == "__main__":
    main()
