"""Cross-process LAN + Online + Weak-Network Proxy + 100x Reconnect QA Orchestrator.

1. Compiles patched headless server binary (with P0 WAL idempotency fix) and real UDP soak client.
2. Launches real standalone headless server processes (`--lan-host` and `--online-server --metrics-json`).
3. Runs cross-process LAN regression, Online full-flow + MAC rejection + host migration + 100x reconnects.
4. Runs 5 impaired UDP proxy profiles (30ms/0%, 80ms/1%, 150ms/3%, 250ms/5%, 250ms/10%) against live server.
5. Saves consolidated JSON report + real server metrics JSON.
"""
from pathlib import Path
import json
import os
import random
import shutil
import socket
import subprocess
import sys
import threading
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from build_sources import game_sources

GCC = str(Path.home() / "tools" / "w64devkit" / "w64devkit" / "bin" / "gcc.exe")
CACHE = ROOT / "work" / "c6-build"
OUT = ROOT / "work" / "final-qa" / "net-soak"


class UdpImpairmentProxy:
    """Bidirectional UDP proxy injecting accurate RTT delay and symmetric packet loss."""

    def __init__(self, listen_port, target_port, rtt_ms, loss_pct, seed=2601):
        self.listen_port = listen_port
        self.target_port = target_port
        self.one_way_s = max(0.0, (rtt_ms / 2.0) / 1000.0)
        self.loss_prob = max(0.0, min(0.95, loss_pct / 100.0))
        self.rng = random.Random(seed)
        self.stop_evt = threading.Event()
        self.lock = threading.Lock()
        self.client_map = {}  # client_addr -> upstream_sock
        self.stats = {"fwd_up": 0, "drop_up": 0, "fwd_dn": 0, "drop_dn": 0}
        self.front = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.front.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.front.bind(("127.0.0.1", listen_port))
        self.front.settimeout(0.05)
        self.threads = []

    def _delayed_send(self, sock, data, addr, key):
        jitter = self.rng.uniform(-0.004, 0.004) if self.one_way_s > 0.01 else 0.0
        delay = max(0.0, self.one_way_s + jitter)
        if delay > 0.0:
            time.sleep(delay)
        if self.stop_evt.is_set():
            return
        try:
            sock.sendto(data, addr)
            with self.lock:
                self.stats[key] += 1
        except OSError:
            pass

    def _downstream_loop(self, up_sock, client_addr):
        up_sock.settimeout(0.05)
        while not self.stop_evt.is_set():
            try:
                data, _ = up_sock.recvfrom(2048)
            except (socket.timeout, ConnectionResetError):
                continue
            except OSError:
                break
            if self.loss_prob > 0.0 and self.rng.random() < self.loss_prob:
                with self.lock:
                    self.stats["drop_dn"] += 1
                continue
            threading.Thread(target=self._delayed_send, args=(self.front, data, client_addr, "fwd_dn"), daemon=True).start()

    def _front_loop(self):
        while not self.stop_evt.is_set():
            try:
                data, addr = self.front.recvfrom(2048)
            except (socket.timeout, ConnectionResetError):
                continue
            except OSError:
                break
            with self.lock:
                up = self.client_map.get(addr)
                if up is None:
                    up = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                    up.bind(("127.0.0.1", 0))
                    self.client_map[addr] = up
                    t = threading.Thread(target=self._downstream_loop, args=(up, addr), daemon=True)
                    t.start()
                    self.threads.append(t)
            if self.loss_prob > 0.0 and self.rng.random() < self.loss_prob:
                with self.lock:
                    self.stats["drop_up"] += 1
                continue
            threading.Thread(target=self._delayed_send, args=(up, data, ("127.0.0.1", self.target_port), "fwd_up"), daemon=True).start()

    def start(self):
        t = threading.Thread(target=self._front_loop, daemon=True)
        t.start()
        self.threads.append(t)

    def stop(self):
        self.stop_evt.set()
        try:
            self.front.close()
        except OSError:
            pass
        with self.lock:
            for up in self.client_map.values():
                try:
                    up.close()
                except OSError:
                    pass
            self.client_map.clear()


