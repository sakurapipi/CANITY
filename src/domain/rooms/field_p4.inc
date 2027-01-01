/* Included by environment_256.c. The layout stream and encounter stream
 * never consume loot, threat or map RNG. Each action is credited on commit. */
enum { P4_OPEN, P4_PENDING, P4_PAID };
typedef struct {
    unsigned id,kind,uses,repairs,battery10,sanity10,gold,items,stamina,energy10,impacts,contacts;
} FieldP4Row;
typedef struct {
    unsigned lo,hi,seed,floor,mask,count,theme,eventId;
    unsigned target,kind,used,relay,linked,phase,gainB,gainS,cart,logged;
    FieldP4Row row[ENV_WORLD_OBJ_MAX];
    unsigned previousMask;
    float notice;
} FieldP4State;
static FieldP4State field,fieldBeforeCollapse;
/* An exterior P6 cabin deliberately is not a legacy in-atlas annex.
   Field orders belong to the modern run, not to a coordinate implementation. */
static int p4NativeRun(void){return AirNative()||AirP6External();}
static int p4StationAtExit(void){
    return AirHasAnnex()||(AirP6External()&&(isEndlessRun||currentLevel<Sys256RunLastFloor()));
}
static int p4SameRun(const FieldP4State *s){
    return s->floor && s->lo==g_c256.runUidLo && s->hi==g_c256.runUidHi;
}
static int p4Live(void){
    return p4SameRun(&field) && field.floor==(unsigned)currentLevel &&
        field.seed==(unsigned)roomSeedUsed && s_e.previewFloor && !trainingMode;
}
static unsigned p4PreviousMask(void){
    return p4SameRun(&field) && field.floor+1u==(unsigned)currentLevel?field.mask:0;
}
static unsigned p5OlderMask(void){
    return p4SameRun(&field)&&field.floor+1u==(unsigned)currentLevel?field.previousMask:0;
}
static unsigned p5FloorBudget(void){
    /* If topology collapses this floor, disallow NEW stock even if the old
       stock had been exhausted. Old rewards cannot be duplicated by rollback. */
    return p4SameRun(&field)&&field.floor==(unsigned)currentLevel?0:2;
}
static unsigned p4Tenths(float amount){
    return isfinite(amount)&&amount>0?(unsigned)fminf(100000.f,amount*10.f+.5f):0;
}
static const char *p4Action(unsigned kind){
    switch(kind){
    case ENV_OBJ_MINE_CART:return Tr("Move the ore cart","推动运输矿车");
    case ENV_OBJ_MOVABLE_SHELF:return Tr("Shift the shelf","移开货架");
    case ENV_OBJ_HANGING_CARGO:return Tr("Drop the suspended load","放下悬挂货物");
    case ENV_OBJ_ROLL_SHUTTER:return Tr("Lower the shutter","落下卷帘门");
    case ENV_OBJ_SERVICE_CAB:return Tr("Service the cabinet","检修电柜");
    case ENV_OBJ_DISTRIBUTION_BOX:return Tr("Route the power box","确认配电箱方案");
    case ENV_OBJ_STEAM_VALVE:return Tr("Vent the steam valve","开启蒸汽阀");
    case ENV_OBJ_VENT_FAN:return Tr("Run the vent fan","启动通风扇");
    case ENV_OBJ_ACCESS_DOOR:return Tr("Pry the access door","撬开检修门");
    case ENV_OBJ_BROADCAST:return Tr("Sound the remote speaker","让远端喇叭响起");
    case ENV_OBJ_MECH_CLOCK:return Tr("Wind the clock","设定机械钟");
    case ENV_OBJ_IRON_CHAIN:return Tr("Rattle the chain","让铁链响起");
    case ENV_OBJ_LEAK_PIPE:return Tr("Release pipe pressure","释放管道压力");
    case ENV_OBJ_FIRE_ALARM:return Tr("Trip the fire alarm","触发火警");
    case ENV_OBJ_METAL_PIPE:return Tr("Knock the metal pipe","敲击金属管道");
    case ENV_OBJ_EMERG_GEN:return Tr("Recharge at the generator","用发电机补电");
    default:return NULL;
    }
}
static int p4Affinity(int event,int k){
    switch(event){
    case EV_BLACKOUT:case EV_GRID_SURGE:
        return k==ENV_OBJ_DISTRIBUTION_BOX||k==ENV_OBJ_SERVICE_CAB||k==ENV_OBJ_EMERG_GEN;
    case EV_FOG:case EV_FLOOD:
        return k==ENV_OBJ_VENT_FAN||k==ENV_OBJ_STEAM_VALVE||k==ENV_OBJ_LEAK_PIPE;
    case EV_WHISPER:case EV_SILENCE:case EV_MIRROR:
        return k==ENV_OBJ_BROADCAST||k==ENV_OBJ_MECH_CLOCK||k==ENV_OBJ_METAL_PIPE;
    case EV_BLOOD_MOON:
        return k==ENV_OBJ_ROLL_SHUTTER||k==ENV_OBJ_HANGING_CARGO||k==ENV_OBJ_MINE_CART;
    default:return 0;
    }
}
static void p4Choose(int theme,unsigned previous){
    int best=-10000;
    for(int i=0;i<s_e.objCount;i++){
        const EnvWorldObject *o=s_e.objs+i;
        int k=o->kind;
        if(!o->active || !p4Action(k))continue;
        if(k==ENV_OBJ_MINE_CART&&!o->cart.mode)continue;
        if(k==ENV_OBJ_MOVABLE_SHELF&&(!(o->p1.flags&15u)||((o->p1.flags&P5_EPOCH)&&o->p1.reward==SHELF_PLATE)))continue;
        if(o->p1.flags&P5_EPOCH){
            if(k==ENV_OBJ_SERVICE_CAB&&o->state)continue;
            if(k==ENV_OBJ_VENT_FAN&&!p1FacilityPower(o->x,o->y))continue;
            if(k==ENV_OBJ_EMERG_GEN&&battery>=BatteryMax()-.001f)continue;
            if(k==ENV_OBJ_EMERGENCY_LOCKER&&(!(o->p1.flags&P5_STOCK)||o->p1.auxTime<=0))continue;
        }
        if(k==ENV_OBJ_VENT_FAN&&!p1PowerHere(o->x,o->y))continue;
        if((k==ENV_OBJ_FIRE_ALARM||k==ENV_OBJ_EMERG_GEN)&&o->usesLeft<=0)continue;
        unsigned h=ShHash(field.seed^field.floor*7919u^(unsigned)(k+1)*0x9e3779b9u);
        int score=(int)(h%100u)+85*p4Affinity(levelEvent,k);
        for(int j=0;j<3;j++)if(pTheme[theme][j]==k)score+=75;
        if((unsigned)k==previous)score-=300;
        if(score<=best)continue;
        best=score;field.target=o->p1.stableId;field.kind=(unsigned)k;
        field.relay=CircuitIsolated()?1u+((h>>8)%3u):0;
    }
    if(field.target)field.notice=6;
}
void FieldP4Begin(int rebuild){
    FieldP4State old=field;
    memset(&field,0,sizeof field);
    if(!p4NativeRun()||!s_e.previewFloor||trainingMode||dailyMode||campaignMode||protocolRun.story)return;
    field.lo=g_c256.runUidLo;field.hi=g_c256.runUidHi;
    field.seed=(unsigned)roomSeedUsed;field.floor=(unsigned)currentLevel;
    field.previousMask=p4SameRun(&old)&&old.floor+1==field.floor?old.mask:0;
    field.count=(unsigned)s_e.objCount;field.eventId=(unsigned)(levelEvent+1);
    int theme=roomTheme.active?roomTheme.theme:0;
    if(theme<0||theme>6)theme=0;
    field.theme=s_e.isFinalFloor?7u:(unsigned)theme;
    for(unsigned j=0;j<field.count;j++){
        const EnvWorldObject *o=s_e.objs+j;
        field.row[j].id=o->p1.stableId;field.row[j].kind=(unsigned)o->kind;
        field.mask|=1u<<o->kind;
    }
    /* A collapse cannot issue another order. Keep earned supplies even
       if the original fixture no longer exists on the replacement map. */
    if(rebuild){
        if(p4SameRun(&old)&&old.floor==field.floor&&old.phase!=P4_OPEN){
            field.phase=old.phase;field.kind=old.kind;field.used=1;
            field.gainB=old.gainB;field.gainS=old.gainS;
        }
        return;
    }
    p4Choose((int)field.theme,p4SameRun(&old)&&old.floor+1==field.floor&&old.target?old.kind:ENV_OBJ_COUNT);
}
int FieldP4Resolved(void){return field.phase!=P4_OPEN && p4Live();}
static void p4Pay(void){
    if(!p4Live()||field.phase!=P4_PENDING||sanity<=0)return;
    float b=battery,s=sanity;
    if(b<BatteryMax())battery=fminf(BatteryMax(),b+10.f);
    if(s<SanityMax())sanity=fminf(SanityMax(),s+5.f*RunSanityGainMul());
    field.gainB=p4Tenths(battery-b);field.gainS=p4Tenths(sanity-s);
    field.phase=P4_PAID;field.notice=5;
}
void FieldP4Seal(void){
    if(p4StationAtExit() && air.phase==AIR_READY)p4Pay();
}
static void p4Advance(void){
    field.notice=5;
    if(!field.used || (field.relay&&!field.linked))return;
    field.phase=P4_PENDING;
    if(!p4StationAtExit()||air.phase==AIR_READY)p4Pay();
    PlaySfx(SFX_PICKUP,.42f);
}
void FieldP4Relay(int index){
    if(!p4Live()||field.phase!=P4_OPEN||!field.target||!field.relay||field.linked||
       (unsigned)index+1!=field.relay||!CircuitPanelDone(index))return;
    field.linked=1;p4Advance();
}
int FieldP4Target(int i){
    return p4Live()&&field.target&&!field.used&&(unsigned)i<field.count &&
        s_e.objs[i].active && field.target==s_e.objs[i].p1.stableId;
}
int FieldP4Marker(float *x,float *y){
    if(!p4Live()||!field.target||field.used)return 0;
    for(int i=0;i<s_e.objCount;i++)if(FieldP4Target(i)){
        int a=(int)s_e.objs[i].x,b=(int)s_e.objs[i].y;
        if((unsigned)a>=MAP_WIDTH||(unsigned)b>=MAP_HEIGHT||!explored[b][a])return 0;
        *x=s_e.objs[i].x;*y=s_e.objs[i].y;return 1;
    }
    return 0;
}
static FieldP4Row *p4Row(int i){
    if(!p4Live()||(unsigned)i>=field.count||field.row[i].id!=s_e.objs[i].p1.stableId)return NULL;
    return field.row+i;
}
static void p4Commit(int i,int cost){
    FieldP4Row *r=p4Row(i);if(!r)return;
    if(r->uses<1000000u){r->uses++;r->stamina+=(unsigned)cost;}
    if(FieldP4Target(i)){field.used=1;p4Advance();}
}
/* Stone hits count only for fixtures which really activated. A strike
 * against a service cabinet can make noise but never services its wiring. */
