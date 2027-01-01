"""Build & Package script for CANITY 2.6.0 Connection - Final Release Candidate / Official Package.

Compiles the complete Windows x64 client & headless server with -DCANITY_CONNECTION_FINAL=1
(zero warnings under -std=c99 -O2 -Wall -Wextra -Werror), validates CJK glyph coverage,
assembles standalone Client & Server release folders + ZIP archives with install/rollback
automation, and writes final_build_manifest.json with SHA-256 digests.
"""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import time
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT_DIR = ROOT.parent / "builds" / "Final"
CACHE = ROOT / "work" / "final-build"

sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "l10n"))
from build_sources import game_sources
from ensure_volume_shader import ensure_volume_shader
from cjk_coverage import verify as verify_cjk_coverage
from check_connection_message_ids import check as check_message_ids


README_CLIENT = """CANITY 2.6.0 Connection - Windows x64 Client Package
=====================================================
Version : 2.6.0 Connection (Built from Preview 7 Training Update baseline)
Mode    : Single-Player (Normal / Endless / Training) + 2-4 Player Co-op (LAN & Online)
Render  : CPU & D3D11 GPU Combine (120Hz authoritative logic core)

Quick Start:
  1. Run CANITY_2.6.0_Connection.exe directly (isolated profile stored at
     %LOCALAPPDATA%\\CANITY-2.6.0-Connection; existing single-player saves remain untouched).
  2. Click "Multiplayer / 多人游戏" on the main menu to enter LAN or Online lobbies.
  3. Keys in Co-op:
     - [Z/X/C/T] Quick Tactical Pings (Rally / Danger / Loot / Aid; playable without mic)
     - [U / CapsLock] Proximity Push-to-Talk Voice (20-tile wall-attenuated cutoff, never saved)
     - [N] Mute / Unmute Microphone
     - Current role-ability binding (default G); Alt + that binding for alternate ability
     - [V] Revive, [B] Drag; [G] Emergency approval; [H] Recall proposal / contribution
     - [Alt+Y] Toggle consent to let teammates echo your footsteps
     - [1 / 2] Advance or extract in the sealed station

Install & Rollback:
  Install : powershell -ExecutionPolicy Bypass -File install_or_rollback.ps1 -Action Install -TargetDir "D:\\Games\\CANITY"
  Rollback: powershell -ExecutionPolicy Bypass -File install_or_rollback.ps1 -Action Rollback -TargetDir "D:\\Games\\CANITY"
"""

README_SERVER = """CANITY 2.6.0 Connection - Windows x64 Headless Dedicated Server
================================================================
Pure C99 windowless authoritative server sharing identical rules with the desktop client.

1. Official / Self-Hosted Online Cluster (Directory + Auth + Dedicated Room Pool):
   canity_connection_server.exe --online-server --dir-port 26300 --game-port-base 26310 ^
       --region cn --data-dir .\\online_data --metrics-json .\\online_metrics.json

2. Dedicated LAN Room Host:
   canity_connection_server.exe --lan-host --port 26261 --mode normal --tier 2 ^
       --max-players 4 --name "CANITY-LAN"

3. Built-in Self-Diagnostics:
   canity_connection_server.exe --c6-matrix-probe
   canity_connection_server.exe --c1-demo

Notes:
  - Authoritative online accounts start at 1,500G; offline/LAN gold imports are rejected.
  - WAL transaction journal (online_wal_journal.dat) automatically replays unapplied receipts
    and refunds interrupted uncheckpointed matches on boot without double-settlement.
"""

START_ONLINE_BAT = """@echo off
title CANITY 2.6.0 Connection - Online Dedicated Server
mkdir online_data 2>nul
canity_connection_server.exe --online-server --dir-port 26300 --game-port-base 26310 --region cn --data-dir online_data --metrics-json online_metrics.json
pause
"""

START_LAN_BAT = """@echo off
title CANITY 2.6.0 Connection - LAN Dedicated Host
canity_connection_server.exe --lan-host --port 26261 --mode normal --tier 2 --max-players 4 --name "CANITY-LAN-HOST"
pause
"""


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