def build_binaries():
    if OUT.exists():
        shutil.rmtree(OUT)
    OUT.mkdir(parents=True)

    flags = ["-Iinclude", "-std=c99", "-O2", "-Wall", "-Wextra", "-Werror", "-DCANITY_CONNECTION_C6=1"]
    patched = ["src/network/net_online_ledger.c", "src/network/net_tx_recovery.c"]
    overrides = {}
    for rel in patched:
        o = OUT / (rel.replace("/", "_") + ".o")
        subprocess.run([GCC, "-c", rel, *flags, "-o", str(o)], cwd=ROOT, check=True)
        overrides[rel] = o

    srv_srcs = game_sources(ROOT, "server")
    srv_objs = [overrides[s.relative_to(ROOT).as_posix()] if s.relative_to(ROOT).as_posix() in overrides
                else CACHE / (s.relative_to(ROOT).as_posix().replace("/", "_") + ".o") for s in srv_srcs]
    srv_rsp = OUT / "srv.rsp"
    srv_rsp.write_text("\n".join('"' + o.as_posix() + '"' for o in srv_objs), encoding="utf8")

    srv_exe = OUT / "canity_server_qa.exe"
    wraps = (
        "-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,"
        "--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld"
    )
    subprocess.run([GCC, f"@{srv_rsp}", wraps, "-lgdi32", "-luser32", "-lwinmm", "-lws2_32", "-lm", "-o", str(srv_exe)],
                   cwd=ROOT, check=True)

    # Compile real UDP soak client linking production network codecs & transport
    soak_deps = [s for s in srv_srcs if s.name != "server_main.c"]
    soak_objs = [overrides[s.relative_to(ROOT).as_posix()] if s.relative_to(ROOT).as_posix() in overrides
                 else CACHE / (s.relative_to(ROOT).as_posix().replace("/", "_") + ".o") for s in soak_deps]
    soak_rsp = OUT / "soak.rsp"
    soak_rsp.write_text("\n".join('"' + o.as_posix() + '"' for o in soak_objs), encoding="utf8")
    soak_exe = OUT / "connection_net_soak.exe"
    subprocess.run([GCC, *flags, "tools/connection_net_soak.c", f"@{soak_rsp}", wraps,
                    "-lgdi32", "-luser32", "-lwinmm", "-lws2_32", "-lm", "-o", str(soak_exe)],
                   cwd=ROOT, check=True)
    return srv_exe, soak_exe


def wait_for_line(proc, needle, timeout_s=8.0):
    t0 = time.monotonic()
    lines = []
    while time.monotonic() - t0 < timeout_s:
        ln = proc.stdout.readline()
        if not ln:
            if proc.poll() is not None:
                break
            time.sleep(0.02)
            continue
        lines.append(ln.strip())
        if needle in ln:
            return True, lines
    return False, lines