void FieldP4Stone(int i){
    FieldP4Row *r=p4Row(i);if(!r)return;
    r->impacts++;
    if(r->kind==ENV_OBJ_IRON_CHAIN||r->kind==ENV_OBJ_METAL_PIPE||(r->kind==ENV_OBJ_MECH_CLOCK&&!(s_e.objs[i].p1.flags&P5_EPOCH)))p4Commit(i,0);
}
void FieldP5ChainContact(int i){p4Commit(i,0);}
void FieldP4Contact(int i){
    FieldP4Row *r=p4Row(i);if(r)r->contacts++;
}
static int p4Inventory(void){return bottles+smokeBombs+gluePots+echoBolts+decoys;}
static void p4CartStart(EnvWorldObject *o){
    if(p4Live())field.cart=o->p1.stableId;
}
static void p4CartMove(EnvWorldObject *o){
    if(field.cart && field.cart==o->p1.stableId){
        field.cart=0;p4Commit((int)(o-s_e.objs),8);
    }
}
int FieldP4Receipt(char *out,int cap){
    if(!p4Live()||field.phase!=P4_PAID)return 0;
    if(!field.gainB&&!field.gainS)snprintf(out,cap,"%s",Tr("Service complete / reserves full","巡检完成 / 储备已满"));
    else snprintf(out,cap,Tr("Service / Battery +%.1f   Sanity +%.1f","巡检 / 电量 +%.1f   理智 +%.1f"),field.gainB*.1,field.gainS*.1);
    return 1;
}
int FieldP4Caption(char *out,int cap,int expanded){
    if(!p4Live()||(!expanded&&field.notice<=0))return 0;
    if(field.phase==P4_PAID)return FieldP4Receipt(out,cap);
    if(field.phase==P4_PENDING){
        const char *msg=Tr("Service complete / seal for supplies","巡检完成 / 封舱均压后补给");
        if(levelEvent==EV_GRID_SURGE)msg=Tr("Surge noise reduced / seal for supplies","增压噪声降低 / 封舱后补给");
        if(levelEvent==EV_WHISPER)msg=Tr("Whispers weakened / seal for supplies","低语侵蚀减弱 / 封舱后补给");
        if(levelEvent==EV_FLOOD)msg=Tr("Quieter in water / seal for supplies","涉水噪声降低 / 封舱后补给");
        snprintf(out,cap,"%s",msg);return 1;
    }
    if(!field.target)return 0;
    const char *task=p4Action(field.kind);
    if(!task)return 0;
    if(expanded && !field.used && VerticalActive()){
        float x,y;
        if(FieldP4Marker(&x,&y)){
            int deck=1+VHDeck((int)x,(int)y);
            if(field.relay&&!field.linked)
                snprintf(out,cap,Tr("Optional / %dF %s + relay %u","可选巡检 / %dF %s + %u 号分闸"),deck,task,field.relay);
            else snprintf(out,cap,Tr("Optional / %dF %s","可选巡检 / %dF %s"),deck,task);
            return 1;
        }
    }
    if(field.relay&&!field.linked){
        if(field.used)snprintf(out,cap,Tr("Optional / latch relay %u","可选巡检 / 锁定 %u 号分闸"),field.relay);
        else snprintf(out,cap,Tr("Optional / %s + relay %u","可选巡检 / %s + %u 号分闸"),task,field.relay);
    }else snprintf(out,cap,Tr("Optional / %s","可选巡检 / %s"),task);
    return 1;
}

