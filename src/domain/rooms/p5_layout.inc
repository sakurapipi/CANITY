/* Jobs describe the requested benefit, not an unconditional spawn. Rejecting
   one candidate is safe: P1Place owns all geometry and navigation tests. */
static unsigned p5Candidates,p5Legal,p5Attempts;
unsigned EnvP5AttemptMask(void){return p5Attempts;}
unsigned EnvP5CandidateMask(void){return p5Candidates;}
unsigned EnvP5LegalMask(void){return p5Legal;}
typedef struct {unsigned seed,done,tried;int seq,count;float x,y;unsigned char reach[MAP_WIDTH*MAP_HEIGHT];} P5Layout;
static int P5Place(P5Layout *p,int k){
    unsigned bit=1u<<k;p5Candidates|=bit;
    if(p->done&bit)return 1;
    if(p->count>=12||(p->tried&bit))return 0;
    p->tried|=bit;p5Attempts|=bit;
    if(!P1Place((EnvObjectKind)k,p->seed,p->seq++,p->x,p->y,p->reach))return 0;
    p5Legal|=bit;p->done|=bit;p->count++;
    s_e.objs[s_e.objCount-1].p1.flags|=P5_EPOCH;
    if(k==ENV_OBJ_MOVABLE_SHELF||k==ENV_OBJ_ROLL_SHUTTER||k==ENV_OBJ_MINE_CART||
       k==ENV_OBJ_ACCESS_DOOR||k==ENV_OBJ_DECAYED_PLANK)P1Reach(p->reach);
    return 1;
}
static int P5Pool(P5Layout *p,const int* kinds,int n,unsigned salt){
    int ids[16],rank[16],len=0;
    for(int i=0;i<n;i++){int k=kinds[i];p5Candidates|=1u<<k;if(p->done&(1u<<k))continue;
        unsigned h=ShHash(p->seed^salt^(unsigned)k*56939u);
        int a=(int)(h%100)+35*!!(p4PreviousMask()&(1u<<k))+24*!!(p5OlderMask()&(1u<<k));
        int j=len++;while(j>0&&rank[j-1]>a){rank[j]=rank[j-1];ids[j]=ids[j-1];j--;}
        rank[j]=a;ids[j]=k;
    }
    for(int i=0;i<len;i++)if(P5Place(p,ids[i]))return 1;
    return 0;
}
static void P5BuildFixtures(int theme,unsigned seed,float cx,float cy){
    const int passive[]={ENV_OBJ_BROKEN_GLASS,ENV_OBJ_PUDDLE,ENV_OBJ_IRON_CHAIN,ENV_OBJ_ISO_CURTAIN};
    const int power[]={ENV_OBJ_EMERGENCY_LOCKER,ENV_OBJ_DISTRIBUTION_BOX,ENV_OBJ_SERVICE_CAB};
    const int defense[]={ENV_OBJ_DECAYED_PLANK,ENV_OBJ_HANGING_CARGO,ENV_OBJ_LEAK_PIPE,ENV_OBJ_STEAM_VALVE};
    const int lures[]={ENV_OBJ_BROADCAST,ENV_OBJ_MECH_CLOCK,ENV_OBJ_FIRE_ALARM,ENV_OBJ_METAL_PIPE};
    const int utility[]={ENV_OBJ_LIGHT_SWITCH,ENV_OBJ_BREAKER_SUB,ENV_OBJ_EMERG_GEN,ENV_OBJ_VENT_FAN,
                         ENV_OBJ_STEAM_VALVE,ENV_OBJ_LEAK_PIPE,ENV_OBJ_DECAYED_PLANK,ENV_OBJ_HANGING_CARGO};
    P5Layout p={.seed=seed,.x=cx,.y=cy};p5Candidates=p5Legal=p5Attempts=0;
    memset(shDonor,0,sizeof shDonor);P1Reach(p.reach);
    for(int j=0;j<3;j++)P5Place(&p,pTheme[theme][j]);
    P5Place(&p,ENV_OBJ_MOVABLE_SHELF);
    P5Place(&p,ENV_OBJ_LIGHT_SWITCH);
    if(currentLevel==2)P5Place(&p,ENV_OBJ_EMERG_GEN);
    /* Have an industrial rail with stops or a certified side-lane bypass,
       never force either into one of the objective approach cells. */
    unsigned roll=ShHash(seed^0x51f1u);
    int industrial=(theme==2||theme==7);
    if(industrial&&roll%100<58)P5Place(&p,ENV_OBJ_MINE_CART);
    if((roll>>8)%100<29)P5Place(&p,ENV_OBJ_ROLL_SHUTTER);
    if((roll>>16)%100<29)P5Place(&p,ENV_OBJ_ACCESS_DOOR);
    if(!(p.done&((1u<<ENV_OBJ_ROLL_SHUTTER)|(1u<<ENV_OBJ_ACCESS_DOOR)|(1u<<ENV_OBJ_MINE_CART))))
        P5Pool(&p,defense,4,29);
    P5Pool(&p,power,3,73);
    P5Pool(&p,passive,4,17);P5Pool(&p,lures,4,97);
    while(p.count<12&&P5Pool(&p,utility,8,181u+(unsigned)p.count)){}
    for(int i=0;i<s_e.objCount;i++){EnvWorldObject *o=s_e.objs+i;
        if(o->kind==ENV_OBJ_BROKEN_GLASS){(void)p5Reserve(o,P5_STONE);break;}
    }
    if(p.count<10)fprintf(stderr,"P5 floor=%d seed=%u: %d real fixtures, protected topology/budget kept\n",currentLevel,seed,p.count);
}
