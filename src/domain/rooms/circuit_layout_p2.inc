/* Each path runs from the relay towards the clue post. The path is the
   only authority for the two rendering backends, placement and persistence. */
enum { P2_PLANS=6, LINE_MIN=10, LINE_MAX=17 };
typedef struct { unsigned char len,dir[LINE_MAX]; } FeederPath;
static FeederPath paths[3];
static int p2Sector(int pos){
    int x=pos%MAP_WIDTH,y=pos/MAP_WIDTH;
    if(VHTriple())return VHDeck(x,y);
    int u=abs(x-grid257.start%MAP_WIDTH),v=abs(y-grid257.start/MAP_WIDTH);
    return 2*v<u?0:2*u<v?2:1;
}
static int cableAllowed(int pos,int wire,int plan){
    int x=pos%MAP_WIDTH,y=pos/MAP_WIDTH;
    if(x<1 || x>=MAP_WIDTH-1 || y<1 || y>=MAP_HEIGHT-1 || worldMap[y][x] || deck[pos])return 0;
    if(abs(x-grid257.start%MAP_WIDTH)+abs(y-grid257.start/MAP_WIDTH)<(plan%2?6:8))return 0;
    if(AirReserved(x,y) || VerticalStair(x,y) || (VHTriple() && VHDeck(x,y)!=wire))return 0;
    if(plan<2 && p2Sector(pos)!=wire)return 0;
    if(cell(breaker.x,breaker.y)==pos || cell(exitX,exitY)==pos)return 0;
    return 1;
}
int CircuitReserved(int x,int y){
    if(AirReserved(x,y))return 1;
    if(!CircuitIsolated() || (unsigned)x>=MAP_WIDTH || (unsigned)y>=MAP_HEIGHT)return 0;
    int pos=y*MAP_WIDTH+x;
    return deck[pos]!=0 || pos==cell(breaker.x,breaker.y);
}
static void clearWires(void){
    memset(deck,0,sizeof deck);memset(cable,0,sizeof cable);
    memset(paths,0,sizeof paths);memset(relayDir,0,sizeof relayDir);
    for(int n=0;n<3;n++)posts[n]=-1;
}
static int neighbour(int p,int k){
    return p+dx[k]+dy[k]*MAP_WIDTH;
}
static void removeFeeder(int w){
    int p=mouth(grid257.panel[w]);
    for(int n=0;n<=paths[w].len;n++){
        deck[p]=0;relayDir[p]=0;memset(cable[p],0,sizeof cable[p]);
        if(n<paths[w].len)p=neighbour(p,paths[w].dir[n]);
    }
    paths[w]=(FeederPath){0};posts[w]=-1;
}
static int installFeeder(int w,int plan,FeederPath path){
    int cells[LINE_MAX+1],p=mouth(grid257.panel[w]);
    if(path.len<LINE_MIN || path.len>LINE_MAX)return 0;
    for(int i=0;i<=path.len;i++){
        if((unsigned)p>=CELLS || !cableAllowed(p,w,plan))return 0;
        for(int j=0;j<i;j++)if(cells[j]==p)return 0;
        cells[i]=p;
        if(i<path.len)p=neighbour(p,path.dir[i]);
    }
    paths[w]=path;posts[w]=p;
    for(int n=0;n<path.len;n++){
        int k=path.dir[n],a=cells[n],b=cells[n+1];
        if(n%3==1 && n+1<path.len)relayDir[b]=(unsigned char)(1+(k^2));
        cable[a][k]|=1u<<w;cable[b][k^2]|=1u<<w;
        deck[a]|=1u<<(4*w+k);deck[b]|=1u<<(4*w+(k^2));
    }
    return 1;
}
/* A blocked post is not a blocked wire. During placement filter occupied
   cells before ranking destinations. The old unencoded P2 path retains
   the original wall-only tie break to support snapshots of that revision. */