static void p4Reset(void){
    memset(&field,0,sizeof field);
    memset(&fieldBeforeCollapse,0,sizeof fieldBeforeCollapse);
}
static void p4Snapshot(void){fieldBeforeCollapse=field;}
static void p4Restore(void){field=fieldBeforeCollapse;}
static void p4CartStop(void){field.cart=0;}

/* All counters are per floor instance. Rows with zero uses matter as much
 * as successful activations. The CSV never contains paths or profile names. */
static void p4Emit(FieldP4State *s,int outcome){
    if(!s->floor||s->logged||!s->count)return;
    s->logged=1;
#ifndef __EMSCRIPTEN__
    const char *dir=getenv("CANITY_DATA_DIR");
    if(!dir||!*dir)return;
    char path[MAX_PATH+64];int n=snprintf(path,sizeof path,"%s/canity_p4_fixtures.csv",dir);
    if(n<0||(size_t)n>=sizeof path)return;
    FILE *f=fopen(path,"ab+");if(!f)return;
    if(fseek(f,0,SEEK_END)){fclose(f);return;}
    long len=ftell(f);
    if(len<0||len>4*1024*1024-8192){fclose(f);return;}
    if(!len)fputs("run_uid,seed,floor,theme,event,exit,instance,kind,uses,repairs,battery,sanity,gold,items,stamina_spent,energy,stone_hits,contacts,order,relay,used,linked,settled,bonus_battery,bonus_sanity\n",f);
    for(unsigned i=0;i<s->count;i++){
        const FieldP4Row *r=s->row+i;
        int target=r->id==s->target;
        fprintf(f,"%08x%08x,%u,%u,%u,%d,%d,%u,%u,%u,%u,%.1f,%.1f,%u,%u,%u,%.1f,%u,%u,%d,%u,%u,%u,%d,%.1f,%.1f\n",
            s->hi,s->lo,s->seed,s->floor,s->theme,(int)s->eventId-1,outcome,
            r->id,r->kind,r->uses,r->repairs,r->battery10*.1,r->sanity10*.1,r->gold,
            r->items,r->stamina,r->energy10*.1,r->impacts,r->contacts,target,target?s->relay:0u,target?s->used:0u,
            target?s->linked:0u,target&&s->phase==P4_PAID,target?s->gainB*.1:0.,target?s->gainS*.1:0.);
    }
    if(!s->target&&s->phase==P4_PAID)
        fprintf(f,"%08x%08x,%u,%u,%u,%d,%d,0,%u,0,0,0,0,0,0,0,0,0,0,1,0,1,0,1,%.1f,%.1f\n",
            s->hi,s->lo,s->seed,s->floor,s->theme,(int)s->eventId-1,outcome,s->kind,s->gainB*.1,s->gainS*.1);
    fclose(f);
#else
    (void)outcome;
#endif
}
void FieldP4CollapseAccepted(void){p4Emit(&fieldBeforeCollapse,-1);}
void FieldP4Finish(int survived){if(p4Live())p4Emit(&field,!!survived);}