def main():
    srv_exe, soak_exe = build_binaries()
    report = {"lan": {}, "online": {}, "weaknet": [], "server_metrics": {}}
    all_ok = True

    # ---- Stage 1: Cross-Process LAN ----
    print("=== Stage 1: Cross-Process LAN Regression ===", flush=True)
    lan_proc = subprocess.Popen(
        [str(srv_exe), "--lan-host", "--port", "26461", "--mode", "normal", "--tier", "2",
         "--max-players", "4", "--name", "LAN-QA-ROOM", "--pass", "1234", "--seconds", "25"],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, cwd=OUT
    )
    try:
        ready, boot = wait_for_line(lan_proc, "CANITY_LAN_HOST_READY")
        if not ready:
            raise RuntimeError("LAN host failed to boot: " + "\n".join(boot))
        cp = subprocess.run([str(soak_exe), "--lan", "127.0.0.1:26461", "1234"],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=30)
        print(cp.stdout.strip(), flush=True)
        report["lan"] = {"rc": cp.returncode, "output": cp.stdout.strip()}
        if cp.returncode != 0:
            all_ok = False
    finally:
        lan_proc.terminate()
        try:
            lan_proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            lan_proc.kill()

    # ---- Stage 2: Cross-Process Online + MAC Reject + Manager Migration + 100x Reconnect ----
    print("=== Stage 2: Cross-Process Online + 100x Reconnect ===", flush=True)
    online_dir = OUT / "online-data"
    online_dir.mkdir(exist_ok=True)
    metrics_path = OUT / "online_server_metrics.json"
    on_proc = subprocess.Popen(
        [str(srv_exe), "--online-server", "--dir-port", "26500", "--game-port-base", "26510",
         "--region", "cn", "--data-dir", str(online_dir), "--metrics-json", str(metrics_path),
         "--seconds", "40"],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, cwd=OUT
    )
    try:
        ready, boot = wait_for_line(on_proc, "CANITY_ONLINE_SERVER_READY")
        if not ready:
            raise RuntimeError("Online server failed to boot: " + "\n".join(boot))
        cp = subprocess.run([str(soak_exe), "--online", "127.0.0.1:26500", "100"],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=60)
        print(cp.stdout.strip(), flush=True)
        report["online"] = {"rc": cp.returncode, "output": cp.stdout.strip()}
        if cp.returncode != 0:
            all_ok = False
        # Wait briefly for periodic metrics flush before clean shutdown
        time.sleep(5.5)
    finally:
        on_proc.terminate()
        try:
            on_proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            on_proc.kill()

    if metrics_path.is_file():
        report["server_metrics"] = json.loads(metrics_path.read_text(encoding="utf8"))
        print("SERVER_METRICS:", json.dumps(report["server_metrics"]), flush=True)

    # ---- Stage 3: Weak-Network Proxy Profiles (30..250ms RTT, 0..10% Loss) ----
    print("=== Stage 3: Weak-Network Proxy Matrix ===", flush=True)
    profiles = [
        ("30ms_0pct", 30, 0.0, 26600, 26610, 26710),
        ("80ms_1pct", 80, 1.0, 26601, 26620, 26720),
        ("150ms_3pct", 150, 3.0, 26602, 26630, 26730),
        ("250ms_5pct", 250, 5.0, 26603, 26640, 26740),
        ("250ms_10pct", 250, 10.0, 26604, 26650, 26750),
    ]
    for label, rtt, loss, dir_p, game_p, proxy_p in profiles:
        wn_dir = OUT / f"wn-{label}"
        wn_dir.mkdir(exist_ok=True)
        sp = subprocess.Popen(
            [str(srv_exe), "--online-server", "--dir-port", str(dir_p), "--game-port-base", str(game_p),
             "--region", "cn", "--data-dir", str(wn_dir), "--seconds", "90"],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, cwd=OUT
        )
        proxy = UdpImpairmentProxy(proxy_p, game_p, rtt, loss, seed=2600 + int(rtt))
        proxy.start()
        try:
            ready, boot = wait_for_line(sp, "CANITY_ONLINE_SERVER_READY")
            if not ready:
                raise RuntimeError(f"Weaknet server {label} failed: " + "\n".join(boot))
            cp = subprocess.run([str(soak_exe), "--weaknet", f"127.0.0.1:{dir_p}", str(proxy_p), label],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=60)
            out_txt = cp.stdout.strip()
            print(out_txt, "proxyStats=", proxy.stats, flush=True)
            report["weaknet"].append({
                "label": label, "rtt_ms": rtt, "loss_pct": loss,
                "rc": cp.returncode, "output": out_txt, "proxy_stats": dict(proxy.stats)
            })
            if cp.returncode != 0:
                all_ok = False
        finally:
            proxy.stop()
            sp.terminate()
            try:
                sp.wait(timeout=5)
            except subprocess.TimeoutExpired:
                sp.kill()

    (OUT / "net_qa_report.json").write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf8")
    print(f"=== NET_QA_ALL_DONE pass={all_ok} ===", flush=True)
    sys.exit(0 if all_ok else 1)


if __name__ == "__main__":
    main()