static int traceFeeder(int wire,int plan,const int *access,int variant){
    int root=mouth(grid257.panel[wire]);
    if((unsigned)root>=CELLS || !cableAllowed(root,wire,plan))return 0;
    int q[CELLS],h=0,t=0,post=-1,best=-100000;
    memset(parent,-1,sizeof parent);
    parent[root]=root;steps[root]=0;q[t++]=root;
    while(h<t){
        int p=q[h++],x=p%MAP_WIDTH,y=p/MAP_WIDTH;
        if(steps[p]>=LINE_MIN && (!access || SpotClear(x+.5f,y+.5f,.72f,0,-1))){
            int desired=variant?LINE_MIN:12+(root+wire*23)%6;
            int rank=60-abs(steps[p]-desired)*4+(p2Sector(p)==wire?10:0);
            rank+=worldMap[y][x+1] || worldMap[y+1][x] || worldMap[y][x-1] || worldMap[y-1][x];
            if(rank>best){best=rank;post=p;}
        }
        if(steps[p]==LINE_MAX)continue;
        for(int a=0;a<4;a++){
            int k=(a+wire+root+2*variant)%4,j=neighbour(p,k);
            if(parent[j]>=0 || (access && access[j]<0) || !cableAllowed(j,wire,plan))continue;
            parent[j]=p;steps[j]=steps[p]+1;q[t++]=j;
        }
    }
    if(post<0)return 0;
    FeederPath path={0};
    path.len=(unsigned char)steps[post];
    for(int p=post;p!=root;p=parent[p]){
        int d=p-parent[p];
        path.dir[steps[p]-1]=(unsigned char)(d==1?0:d==-1?2:d==MAP_WIDTH?1:3);
    }
    return installFeeder(wire,plan,path);
}
static int restoreIslands(const FeederPath *stored){
    clearWires();
    int plan=grid257.panel[3].recess>>PLAN_SHIFT;
    for(int w=0;w<3;w++){
        if(!(stored?installFeeder(w,plan,stored[w]):traceFeeder(w,plan,NULL,0))){
            clearWires();return 0;
        }
    }
    return 1;
}
typedef struct {int rank;Relay257 r;} PanelSite;
static int comparePanels(const void *a,const void *b){
    const PanelSite *x=a,*y=b;
    if(x->rank!=y->rank)return y->rank-x->rank;
    return mouth(x->r)-mouth(y->r);
}
/* Scratch storage is bounded by the map. Keep it off the Web stack.
   A constrained branch gets a chance to displace a greedy earlier cable. */
static PanelSite sites[3][CELLS];
static int rankRelays(int wire,int plan,const int *access){
    PanelSite *list=sites[wire];int n=0;
    for(int y=1;y<AirSpan()-1;y++)for(int x=1;x<AirSpan()-1;x++){
        int pos=y*MAP_WIDTH+x;
        if(access[pos]<0 || !cableAllowed(pos,wire,plan))continue;
        if(plan<4 && p2Sector(pos)!=wire)continue;
        if(plan>=4 && !VHTriple()){
            /* Rotate the sector boundaries on heavily obstructed maps. */
            int u=abs(x-grid257.start%MAP_WIDTH),v=abs(y-grid257.start/MAP_WIDTH);
            if((3*v<2*u?0:3*u<2*v?2:1)!=wire)continue;
        }
        float cx=x+.5f,cy=y+.5f;
        if(!clearOfDevices(cx,cy,wire) || !SpotClear(cx,cy,1.f,0,-1))continue;
        for(int k=0;k<4;k++){
            if(!worldMap[y-dy[k]][x-dx[k]])continue;
            float px=cx-.36f*dx[k],py=cy-.36f*dy[k];
            if(!SpotClear(px,py,.85f,0,-1))continue;
            /* Compaction changes which feeder routes are feasible. Preserve
               distinct sector terminals as a hard placement criterion,
               rather than hoping the rank bonus happens to separate them. */
            if(VHCompactLayout()){
                int separated=1;
                for(int m=0;m<wire;m++)
                    if(Dist2(px,py,grid257.panel[m].x,grid257.panel[m].y)<25.f){separated=0;break;}
                if(!separated)continue;
            }
            int score=(p2Sector(pos)==wire?300:0)+2*access[pos];
            for(int m=0;m<wire;m++)
                score+=(int)fminf(30.f,sqrtf(Dist2(px,py,grid257.panel[m].x,grid257.panel[m].y)));
            list[n++]=(PanelSite){score,{px,py,k,0}};
            break;
        }
    }
    qsort(list,n,sizeof(list[0]),comparePanels);
    return n;
}
static int chooseRelay(int wire,int plan,const int *access,int *remaining){
    int n=rankRelays(wire,plan,access);
    int branches=0;
    for(int variant=0;variant<2;variant++)for(int i=0;i<n;i++){
        if(*remaining<=0)return 0;
        --*remaining;
        grid257.panel[wire]=sites[wire][i].r;
        if(!traceFeeder(wire,plan,access,variant))continue;
        if(wire==2 || chooseRelay(wire+1,plan,access,remaining))return 1;
        removeFeeder(wire);
        /* On the tower each deck is independent. Retrying the previous
           deck cannot repair a failure on the next one. */
        if(VHTriple() || ++branches>=8)return 0;
    }
    return 0;
}
static int buildIslands(void){
    int access[CELLS];
    flood(grid257.start,1);
    for(int i=0;i<CELLS;i++)access[i]=parent[i]<0?-1:steps[i];
    const SpatialAnchor *anchor=SpatialAnchorFind(ANCHOR_BREAKER,0);
    int approach=anchor?cell(anchor->approachX,anchor->approachY):cell(breaker.x,breaker.y);
    if(approach<0 || access[approach]<0)return 0;
    for(int plan=0;plan<(VHTriple()?2:P2_PLANS);plan++){
        clearWires();
        grid257.panel[3].recess=plan<<PLAN_SHIFT;
        int remaining=CELLS;
        if(chooseRelay(0,plan,access,&remaining))return 1;
    }
    clearWires();
    return 0;
}
