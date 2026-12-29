/* Untransformed static wall chunks, indexed by floor cell and direction.
   Grid exposure, door, stair and aperture checks precede every lookup.
   Deck lift, gallery projection, power, trim caps and animated props remain
   frame-local. The deterministic finish depends only on the oriented cell,
   material and story flag; even a regenerated layout can reuse that face. */
enum { WALL_BANK_SIZE=131072 };
typedef struct {
    unsigned offset,count,bank,epoch;
    int material,story;
} WallChunk3;
static WallChunk3 wallChunks3[MAP_HEIGHT][MAP_WIDTH][4];
static VolVertex wallBank3[2][WALL_BANK_SIZE];
static unsigned wallEpoch3[2]={1,1},wallBankIndex3,wallUsed3;
static void cachedFinish3(int x,int y,int side,V3 a,V3 b,float roof,int mat,unsigned seed){
    if(mat/3==6 && !storyMaterialActive){
        wallFinish3(a,b,roof,mat,seed);
        return;
    }
    WallChunk3 *c=&wallChunks3[y][x][side];
    if(c->epoch==wallEpoch3[c->bank] && c->material==mat && c->story==storyMaterialActive){
        if(!reserve3((int)c->count))return;
        memcpy(verts+vertCount,wallBank3[c->bank]+c->offset,c->count*sizeof *verts);
        vertCount+=(int)c->count;
        ++volumeCost.hits;
        return;
    }
    ++volumeCost.misses;
    int start=vertCount;
    wallFinish3(a,b,roof,mat,seed);
    unsigned n=(unsigned)(vertCount-start);
    if(sceneFailed || !n || n>WALL_BANK_SIZE)return;
    if(n>WALL_BANK_SIZE-wallUsed3){
        wallBankIndex3^=1u;
        wallUsed3=0;
        if(!++wallEpoch3[wallBankIndex3]){
            memset(wallChunks3,0,sizeof wallChunks3);
            wallEpoch3[wallBankIndex3]=1;
        }
    }
    memcpy(wallBank3[wallBankIndex3]+wallUsed3,verts+start,n*sizeof *verts);
    *c=(WallChunk3){wallUsed3,n,wallBankIndex3,wallEpoch3[wallBankIndex3],mat,storyMaterialActive};
    wallUsed3+=n;
}
