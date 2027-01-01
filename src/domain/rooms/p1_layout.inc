/* Preview layout has its own seed stream; never advance world, loot or AI RNG. */
static const unsigned char pTheme[8][3]={
    {ENV_OBJ_MINE_CART,ENV_OBJ_IRON_CHAIN,ENV_OBJ_HANGING_CARGO},
    {ENV_OBJ_EMERGENCY_LOCKER,ENV_OBJ_MOVABLE_SHELF,ENV_OBJ_ROLL_SHUTTER},
    {ENV_OBJ_DISTRIBUTION_BOX,ENV_OBJ_SERVICE_CAB,ENV_OBJ_BREAKER_SUB},
    {ENV_OBJ_VENT_FAN,ENV_OBJ_ISO_CURTAIN,ENV_OBJ_STEAM_VALVE},
    {ENV_OBJ_ACCESS_DOOR,ENV_OBJ_BROADCAST,ENV_OBJ_MECH_CLOCK},
    {ENV_OBJ_DECAYED_PLANK,ENV_OBJ_IRON_CHAIN,ENV_OBJ_MECH_CLOCK},
    {ENV_OBJ_BIO_MEMBRANE,ENV_OBJ_PUDDLE,ENV_OBJ_LEAK_PIPE},
    {ENV_OBJ_VENT_FAN,ENV_OBJ_HANGING_CARGO,ENV_OBJ_EMERGENCY_LOCKER}
};
int EnvP1FacilitySpawnPlan(EnvWorldObject *o,unsigned seed);
static void P1AddKind(int *list,int *n,int kind){for(int i=0;i<*n;i++)if(list[i]==kind)return;list[(*n)++]=kind;}
typedef struct{float score,x,y,fx,fy;} P1Candidate;
static int p1Sort(const void *a,const void *b){
    float x=((const P1Candidate*)a)->score,y=((const P1Candidate*)b)->score;
    if(x!=y)return x<y?1:-1;
    const P1Candidate *p=a,*q=b;
    return p->y!=q->y?(p->y<q->y?-1:1):(p->x>q->x)-(p->x<q->x);
}
static void P1Reach(unsigned char *reach){
    int q[MAP_WIDTH*MAP_HEIGHT],head=0,tail=0,j=(int)posY*MAP_WIDTH+(int)posX;
    memset(reach,0,MAP_WIDTH*MAP_HEIGHT);if(j<0||j>=MAP_WIDTH*MAP_HEIGHT)return;
    reach[j]=1;q[tail++]=j;
    while(head<tail){int n=q[head++],x=n%MAP_WIDTH,y=n/MAP_WIDTH;
        for(int k=0;k<4;k++){int a=x+shD[k][0],b=y+shD[k][1],s=b*MAP_WIDTH+a;
            if(a<1||b<1||a>=MAP_WIDTH-1||b>=MAP_HEIGHT-1||reach[s]||Blocked(a+.5f,b+.5f))continue;
            reach[s]=1;q[tail++]=s;
        }
    }
}
static int P1Doors(float x,float y){
    for(int k=0;k<2;k++){AirDoor d;if(AirGetDoor(k,&d)&&Dist2(x,y,d.x,d.y)<2.25f)return 1;}
    return 0;
}
static int P1TeachingCue(int kind){
    return kind==ENV_OBJ_MINE_CART||kind==ENV_OBJ_MOVABLE_SHELF||kind==ENV_OBJ_LIGHT_SWITCH||
        kind==ENV_OBJ_STEAM_VALVE||kind==ENV_OBJ_METAL_PIPE||kind==ENV_OBJ_IRON_CHAIN||
        kind==ENV_OBJ_SERVICE_CAB||kind==ENV_OBJ_MECH_CLOCK||kind==ENV_OBJ_EMERG_GEN;
}
static int P1SeenFromEntrance(float x,float y){
    return Dist2(x,y,posX,posY)<=36.f&&HasLOS(posX,posY,x,y);
}
static int P1EntranceCue(void){
    for(int i=0;i<s_e.objCount;i++){const EnvWorldObject *o=s_e.objs+i;
        if(o->active&&P1TeachingCue(o->kind)&&P1SeenFromEntrance(o->x,o->y))return 1;
    }return 0;
}
static int P1Place(EnvObjectKind kind,unsigned seed,int seq,float cx,float cy,unsigned char *reach){
    if(kind==ENV_OBJ_MINE_CART)return EnvCart260Place(seed,seq,cx,cy);
    P1Candidate a[MAP_WIDTH*MAP_HEIGHT];int n=0;
    int teach=kind!=ENV_OBJ_MOVABLE_SHELF&&P1TeachingCue(kind)&&!P1EntranceCue();
    for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
        if(CircuitReserved(x,y)||!reach[y*MAP_WIDTH+x]||(VerticalActive()&&VerticalReserved(x,y)))continue;
        float px=x+.5f,py=y+.5f,fx=1,fy=0;
        int solid=kind==ENV_OBJ_MOVABLE_SHELF||kind==ENV_OBJ_ROLL_SHUTTER;
        int wall=0;
        if(!solid && kind!=ENV_OBJ_HANGING_CARGO && kind!=ENV_OBJ_DECAYED_PLANK && kind!=ENV_OBJ_PUDDLE&&
           kind!=ENV_OBJ_BROKEN_GLASS && kind!=ENV_OBJ_ISO_CURTAIN){
            for(int k=0;k<4;k++)if(worldMap[y+shD[k][1]][x+shD[k][0]]){
                px+=.19f*shD[k][0];py+=.19f*shD[k][1];fx=(float)-shD[k][0];fy=(float)-shD[k][1];wall=1;break;}
        }
        if(kind==ENV_OBJ_ROLL_SHUTTER||kind==ENV_OBJ_ISO_CURTAIN)FixturePanelAxis(x,y,&fx,&fy);
        if(Dist2(px,py,posX,posY)<4.f||Dist2(px,py,cx,cy)<2.25f||P1Doors(px,py)||FixtureNearGate(px,py)||
           EnvCart260RailReserved(px,py)||!SpotClear(px,py,1.f,0,-1)||!Pred256CellSafeForHazard(px,py))continue;
        float space=FixtureSpace(px,py);if(space<3.7f)continue;
        unsigned h=ShHash(seed^((unsigned)(y*MAP_WIDTH+x+1)*83492791u)^(unsigned)(seq+1)*73856093u);
        float score=fminf(space,64.f)*.28f+(float)(h&0xffffu)/2000.f+wall*8.f;
        if(teach && P1SeenFromEntrance(px,py))score+=200.f;
        if(solid)score+=(!worldMap[y+1][x]&&!worldMap[y-1][x]&&!worldMap[y][x+1]&&!worldMap[y][x-1])*20.f;
        /* Mixed open plazas alone almost never have a sound, enclosed hide
           recess. Prefer eligible rack mouths; still sample the weighted reward
           only AFTER all collision, resources and position checks pass. */
        if(kind==ENV_OBJ_MOVABLE_SHELF){float hx,hy;
            if(ShHidePocket(px,py,&hx,&hy))score+=90.f;
        }
        a[n++]=(P1Candidate){score,px,py,fx,fy};
    }
    qsort(a,(size_t)n,sizeof(a[0]),p1Sort);
    /* Only passive wall hardware with no donor or route side effects.
       Prefer an actual entrance cue when one fits. Reuse the topology-certified
       recess builder and initialise the same persistent fixture metadata. */
    if((kind==ENV_OBJ_EMERG_GEN || kind==ENV_OBJ_LIGHT_SWITCH || !teach || n==0 || !P1SeenFromEntrance(a[0].x,a[0].y)) && (kind==ENV_OBJ_EMERG_GEN||kind==ENV_OBJ_LIGHT_SWITCH||kind==ENV_OBJ_METAL_PIPE||
       kind==ENV_OBJ_BREAKER_SUB||kind==ENV_OBJ_MECH_CLOCK||kind==ENV_OBJ_FIRE_ALARM||
       kind==ENV_OBJ_SERVICE_CAB||kind==ENV_OBJ_VENT_FAN)){
        int inlays=0;
        for(int j=0;j<s_e.objCount;j++){
            const EnvWorldObject *o=s_e.objs+j;
            if(SpatialAlcoveGeometryAt(o->x,o->y,NULL,NULL,NULL,NULL))inlays++;
        }
        if((inlays<2 || kind==ENV_OBJ_EMERG_GEN) && FixtureTryDensePocket(kind,seed,seq,cx,cy,reach)){
            EnvWorldObject *o=s_e.objs+s_e.objCount-1;
            return EnvP1FacilitySpawnPlan(o,seed^(unsigned)seq*359u);
        }
    }
    for(int j=0;j<n;j++){
        float x=a[j].x,y=a[j].y;
        if((kind==ENV_OBJ_MOVABLE_SHELF||kind==ENV_OBJ_ROLL_SHUTTER||kind==ENV_OBJ_ACCESS_DOOR||
            kind==ENV_OBJ_DECAYED_PLANK||kind==ENV_OBJ_HANGING_CARGO)&&P1ProtectedMouth(x,y))continue;
        if(kind==ENV_OBJ_EMERG_GEN){
            if(!worldMap[(int)y-(int)a[j].fy][(int)x-(int)a[j].fx] || P1ProtectedMouth(x,y))continue;
            x-=a[j].fx*.21f;y-=a[j].fy*.21f;
        }
        if(kind==ENV_OBJ_ROLL_SHUTTER&&!ShBypass(x,y,NULL))continue;
        if(kind==ENV_OBJ_MOVABLE_SHELF){
            unsigned mask=ShMask(x,y,NULL);
            if(!mask||!(mask&(mask-1u))||!ShBypass(x,y,NULL))continue;
            int stance=0;
            for(int k=0;k<4;k++){int a=(int)x+shD[k][0],b=(int)y+shD[k][1];
                if(reach[b*MAP_WIDTH+a]&&!ShBlocked(a+.5f,b+.5f,NULL)&&
                   (mask&~(1u<<k))&&HasLOS(a+.5f,b+.5f,x,y))stance++;
            }if(stance<2)continue;
        }
        PushObj(kind,x,y,a[j].fx,a[j].fy,FixtureDefaultUses(kind));
        EnvWorldObject*o=&s_e.objs[s_e.objCount-1];
        if(kind==ENV_OBJ_MOVABLE_SHELF){ShConfigure(o,seed);
            if(EnvP5Generation()&&o->p1.reward==SHELF_PLATE){memset(o,0,sizeof *o);s_e.objCount--;continue;}
        }
        else if(!EnvP1FacilitySpawnPlan(o,seed^(unsigned)seq*359u)){
            memset(o,0,sizeof *o);s_e.objCount--;continue;
        }
        return 1;
    }
    return 0;
}
#include "p5_layout.inc"
static void P1BuildFixtures(int theme,unsigned seed,float cx,float cy){
    static const int passive[]={ENV_OBJ_BROKEN_GLASS,ENV_OBJ_PUDDLE,ENV_OBJ_IRON_CHAIN,ENV_OBJ_ISO_CURTAIN};
    static const int generic[]={ENV_OBJ_LIGHT_SWITCH,ENV_OBJ_METAL_PIPE,ENV_OBJ_STEAM_VALVE,ENV_OBJ_FIRE_ALARM,
        ENV_OBJ_MECH_CLOCK,ENV_OBJ_BREAKER_SUB,ENV_OBJ_VENT_FAN,ENV_OBJ_EMERG_GEN};
    if(theme<0||theme>6)theme=0;
    if(s_e.isFinalFloor)theme=7;
    if(EnvP5Generation()){P5BuildFixtures(theme,seed,cx,cy);return;}
    int list[ENV_OBJ_COUNT],n=0;unsigned char reach[MAP_WIDTH*MAP_HEIGHT];
    memset(shDonor,0,sizeof shDonor);
    for(int j=0;j<3;j++)P1AddKind(list,&n,pTheme[theme][j]);
    P1AddKind(list,&n,ENV_OBJ_MOVABLE_SHELF);
    /* Permanent night starts dark but must leave a local manual circuit. */
    if(Sys256ExpandedAnomaly(END_ANOM_PERMA_DARK))P1AddKind(list,&n,ENV_OBJ_LIGHT_SWITCH);
    unsigned h=ShHash(seed^0x260u);
    /* Theme anchors and donor budgets stay fixed. Rotate the extra slots
       against the previous accepted layout, never against failed attempts. */
    unsigned seen=p4PreviousMask();
    int slots=3;
    for(int pass=0;pass<2;pass++)for(int j=0;j<4&&slots;j++){
        int k=passive[(j+(h%4u))%4];
        if(!!(seen&(1u<<k))!=pass)continue;
        P1AddKind(list,&n,k);slots--;
    }
    if(theme!=1&&theme!=2&&theme!=4&&theme!=7)P1AddKind(list,&n,ENV_OBJ_EMERG_GEN);
    for(int pass=0;pass<2;pass++)for(int j=0;n<12&&j<8;j++){
        int k=generic[(j+((h>>8)%8u))%8];
        if(!!(seen&(1u<<k))==pass)P1AddKind(list,&n,k);
    }
    P1Reach(reach);
    for(int i=0;i<n;i++){
        int placed=P1Place((EnvObjectKind)list[i],seed,i,cx,cy,reach);
        if(placed && (list[i]==ENV_OBJ_MOVABLE_SHELF||list[i]==ENV_OBJ_MINE_CART||
           list[i]==ENV_OBJ_ACCESS_DOOR||list[i]==ENV_OBJ_DECAYED_PLANK))P1Reach(reach);
        if(!placed)fprintf(stderr,"P1 layout: seed=%u F%d kind=%d excluded: no reachable, funded legal site\n",seed,currentLevel,list[i]);
    }
    if(!P1EntranceCue())fprintf(stderr,"P1 entrance: seed=%u F%d no legal visible teaching fixture; preserve required paths\n",seed,currentLevel);
    if(s_e.objCount<10)fprintf(stderr,"P1 density downgrade: seed=%u F%d points=%d; protected routes/budget take priority\n",seed,currentLevel,s_e.objCount);
    for(int j=0;j<s_e.objCount;j++)if(s_e.objs[j].kind==ENV_OBJ_MOVABLE_SHELF&&(s_e.objs[j].p1.flags&0x100)){
        fprintf(stderr,"P1 shelf plate only: seed=%u uid=%u; no eligible budget, through route or cover recess\n",seed,s_e.objs[j].p1.stableId);
    }
}