/* Explicit little-endian words. Never persist a native C layout, the
 * transient HUD timer, or live world pointers. The enclosing save has a CRC. */
int FieldP4Save(unsigned char *out){
    if(!p4Live())return 0;
    const unsigned head[20]={0x34465043u,field.lo,field.hi,field.seed,field.floor,
        field.mask,field.count,field.theme,field.eventId,field.target,field.kind,
        field.used,field.relay,field.linked,field.phase,field.gainB,field.gainS,
        field.cart,field.logged,EnvP5Generation()?field.previousMask:0};
    memset(out,0,FIELD_P4_BYTES);
    for(int i=0;i<20;i++)P1Put(out+i*4,head[i]);
    for(unsigned i=0;i<field.count;i++){
        const FieldP4Row *r=field.row+i;
        unsigned row[12]={r->id,r->kind,r->uses,r->repairs,r->battery10,r->sanity10,r->gold,r->items,r->stamina,r->energy10,r->impacts,r->contacts};
        for(int j=0;j<12;j++)P1Put(out+80+i*48+j*4,row[j]);
    }
    return 1;
}
void FieldP4Load(const unsigned char *bytes,unsigned size){
    p4Reset();
    if(!bytes||size!=FIELD_P4_BYTES||!s_e.previewFloor||!p4NativeRun()||trainingMode||campaignMode||dailyMode||protocolRun.story)return;
    unsigned h[20];for(int i=0;i<20;i++)h[i]=P1Get(bytes+i*4);
    if(h[0]!=0x34465043u||h[1]!=g_c256.runUidLo||h[2]!=g_c256.runUidHi||
       h[3]!=(unsigned)roomSeedUsed||h[4]!=(unsigned)currentLevel||
       h[6]!=(unsigned)s_e.objCount||h[6]>ENV_WORLD_OBJ_MAX||h[7]>7||
       h[8]>EVENT_COUNT||h[10]>=ENV_OBJ_COUNT||h[11]>1||h[12]>3||h[13]>1||
       h[14]>P4_PAID||h[15]>100||h[16]>100000||h[18]>1||h[19]>0xffffffu||(!EnvP5Generation()&&h[19]))return;
    FieldP4State s={0};
    s.lo=h[1];s.hi=h[2];s.seed=h[3];s.floor=h[4];s.count=h[6];s.theme=h[7];s.eventId=h[8];
    s.previousMask=h[19];s.target=h[9];s.kind=h[10];s.used=h[11];s.relay=h[12];s.linked=h[13];
    s.phase=h[14];s.gainB=h[15];s.gainS=h[16];s.logged=h[18];
    int found=0;
    for(unsigned i=0;i<s.count;i++){
        unsigned v[12];for(int j=0;j<12;j++)v[j]=P1Get(bytes+80+48*i+j*4);
        const EnvWorldObject *o=s_e.objs+i;
        if(v[0]!=o->p1.stableId||v[1]!=(unsigned)o->kind||v[1]>=ENV_OBJ_COUNT)return;
        for(int j=2;j<12;j++)if(v[j]>100000000u)return;
        s.row[i]=(FieldP4Row){v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7],v[8],v[9],v[10],v[11]};
        s.mask|=1u<<v[1];
        if(v[0]==s.target&&v[1]==s.kind&&p4Action(s.kind))found=1;
        if(v[0]==h[17]&&v[1]==ENV_OBJ_MINE_CART&&o->cart.mode==CART260_ROLLING)s.cart=h[17];
    }
    if(s.mask!=h[5]||(s.target&&!found)||(!s.relay&&s.linked)||
       (s.phase!=P4_PAID&&(s.gainB||s.gainS))||
       (s.phase!=P4_OPEN)!=!!(s.used&&(!s.relay||s.linked)))return;
    if(s.relay&&(!CircuitIsolated()||!!CircuitPanelDone((int)s.relay-1)!=!!s.linked))return;
    if(s.phase==P4_PENDING&&(!p4StationAtExit()||air.phase==AIR_READY))return;
    s.notice=4;field=s;
}
