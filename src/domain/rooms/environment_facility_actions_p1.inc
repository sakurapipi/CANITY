static int p1SetMsg(char *buf,int cap,const char *message,int result){
    if(buf&&cap>0)snprintf(buf,(size_t)cap,"%s",message);
    return result;
}
static int p1SpecialUse(int index,EnvWorldObject *o,char *buf,int cap){
#define P1MSG(en,zh,val) p1SetMsg(buf,cap,Tr(en,zh),val)
    if(o->kind==ENV_OBJ_MOVABLE_SHELF&&o->state&&(o->p1.flags&P5_STOCK))
        return p5Collect(o)?P1MSG("DRAWER SUPPLIES COLLECTED","已取抽屉补给",1):P1MSG("FULL OR EMPTY","已满或已取完",0);
    if(o->state==1 && (o->kind==ENV_OBJ_EMERGENCY_LOCKER||(o->kind==ENV_OBJ_ACCESS_DOOR&&o->p1.variant==1))&&!p1StockValid(o))
        return P1MSG("NO SUPPLIES AVAILABLE","补给不可用",0);
    switch(o->kind){
    case ENV_OBJ_LIGHT_SWITCH:case ENV_OBJ_BREAKER_SUB:
        if(!o->state&&!p1LightingPower(o->x,o->y))return P1MSG("LOCAL CIRCUIT HAS NO POWER","线路无电，无法开启",0);
        if(!o->state&&o->kind==ENV_OBJ_LIGHT_SWITCH&&!p1BranchOn(o->x,o->y))
            return P1MSG("RESTORE LOCAL BREAKER FIRST","请先恢复局部断路器",0);
        if(o->kind==ENV_OBJ_BREAKER_SUB){o->state=!o->state;o->cooldown=.5f;p1Emit(o,SK_SEARCH,10,SFX_POWER);
            return o->state?P1MSG("LOCAL CIRCUIT ON","局部线路已接通",1):P1MSG("LOCAL CIRCUIT OFF","局部线路已断开",1);}
        return -1;
    case ENV_OBJ_EMERG_GEN:
        if(o->usesLeft<=0)return P1MSG("GENERATOR EXHAUSTED","发电机已耗尽",0);
        if(battery>=(float)BatteryMax()-.001f)return P1MSG("BATTERY FULL","电量已满",0);
        o->usesLeft--;o->cooldown=10;battery=fminf(BatteryMax(),battery+.25f*BatteryMax());
        p1Emit(o,SK_SEARCH,15,SFX_CRANK);return P1MSG("FLASHLIGHT RECHARGED","发电机已为手电补电",1);
    case ENV_OBJ_SERVICE_CAB:{
        if(o->state)return P1MSG("ALREADY SERVICED","已完成检修",0);
        int legal=p1PowerHere(o->x,o->y);float gain=fminf(.15f*BatteryMax(),fmaxf(0,(float)BatteryMax()-battery));
        if(!legal&&gain<.001f)return P1MSG("LIGHT CIRCUIT OFF / BATTERY FULL","照明断电 / 电量已满",0);
        o->state=1;o->usesLeft=0;battery+=gain;p1Emit(o,SK_SEARCH,15,SFX_POWER);
        if(buf&&cap>0)snprintf(buf,(size_t)cap,"%s / %s +%.0f",legal?Tr("LOCAL LIGHT RESTORED","局部照明已恢复"):Tr("LIGHT CIRCUIT OFF","照明断电"),Tr("BATTERY","电量"),gain);
        return 1;
    }
    case ENV_OBJ_VENT_FAN:
        if(!o->state){if(!p1PowerHere(o->x,o->y))return P1MSG("FAN HAS NO POWER","风扇无电",0);
            if(!p1BranchOn(o->x,o->y))return P1MSG("RESTORE LOCAL BREAKER FIRST","请先恢复局部断路器",0);
            o->state=1;o->timer=.5f;o->cooldown=.12f;AudioPlayWorld(SFX_HUM,o->x,o->y,.4f,8,1);return P1MSG("FAN SPINNING UP","通风扇启动中",1);}
        o->state=0;o->timer=0;o->cooldown=35;return P1MSG("FAN OFF / COOLING","风扇关闭 / 冷却中",1);
    case ENV_OBJ_IRON_CHAIN:if(o->p1.flags&P5_EPOCH){
            if(!EnvP5MagneticTrigger(index,1))return 0;
            return P1MSG("CHAIN SET / 3.5s","铁链已设置 / 3.5秒",1);
        }o->cooldown=.6f;o->sway=1;p1Emit(o,SK_IMPACT,15,SFX_METAL_SCRAPE);return P1MSG("CHAIN RATTLED","铁链已拉动",1);
    case ENV_OBJ_PUDDLE:return 0;
    case ENV_OBJ_BROKEN_GLASS:case ENV_OBJ_BIO_MEMBRANE:
        if(o->state){
            if(o->kind==ENV_OBJ_BROKEN_GLASS&&(o->p1.flags&P5_STONE)&&o->p1.auxTime>0)
                return p5Collect(o)?P1MSG("STONE COLLECTED","已领取投石",1):P1MSG("INVENTORY FULL / STONE REMAINS","背包已满，可稍后领取",0);
            return 0;
        }
        o->state=1;o->usesLeft=0;
        int pending=o->kind==ENV_OBJ_BROKEN_GLASS&&(o->p1.flags&P5_STONE)&&o->p1.auxTime>0&&!p5Collect(o);
        p1Emit(o,SK_IMPACT,o->kind==ENV_OBJ_BROKEN_GLASS?4:12,o->kind==ENV_OBJ_BROKEN_GLASS?SFX_METAL_SCRAPE:SFX_HUM);
        if(pending)return P1MSG("GLASS CLEARED / INVENTORY FULL / STONE REMAINS","已扫净碎玻璃；背包已满，可稍后领取",1);
        return o->kind==ENV_OBJ_BROKEN_GLASS?P1MSG("GLASS CLEARED","已扫净碎玻璃",1):P1MSG("MEMBRANE TORN","薄膜已撕裂",1);
    case ENV_OBJ_ACCESS_DOOR:
        if(o->state){if(o->p1.variant==1&&o->state==1)return p1Grant(o)?P1MSG("SUPPLIES COLLECTED","已领取补给",1):P1MSG("FULL / SUPPLIES REMAIN","已满 / 补给保留",0);return 0;}
        o->state=1;p1Invalidate();p1Emit(o,SK_SEARCH,12,SFX_GATE);
        if(o->p1.variant==2&&o->p1.containerRef>0&&o->p1.containerRef<=hideSpotCount){hideSpots[o->p1.containerRef-1].active=1;SpatialAnchorRebuildForFloor(roomSeedUsed,currentLevel);}
        return p1SetMsg(buf,cap,o->p1.variant==0?Tr("SHORTCUT OPEN","捷径已开启"):o->p1.variant==1?Tr("SUPPLY NICHE OPEN","补给壁龛已打开"):Tr("HIDING SPACE OPEN","隐蔽空间已开启"),1);
    case ENV_OBJ_LEAK_PIPE:
        if(o->state)return 0;
        o->usesLeft=0;o->state=1;o->timer=5;p1Emit(o,SK_IMPACT,18,SFX_HUM);return P1MSG("PRESSURE JET / 5s","高压喷流 / 5秒",1);
    case ENV_OBJ_HANGING_CARGO:
        if(o->state)return 0;
        o->state=1;o->timer=.8f;o->usesLeft=0;AudioPlayWorld(SFX_CRANK,o->x,o->y,.45f,8,1);return P1MSG("CARGO FALLING / STAND CLEAR","货物将坠落，请避开",1);
    case ENV_OBJ_BROADCAST:
        if(!EnvP1BroadcastStart(index))return 0;
        AudioPlayWorld(SFX_PICKUP,o->x,o->y,.25f,2,0);return P1MSG("REMOTE SPEAKER ARMED / 3s","远端喇叭已启动 / 3秒",1);
    case ENV_OBJ_DISTRIBUTION_BOX:
        if(!o->state){o->state=1;o->p1.choice=0;o->p1.hold=.12f;return P1MSG("SELECT LEFT / RIGHT, INTERACT TO CONFIRM","左右选择，再次交互确认",1);}
        if(o->state!=1)return P1MSG("ALREADY USED","已使用",0);
        if(o->p1.hold>0)return P1MSG("SELECT BEFORE CONFIRMING","请先选择",0);
        if(o->p1.choice==1&&battery>=BatteryMax()-.001f)return P1MSG("BATTERY FULL / CHOOSE AGAIN","电量已满，请重新选择",0);
        if(o->p1.choice==0&&!p1PowerHere(o->x,o->y))return P1MSG("NO LOCAL POWER / CHOOSE AGAIN","局部断电，请重新选择",0);
        o->usesLeft=0;o->state=2+o->p1.choice;
        if(o->state==3)battery=fminf(BatteryMax(),battery+.25f*BatteryMax());
        if(o->state==4)o->timer=2;
        AudioPlayWorld(SFX_PICKUP,o->x,o->y,.4f,5,1);return p1SetMsg(buf,cap,o->state==2?Tr("LOCAL POWER ON","局部照明已开启"):o->state==3?Tr("FLASHLIGHT RECHARGED","手电已补电"):Tr("NOISE ARMED / 2s","声诱就绪 / 2秒"),1);
    case ENV_OBJ_EMERGENCY_LOCKER:
        if(!o->state){o->state=1;p1Emit(o,SK_SEARCH,8,SFX_CRANK);return P1MSG("OPEN / TAKE SUPPLIES","已打开 / 可领取补给",1);}
        if(o->state!=1)return 0;
        return p1Grant(o)?P1MSG("SUPPLIES COLLECTED","已领取补给",1):P1MSG("FULL / SUPPLIES REMAIN","已满 / 补给保留",0);
    case ENV_OBJ_DECAYED_PLANK:
        if(o->state)return 0;
        o->state=1;o->usesLeft=0;p1Invalidate();p1Emit(o,SK_IMPACT,16,SFX_GATE);return P1MSG("PLANKS BROKEN / PATH OPEN","木板已拆除 / 通路开启",1);
    default:return -1;
    }
#undef P1MSG
}
static int p1NearHunter(const EnvWorldObject *o){
    Monster *m[MON_HUNTER_MAX+LIGHTBEAST_MAX+4];int n=MonsterCollect(m,(int)(sizeof m/sizeof *m),1);
    for(int j=0;j<n;j++)if(m[j]->active&&m[j]->state==1&&m[j]->stun<=0&&Dist2(m[j]->x,m[j]->y,o->x,o->y)<1.22f&&p1InteractionSight(o,m[j]->x,m[j]->y))return 1;
    return 0;
}
static int p1SpecialTick(int idx,EnvWorldObject *o,float dt){
    if(o->kind==ENV_OBJ_IRON_CHAIN&&(o->p1.flags&P5_EPOCH)){
        if(o->p1.hold>0&&(Dist2(posX,posY,o->x,o->y)>.72f*.72f||!VerticalContact(posX,posY,o->x,o->y)))o->p1.hold=0;
        if(o->state==1&&(o->timer=fmaxf(0,o->timer-dt))<=0){
            o->state=0;o->p1.hold=0;o->sway=1;o->cooldown=12;p1Emit(o,SK_IMPACT,15,SFX_METAL_SCRAPE);p4Commit(idx,0);
        }return 1;
    }
    if(o->kind==ENV_OBJ_DECAYED_PLANK){
        if(!o->state){o->p1.hold=p1NearHunter(o)?o->p1.hold+dt:0;
            if(o->p1.hold>=3)p1SpecialUse(idx,o,NULL,0);}return 1;}
    if(o->kind==ENV_OBJ_DISTRIBUTION_BOX&&o->state==1){
        o->p1.hold=fmaxf(0,o->p1.hold-dt);
        if(hiddenIn>=0||lockActive||Env256FindNearestObject(posX,posY,1.8f)!=idx)o->state=0;
        return 1;
    }
    if(o->kind!=ENV_OBJ_VENT_FAN&&o->kind!=ENV_OBJ_LEAK_PIPE&&o->kind!=ENV_OBJ_HANGING_CARGO&&o->kind!=ENV_OBJ_BROADCAST&&o->kind!=ENV_OBJ_DISTRIBUTION_BOX)return 0;
    if(o->kind==ENV_OBJ_VENT_FAN&&o->state&&!p1FacilityPower(o->x,o->y)){
        o->state=0;o->timer=0;o->cooldown=35;return 1;
    }
    if(o->timer<=0)return 1;
    float prev=o->timer;o->timer=fmaxf(0,prev-dt);
    if(o->kind==ENV_OBJ_BROADCAST&&o->state==2&&o->timer>0&&(int)ceilf(prev/2)>(int)ceilf(o->timer/2)){
        EnvP1FixtureSound(SK_REMOTE,o->p1.pairX,o->p1.pairY,20,-1);
        AudioPlayWorld(SFX_ECHO,o->p1.pairX,o->p1.pairY,.68f,20,2);}
    if(o->timer>0)return 1;
    if(o->kind==ENV_OBJ_VENT_FAN){
        if(o->state==1){o->state=2;o->timer=12;p4Commit(idx,0);AudioPlayWorld(SFX_HUM,o->x,o->y,.5f,9,1);}
        else{o->state=0;o->cooldown=35;}
    }else if(o->kind==ENV_OBJ_LEAK_PIPE)o->state=2;
    else if(o->kind==ENV_OBJ_BROADCAST){
        if(o->state==1){o->state=2;o->timer=6;p4Commit(idx,0);EnvP1FixtureSound(SK_REMOTE,o->p1.pairX,o->p1.pairY,20,-1);
            AudioPlayWorld(SFX_ECHO,o->p1.pairX,o->p1.pairY,.68f,20,2);}else o->state=3;
    }else if(o->kind==ENV_OBJ_DISTRIBUTION_BOX){o->state=5;if(o->p1.flags&P5_EPOCH)p4Commit(idx,0);p1Emit(o,SK_LURE,18,SFX_ECHO);}
    else if(o->state==1){
        if(Dist2(o->x,o->y,posX,posY)<.95f){o->timer=.25f;return 1;}
        Monster *mon[MON_HUNTER_MAX+LIGHTBEAST_MAX+4];int n=MonsterCollect(mon,(int)(sizeof mon/sizeof *mon),1);
        for(int j=0;j<n;j++)if(mon[j]->active&&Dist2(o->x,o->y,mon[j]->x,mon[j]->y)<1.44f&&HasLOS(o->x,o->y,mon[j]->x,mon[j]->y))mon[j]->stun=fmaxf(mon[j]->stun,2.5f);
        o->state=2;o->timer=8;p4Commit(idx,0);p1Invalidate();p1Emit(o,SK_IMPACT,22,SFX_GATE);
    }else{o->state=3;p1Invalidate();}
    return 1;
}
