"""Focused Windows LAN and directory/dedicated/party clients through their public controllers."""
import argparse, os, socket, subprocess, tempfile, time
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from build_sources import game_sources
ROOT=Path(__file__).resolve().parents[1]
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument("--gcc",required=True)
    ap.add_argument("--base-cache",type=Path)
    ap.add_argument("--base-ref",default=None)
    ap.add_argument("--mode",choices=["lan","online","both","units","host-save","reject","expedition"],default="both")
    args=ap.parse_args()
    (ROOT/"work").mkdir(exist_ok=True)
    out=Path(tempfile.mkdtemp(prefix="net-e2e-",dir=ROOT/"work"));print(out,flush=True)
    srcs=game_sources(ROOT,"server"); libs=["-lgdi32","-luser32","-lwinmm","-lws2_32","-lm"]
    wrap="-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld"
    objs=[]; changed=set()
    if args.base_cache:
        assert args.base_ref
        changed=set(subprocess.check_output(["git","diff","--name-only",args.base_ref],cwd=ROOT,text=True).splitlines())
        # Recompile every translation unit that actually uses the enlarged OnlineServerLedger.
        changed.update(p.relative_to(ROOT).as_posix() for p in srcs
                       if "OnlineServerLedger" in p.read_text(encoding="utf-8",errors="replace"))
        # The remaining two changed headers only add declarations. Any unknown changed
        # header disables reuse rather than linking potentially incompatible objects.
        if any(f.endswith(".h") and f not in ("include/coop/coop_sim.h","include/network/net_online_ledger.h","include/network/net_interp_opt.h","include/entity.h","include/network/net_visible_actors.h","include/network/net_action_stream.h","include/network/coop_lan_floor_save.h","include/network/net_lan.h") for f in changed):
            args.base_cache=None
    flags=["-Iinclude","-std=c99","-O2","-Wall","-Wextra","-Werror","-DCANITY_CONNECTION_FINAL=1"]
    def cc(a):subprocess.run([args.gcc,*map(str,a)],cwd=ROOT,check=True)
    # Private compiler cache; GCC MMD dependencies invalidate .c/.h/.inc changes.
    # A broad header update costs one rebuild, not one per targeted scenario.
    from concurrent.futures import ThreadPoolExecutor
    import hashlib
    compiler_sig=str(Path(args.gcc).resolve())+str(Path(args.gcc).stat().st_mtime_ns)+str(flags)
    local_cache=ROOT/"work"/("net-obj-"+hashlib.sha256(compiler_sig.encode()).hexdigest()[:8])
    local_cache.mkdir(exist_ok=True)
    def build_one(src):
        rel=src.relative_to(ROOT).as_posix();key=rel.replace("/","_")+".o"
        if args.base_cache and rel not in changed and (args.base_cache/key).exists():
            return args.base_cache/key
        obj=local_cache/key;dp=obj.with_suffix(".d");stale=True
        if obj.exists() and dp.exists():
            deptext=dp.read_text().replace(chr(92)+chr(10)," ")
            deps=deptext.split(": ",1)[-1].split()
            try: stale=not deps or any((ROOT/d).stat().st_mtime_ns>obj.stat().st_mtime_ns for d in deps)
            except OSError:stale=True
        if stale:
            # Different invocations can run in parallel; only expose complete outputs.
            tmp=out/key; td=tmp.with_suffix(".d")
            cc(["-c",rel,*flags,"-MMD","-MF",td,"-o",tmp])
            os.replace(tmp,obj);os.replace(td,dp)
        return obj
    with ThreadPoolExecutor(3) as pool:objs=list(pool.map(build_one,srcs))
    srv=out/"s.exe";cli=out/"c.exe"
    cc([ROOT/"tools/connection_visible_fixture.c",*flags,*objs,wrap+",--wrap=NetWriteVisibleActors",*libs,"-o",srv])
    cc([ROOT/"tools/connection_real_clients.c",*flags,*(o for s,o in zip(srcs,objs) if s.name!="server_main.c"),wrap+",--wrap=CoopInputSampleDesktop,--wrap=NetActionSample,--wrap=NetComputeCurrentFloorDigest,--wrap=NetApplyPublicLayout",*libs,"-o",cli])
    def isolated(d):
        d.mkdir(exist_ok=True)
        ev={**os.environ,"CANITY_DATA_DIR":str(d),"CANITY_DATA_DIR_AUTO":"0","LOCALAPPDATA":str(d),"APPDATA":str(d),"USERPROFILE":str(d)}
        return ev
    unit=out/"unit";ev=isolated(unit)
    subprocess.run([cli,"--visibility"],env=ev,cwd=unit,check=True)
    if args.mode in ("units","expedition"):
        marks=[]
        for seat in (0,1):
            d=out/("expedition-"+str(seat));ev=isolated(d)
            rows=subprocess.check_output([cli,"--expedition",str(seat)],cwd=d,env=ev,text=True).splitlines()
            marks.append(tuple(row for row in rows if row.startswith("EXPEDITION")))
        assert len(marks[0])==2 and marks[0]==marks[1],marks
        print("PASS independent cold F5/F6 entries match all three digests and expedition anomalies:",marks[0],flush=True)
        return
    for mode in (["lan","online"] if args.mode in ("both","reject") else [args.mode]):
        # Validate directory AND game ports outside Windows' normal ephemeral allocation:
        # simply taking an unused ephemeral port can collide with our own client at port+2.
        import random, contextlib
        for _ in range(120):
            port=random.SystemRandom().randrange(18000,40000)
            try:
                with contextlib.ExitStack() as stack:
                    for candidate in (port,port+2):
                        sk=stack.enter_context(socket.socket(socket.AF_INET,socket.SOCK_DGRAM));sk.bind(("127.0.0.1",candidate))
                break
            except OSError:continue
        else:raise RuntimeError("no isolated pair of loopback ports available")
        processes=[]; files=[]
        def spawn(key,argv,datakey=None):
            d=out/(mode+"-"+(datakey or key));d.mkdir(exist_ok=True);log=out/(mode+"-"+key+".log");f=log.open("w");files.append(f)
            env={**os.environ,"CANITY_NET_LOOPBACK_ONLY":"1","CANITY_QA_ACTOR_POSE":"1","CANITY_DATA_DIR":str(d),"CANITY_ONLINE_DIR":"127.0.0.1:"+str(port),"LOCALAPPDATA":str(d),"APPDATA":str(d),"USERPROFILE":str(d)}
            if mode in ("lan","online") and (args.mode=="reject" or not env.get("CANITY_QA_NO_DRIFT")):env["CANITY_QA_CLIENT_TILE_DRIFT"]="1"
            if args.mode=="reject":env["CANITY_QA_EXPECT_LAYOUT_REJECT"]="1"
            env.pop("CANITY_DATA_DIR_AUTO",None)
            p=subprocess.Popen(list(map(str,argv)),cwd=d,env=env,stdout=f,stderr=subprocess.STDOUT,creationflags=0x08000000);processes.append((p,log));return p
        try:
            sdir=out/(mode+"-server");sdir.mkdir(exist_ok=True)
            if mode=="host-save":
                address="127.0.0.1:"+str(port); exchange=out/"checkpoint.expected"; signal=out/"checkpoint.returned"
                assert spawn("expired",[cli,mode,5,address,exchange,signal]).wait(8)==0,"normal stale invitation hidden"
                a=spawn("a",[cli,mode,0,address,exchange,signal]);time.sleep(.35)
                b=spawn("b",[cli,mode,1,address,exchange,signal])
                assert a.wait(35)==0,"host save"
                assert b.wait(10)==0,"first guest"
                point=(out/(mode+"-a")/"coop_lan_floor_start_v2.dat"); assert point.exists()
                retained=point.read_bytes();point.write_bytes(retained[:25])
                bad=spawn("bad",[cli,mode,4,address,exchange,signal],"a")
                assert bad.wait(9)==0 and point.exists(),"reject truncated checkpoint"
                point.write_bytes(retained)
                c=spawn("restore",[cli,mode,3,address,exchange,signal],"a");time.sleep(.35)
                d=spawn("return",[cli,mode,2,address,exchange,signal],"b")
                assert d.wait(22)==0,"guest original seat"
                assert c.wait(10)==0 and not point.exists(),"single-use floor restore"
                # Same LAN guest picks an unrelated new host: recover 1150G, not a new grant.
                witness=out/"wallet.newroom"
                other=spawn("newhost",[cli,mode,6,address,exchange,witness]);time.sleep(.3)
                visitor=spawn("newvisit",[cli,mode,7,address,exchange,witness],"b")
                assert visitor.wait(11)==0 and other.wait(9)==0,"LAN opening wallet retained in unrelated room"
                sv=spawn("public",[srv,"--online-server","--dir-port",str(port),"--game-port-base",str(port+2),"--data-dir",sdir,"--seconds","14"]);time.sleep(.35)
                probe=spawn("publicvisit",[cli,mode,8,address,exchange,witness],"b")
                assert probe.wait(10)==0,"same guest machine gets a separate public bank"
                print("PASS listen-host cold save/restore and original guest, same seed/roles/bank, no replay of mid-floor loot",flush=True)
                continue
            sv=spawn("server",[srv,*(["--online-server","--dir-port",str(port),"--game-port-base",str(port+2),"--data-dir",sdir] if mode=="online" else ["--lan-host","--port",str(port)]),"--seconds","44"])
            time.sleep(.4)
            address="127.0.0.1:"+str(port);exchange=out/(mode+".code");signal=out/(mode+".entered")
            a=spawn("a",[cli,mode,0,address,exchange,signal]);time.sleep(.3)
            b=spawn("b",[cli,mode,1,address,exchange,signal])
            assert b.wait(timeout=35)==0,"guest start"
            if args.mode=="reject":
                assert a.wait(10)==0,"manager kept original bank"
                assert not signal.exists(),"no player entered bad layout"
                print(mode,"PASS unrecoverable layout returns both to lobby with original bank and no charge",flush=True)
                continue
            assert signal.exists()
            time.sleep(9.4)  # allow the real server heartbeat to detect the process loss (>8s).
            c=spawn("rejoin",[cli,mode,2,address,exchange,signal],"b")
            assert c.wait(timeout=34)==0,"guest reconnect"
            assert a.wait(timeout=32)==0,"host admission"
            print(mode,"PASS: both real clients, 4-slot room, actual selected roles and 150/350 deposits; guest process restarted with same isolated identity",flush=True)
        finally:
            for p,log in processes:
                if p.poll() is None:p.terminate()
                p.wait(timeout=8)
            for f in files:f.close()
            for p,log in processes:print(log.name,log.read_text(errors="replace")[-1000:])
if __name__=="__main__":main()