def zip_dir(src_dir, zip_path):
    with zipfile.ZipFile(zip_path, "x", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for p in sorted(src_dir.rglob("*")):
            if p.is_file():
                zf.write(p, p.relative_to(src_dir.parent).as_posix())


def clean_release_origin():
    head=subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip()
    dirty=bool(subprocess.check_output(['git','status','--porcelain','--untracked-files=no'],cwd=ROOT))
    if dirty: raise SystemExit('ERROR: refusing to attest a native package from a modified tracked source tree')
    return head


def require_same_origin(start, end):
    if start != end: raise SystemExit('ERROR: native source changed while building; do not use this staging output')


def main():
    global OUT_DIR
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path, default=OUT_DIR,
                        help="NEW directory for this candidate; refuses to overwrite previous output.")
    parser.add_argument("--local-candidate",action="store_true",help="Identify local audit artifacts without representing them as a published release.")
    parser.add_argument("--jobs", type=int, default=min(os.cpu_count() or 4, 8))
    parser.add_argument("--offline-html", type=Path, help="Fresh offline Web output to ship next to the Windows client (e.g. web/dist/standalone.html).")
    args = parser.parse_args()
    if args.offline_html and not args.offline_html.is_file():
        parser.error("offline HTML not found; build the current checkout with tools/build_web.py --single first")
    source_start=clean_release_origin()
    web_origin=None
    if args.offline_html:
        note=args.offline_html.with_suffix('.build.json')
        web_origin=json.loads(note.read_text(encoding='utf8')) if note.is_file() else {}
        expected=source_start
        if not web_origin.get('clean_stable_source') or web_origin.get('source_commit')!=expected or web_origin.get('html_sha256')!=sha256_file(args.offline_html):
            parser.error('offline HTML provenance/hash does not match the current clean HEAD; rebuild the standalone from this checkout')
    OUT_DIR = args.output_dir.resolve()
    if OUT_DIR.exists():
        parser.error(f"output directory already exists: {OUT_DIR}; choose a fresh --output-dir")
    if not 1 <= args.jobs <= 16:
        parser.error("--jobs must be between 1 and 16")
    print(f"Explicit message ID registry: {check_message_ids(ROOT)} unique wire identifiers")
    OUT_DIR.mkdir(parents=True, exist_ok=False)
    CACHE.mkdir(parents=True, exist_ok=True)
    t_start = time.monotonic()
    print("=== CANITY 2.6.0 Connection FINAL Release Build & Packaging ===")
    print(f"Worktree : {ROOT}")
    print(f"Output   : {OUT_DIR}")
    print(f"GCC      : {GCC}")

    if not verify_cjk_coverage(ROOT):
        raise SystemExit("ERROR: CJK glyph atlas coverage check failed!")
    ensure_volume_shader(ROOT)

    res_o = CACHE / "canity_final_res.o"
    if not run_cmd([WINDRES, ROOT / "res" / "canity.rc", "-O", "coff", "-o", res_o], "windres"):
        raise SystemExit(1)

    client_srcs = game_sources(ROOT, "win32")
    server_srcs = game_sources(ROOT, "server")
    all_srcs = sorted(set(client_srcs) | set(server_srcs))

    flags = ["-Iinclude", "-std=c99", "-O2", "-Wall", "-Wextra", "-Werror", "-DCANITY_CONNECTION_FINAL=1"]

    jobs = args.jobs
    print(f"Compiling {len(all_srcs)} C99 translation units with {jobs} threads...", flush=True)

    obj_map = {}

    def compile_one(src):
        rel = src.relative_to(ROOT).as_posix()
        obj = CACHE / (rel.replace("/", "_") + ".o")
        # Release packages always compile fresh: ignored includes or toolchain changes cannot reuse stale objects.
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

    client_objs = [obj_map[s.relative_to(ROOT).as_posix()] for s in client_srcs]
    client_exe = OUT_DIR / "CANITY_2.6.0_Connection.exe"
    client_libs = ["-lgdi32", "-luser32", "-lwinmm", "-lws2_32"]
    print(f"Linking Final Client -> {client_exe.name} ...", flush=True)
    if not run_cmd([GCC, *client_objs, res_o, *client_libs, "-mwindows", "-o", client_exe], "link client"):
        raise SystemExit(1)

    server_objs = [obj_map[s.relative_to(ROOT).as_posix()] for s in server_srcs]
    server_exe = OUT_DIR / "canity_connection_server.exe"
    server_wraps = (
        "-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,"
        "--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld"
    )
    server_libs = ["-lgdi32", "-luser32", "-lwinmm", "-lws2_32", "-lm"]
    print(f"Linking Final Headless Server -> {server_exe.name} ...", flush=True)
    if not run_cmd([GCC, *server_objs, server_wraps, *server_libs, "-o", server_exe], "link server"):
        raise SystemExit(1)

    # Assemble standalone Client Package
    cli_pkg = OUT_DIR / "CANITY_2.6.0_Connection_Client_Win64"
    cli_pkg.mkdir(parents=True)
    shutil.copy2(client_exe, cli_pkg / client_exe.name)
    music_src = ROOT / "music"
    if music_src.is_dir():
        shutil.copytree(music_src, cli_pkg / "music")
    shutil.copyfile(ROOT / "tools" / "connection_install_or_rollback.ps1", cli_pkg / "install_or_rollback.ps1")
    (cli_pkg / "README_Client.txt").write_text(("LOCAL AUDIT CANDIDATE - not the published Final package.\n" if args.local_candidate else "") + README_CLIENT, encoding="utf-8")
    cli_zip = OUT_DIR / "CANITY_2.6.0_Connection_Client_Win64.zip"
    zip_dir(cli_pkg, cli_zip)

    # Assemble standalone Server Package
    srv_pkg = OUT_DIR / "CANITY_2.6.0_Connection_Server_Win64"
    srv_pkg.mkdir(parents=True)
    shutil.copy2(server_exe, srv_pkg / server_exe.name)
    (srv_pkg / "start_online_server.bat").write_text(START_ONLINE_BAT, encoding="utf-8")
    (srv_pkg / "start_lan_host.bat").write_text(START_LAN_BAT, encoding="utf-8")
    (srv_pkg / "README_Server.txt").write_text(("LOCAL AUDIT CANDIDATE - not the published Final package.\n" if args.local_candidate else "") + README_SERVER, encoding="utf-8")
    srv_zip = OUT_DIR / "CANITY_2.6.0_Connection_Server_Win64.zip"
    zip_dir(srv_pkg, srv_zip)

    artifacts = []
    deliverables = [client_exe, server_exe, cli_zip, srv_zip]
    if args.offline_html:
        html = OUT_DIR / "CANITY_2.6.0_Connection_Offline.html"
        shutil.copyfile(args.offline_html, html)
        deliverables.append(html)
    for p in deliverables:
        artifacts.append({"path": p.name, "size": p.stat().st_size, "sha256": sha256_file(p)})

    require_same_origin(source_start,clean_release_origin())
    manifest = {
        "round": "Local Audit Candidate" if args.local_candidate else "Final",
        "source_commit": source_start,
        "tracked_changes": False,
        "compiler_version": subprocess.check_output([GCC, "-dumpfullversion"], text=True).strip(),
        "version": "2.6.0-connection",
        "display_version": "2.6.0 Connection",
        "built_at": time.strftime("%Y-%m-%dT%H:%M:%S"),
        "compile_flags": flags,
        "translation_units": len(all_srcs),
        "offline_build": web_origin,
        "linked_object_sha256": {out.name:sha256_file(out) for out in [*obj_map.values(),res_o]},
        "artifacts": artifacts,
    }
    (OUT_DIR / "final_build_manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    elapsed = time.monotonic() - t_start
    print(f"=== FINAL RELEASE BUILD & PACKAGE PASS ({elapsed:.2f}s) ===", flush=True)
    for a in artifacts:
        print(f"  {a['path']}: {a['size']:,} B  sha256={a['sha256'][:16]}...", flush=True)


if __name__ == "__main__":
    main()
