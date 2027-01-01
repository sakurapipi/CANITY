/* Exterior annexes. Atlas ownership ends at the wall face. Even while the
 * camera is in a cabin, the sector avatar anchor is always a legal tile. */
static int mazeFloor6(int x,int y){
    return x>0 && y>0 && x<MAP_WIDTH-1 && y<MAP_HEIGHT-1 &&
        !worldMap[y][x] && !VHDeck(x,y) && !VerticalStair(x,y) && !VHAperture(x,y);
}
static int reserved6(int x,int y){
    for(int i=0;i<2;i++){
        AirDoor d=socketsP6[i];if(!d.nx)continue;
        int a=(int)d.x,b=(int)d.y;
        if(y==b && (x==a || x==a-d.nx || x==a+d.nx || (i==1&&x==a-2*d.nx)))return 1;
    }return 0;
}
int AirP6SpawnReserved(float x,float y){
    return extLayout && isfinite(x) && isfinite(y) && x>=0 && x<MAP_WIDTH &&
        y>=0 && y<MAP_HEIGHT && reserved6((int)x,(int)y);
}
static int stationVacant6(int x,int y){
    if(x<0||y<0||x>=MAP_WIDTH||y>=MAP_HEIGHT)return 0;
    if(cellMeta[y][x].roomId || (cellMeta[y][x].flags&CELLFLAG_ROOMWALL) || PropBlocksAt(x,y))return 0;
    for(int k=0;k<roomPropCount;k++)if(roomProps[k].active && (int)roomProps[k].x==x && (int)roomProps[k].y==y)return 0;
    return 1;
}
static AirDoor dock6(int x,int y,int nx){
    return (AirDoor){x+.5f+.494f*nx,y+.5f,nx,0};
}
static void planExternal(void){
    memset(socketsP6,0,sizeof socketsP6);
    if(!extLayout)return;
    unsigned char reach[MAP_HEIGHT][MAP_WIDTH]={{0}};
    int q[MAP_WIDTH*MAP_HEIGHT],head=0,tail=0;
    /* 1F spawn anchor belongs to the fixed generated maze even if the old
       station was visited. Avoid selecting a wall on another atlas floor. */
    if(mazeFloor6(1,1)){reach[1][1]=1;q[tail++]=MAP_WIDTH+1;}
    while(head<tail){
        int cell=q[head++],x=cell%MAP_WIDTH,y=cell/MAP_WIDTH;
        for(int j=0;j<4;j++){int a=x+ax4[j],b=y+ay4[j];
            if(mazeFloor6(a,b)&&!reach[b][a]){reach[b][a]=1;q[tail++]=b*MAP_WIDTH+a;}
        }
    }
    for(int i=0;i<2;i++){
        if(i?currentLevel<=1:!AirP6HasOutgoing())continue;
        int nx=i?-1:1,best=-999999;
        for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
            if(!reach[y][x] || !mazeFloor6(x-nx,y) || !reach[y][x-nx] || (i&&(!mazeFloor6(x-2*nx,y)||!reach[y][x-2*nx])) ||
               !worldMap[y][x+nx] || VerticalStair(x+nx,y) ||
               !stationVacant6(x,y)||!stationVacant6(x-nx,y)||!stationVacant6(x+nx,y)||(i&&!stationVacant6(x-2*nx,y)))continue;
            /* Choose the furthest true contour at this Y on deck one.
               Lower X is better on west; private deterministic tie breaker. */
            int rim=1;
            for(int a=x+nx;a>0&&a<MAP_WIDTH-1;a+=nx)
                if(!VHDeck(a,y)&&!worldMap[y][a]){rim=0;break;}
            int score=rim*100000+(i?MAP_WIDTH-x:x)*1024+
                (int)(((unsigned)roomSeedUsed^((unsigned)y*2654435761u+7919u*i))%997u);
            if(score>best){best=score;socketsP6[i]=dock6(x,y,nx);}
        }
        /* Independent fallback: extend two cells of a reachable horizontal
           approach into a formerly solid, same-deck legal row, never cross
           a stair, outer boundary or chamber on a different deck. */
        if(socketsP6[i].nx)continue;
        for(int k=0;k<tail&&!socketsP6[i].nx;k++){
            int y=q[k]/MAP_WIDTH,x=q[k]%MAP_WIDTH,a=x+nx,b=a+nx;
            if(a<=0||a>=MAP_WIDTH-1||b<0||b>=MAP_WIDTH||VHDeck(a,y)||
               VerticalStair(a,y)||VerticalStair(b,y)||!worldMap[y][b]||!stationVacant6(a,y)||!stationVacant6(b,y)||!stationVacant6(x,y)||
               (i&&(!mazeFloor6(x-nx,y)||!stationVacant6(x-nx,y))))continue;
            worldMap[y][a]=0;socketsP6[i]=dock6(a,y,nx);
            fprintf(stderr,"P6 station template seed=%d floor=%d side=%d\n",roomSeedUsed,currentLevel,i);
        }
    }
}
int AirP6Capture(AirStationWireP6 *o){
    if(!o||!extLayout)return 0;
    *o=(AirStationWireP6){1,1,(unsigned)currentLevel,air.phase?(AirArriving()?AIR_P6_WEST:AIR_P6_EAST):AIR_P6_MAZE,
       socketsP6[1].nx?(int)socketsP6[1].x:-1,socketsP6[1].nx?(int)socketsP6[1].y:-1,
       socketsP6[0].nx?(int)socketsP6[0].x:-1,socketsP6[0].nx?(int)socketsP6[0].y:-1,
       air.phase?air.x:0,air.phase?air.y:0,(unsigned)extRest,(unsigned)extSkip,{{0}}};
    memcpy(o->special,specials6,sizeof o->special);return 1;
}


int AirP6Restore(const AirStationWireP6 *i){
    if(!i){extLayout=extRest=extSkip=specialRestore6=0;memset(socketsP6,0,sizeof socketsP6);memset(specials6,0,sizeof specials6);return 1;}
    if(!AirP6Validate(i)||i->floor!=(unsigned)currentLevel)return 0;
    extLayout=1;extRest=(int)i->restUsed;extSkip=(int)i->skipPending;
    socketsP6[0]=i->eastX>0?dock6(i->eastX,i->eastY,1):(AirDoor){0};
    socketsP6[1]=i->westX>0?dock6(i->westX,i->westY,-1):(AirDoor){0};
    if(i->region){air.x=i->u;air.y=i->v;}
    memcpy(specials6,i->special,sizeof specials6);memcpy(loadedSpecials6,i->special,sizeof loadedSpecials6);specialRestore6=1;
    return 1;
}
