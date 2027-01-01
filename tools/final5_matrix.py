from final5_qa import *
import secrets, socket
src=(t/'tools/connection_lan_finish.c').read_text()
src=src[:src.index('    if(host){if(!NetLanHostStart')]+r'''
    int cap=atoi(getenv("SEATS")),tier=atoi(getenv("TIER"));
    int peer=!!getenv("USE_PEER");char code[16]={0},path[700],name[32];snprintf(name,sizeof name,"Tester%s",argv[1]);
    snprintf(path,sizeof path,"%s/code",root);
    if(peer)FriendProfile(1);
    if(host){
      if(!NetLanHostStart("test","",endless?COOP_MODE_ENDLESS:COOP_MODE_NORMAL,tier,cap,(uint16_t)port,0))return 3;
      if(peer){
        if(!PeerStart("",name,NetContentVersionHash(),cap))return 11;
        WAIT("room",PeerInfo(2,code,sizeof code)&&strlen(code)==6);
        FILE *c=fopen(path,"w");fprintf(c,"%s",code);fclose(c);
      }
      file("up",1);
    }else{
      WAIT("host",file("up",0));
      char addr[48];snprintf(addr,sizeof addr,"127.0.0.1:%d",peer?1:port);
      if(peer){
        FILE *c=fopen(path,"r");if(!c)return 12;fscanf(c,"%10s",code);fclose(c);
        if(!PeerStart(code,name,NetContentVersionHash(),0))return 13;
        WAIT("connect",PeerInfo(4,NULL,0)>0);
      }
      if(!NetLanJoin(addr,""))return 4;
    }
    CoopWorldState*w=CoopWorld();
    WAIT("roster",g_lan.phase==NET_PHASE_LOBBY && w->players[cap-1].active);
    int me=g_lan.localPid;if(!NetLanSetLocalPrincipal(1))return 5;
    WAIT("principal",w->players[me].principalIndex==1);
    if(!NetLanToggleReady())return 6;
    if(host){
      WAIT("ready",w->players[0].ready&&w->players[1].ready&&(cap<3||w->players[2].ready)&&(cap<4||w->players[3].ready));
      if(!NetLanHostStartCountdown(1))return 7;
    }
    WAIT("sync",g_lan.phase==NET_PHASE_IN_MATCH && w->tickCount>35 && (host||g_lan.lastSnapTick>0));
    char routes[100]="LAN";
    if(peer){WAIT("route",PeerInfo(4,routes,sizeof routes)==(host?cap-1:1)&&strstr(routes,getenv("ROUTE")));}
    if(w->roster.tier!=tier || w->roster.mode!=(endless?COOP_MODE_ENDLESS:COOP_MODE_NORMAL))return 14;
    printf("pid=%d seed=%u tick=%u route=%s\n",me,w->seed,w->tickCount,routes);fflush(stdout);
    char ok[8];snprintf(ok,sizeof ok,"ok%d",me);file(ok,1);
    if(host){WAIT("confirm",file("ok1",0)&&(cap<3||file("ok2",0))&&(cap<4||file("ok3",0)));file("done",1);Sleep(250);}
    else WAIT("finish",file("done",0));
    NetLanShutdown();if(peer)PeerStop();return 0;
}
'''
src=src.replace('NetLanTick(.01f);Sleep(10);','''NetLanTick(.02f);
    if(host && FriendMode()){int pid=PeerInfo(3,NULL,0);if(pid>0)PeerControl(pid,1,atoi(getenv("SEATS")),0);}
    Sleep(8);''').replace('+13000','+29500').replace('return 1;}}}while','char st[100]={0};PeerInfo(1,st,sizeof st);fprintf(stderr,"peer=%s",st);return 1;}}}while')
def one(job):
 idx,route,mode,tier,n,seed=job
 d=Path(tempfile.mkdtemp(prefix=f'{route}-{mode}-{tier}-{n}-{seed}-',dir=dest))
 ps=[];logs=[];rc=[]
 try:
  for i in range(n):
   dr=d/str(i);dr.mkdir()
   e=dict(isolate(dr),SEATS=str(n),TIER=str(tier),ROUTE=route,CANITY_SIGNAL='http://127.0.0.1:27600/v1')
   if route!='LAN':e.update(USE_PEER='1')
   if route=='TURN':e.update(CANITY_RELAY_ONLY='1')
   with (dr/'log').open('wb') as f:ps.append(subprocess.Popen([exe,'host' if i==0 else str(i),mode,str(31000+idx),d],env=e,cwd=dr,stdout=f,stderr=f))
  for p in ps:rc.append(p.wait(62))
 finally:
  for p in ps:
   if p.poll() is None:p.kill();p.wait()
 logs=[(d/str(i)/'log').read_text(errors='replace') for i in range(n)]
 ok=not any(rc) and len({x.split()[0] for x in logs if x.startswith('pid=')})==n and len({x.split()[1] for x in logs})==1 and all(route in x for x in logs)
 print(json.dumps(dict(job=job,ok=ok,rc=rc,logs=logs)),flush=True)
dest=Path(tempfile.mkdtemp(prefix='matrix-',dir=b))
(dest/'matrix.c').write_text(src)
exe=cc('transports',dest/'matrix.c',omit='net_session_lan.c.o',wrap='PlatFocused PlatKeyDown ActionIsDown')
import itertools
tests=list(itertools.product(['LAN','ICE','TURN'],['normal','endless'],range(4),range(2,5),range(3)))
jobs=[(i,*x) for i,x in enumerate(tests) if not a.only or str(i) in a.only]
secret=secrets.token_hex(32)
with cf.ThreadPoolExecutor(9) as pool:
 for i in range(0,len(jobs),9):
  servers=[]
  try:
   for svc in ('turn','signal'):
    servers.append(subprocess.Popen([qa/(svc+'.exe')],cwd=dest,env=dict(env,TURN_SECRET=secret,TURN_URL='turn:127.0.0.1:27601?transport=udp',STUN_URL=''),stdout=subprocess.DEVNULL))
   time.sleep(.35)
   assert all(p.poll() is None for p in servers)
   list(pool.map(one,jobs[i:i+9]))
  finally:
   for p in servers:
    if p.poll() is None:p.terminate();p.wait()
