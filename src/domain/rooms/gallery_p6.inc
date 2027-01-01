/* The walls are physical map cells; the room flag only supplies their trim.
   Work on the generator buffer and publish the metadata after connectivity
   succeeds. Candidate selection uses no gameplay/reward RNG. */
static int compactGallery(void){
    int sl=VHSlot(currentLevel),preferred=(sl==3||sl==7||sl==8)?1:0;
    int material=RoomThemeMaterialForFloor(currentLevel),kind=sl==8?HATCH_POWER:RoomThemeForMaterial(material);
    if(kind<0)return 0;
    unsigned rs=(unsigned)roomSeedUsed ^ ((unsigned)sl*2654435761u);
    int original[MAP_HEIGHT][MAP_WIDTH];memcpy(original,worldMap,sizeof original);
    const int w0=sl==8?6:5,h0=4;
    for(int wing=0;wing<2;wing++)for(int bypass=0;bypass<2;bypass++)for(int k=0;k<1024;k++){
        int deck=wing?1-preferred:preferred;
        unsigned c=(rs%1024u+(unsigned)k*137u)%1024u;
        int x=2+(int)(c%32),y=2+(int)(c/32);
        for(int rot=0;rot<4;rot++){
            int turn=(rot+(int)(rs>>30))&3,w=(turn&1)?h0:w0,h=(turn&1)?w0:h0;
            int l=x-1,r=x+w,t=y-1,b=y+h,usable=1;
            if(l-bypass<1||t-bypass<1||r+bypass>=35||b+bypass>=35)continue;
            for(int j=t-bypass;j<=b+bypass&&usable;j++)for(int i=l-bypass;i<=r+bypass;i++){
                if(VHDeck(i,j)!=deck||VerticalReserved(i,j)||VerticalStair(i,j)||AirReserved(i,j)||
                   (i<=3&&j<=3) || (sl==8&&i>=25&&i<=29&&j<=4)){usable=0;break;}
            }
            if(!usable)continue;
            int hits=0;
            for(int j=t;j<=b;j++)for(int i=l;i<=r;i++)hits+=!original[j][i];
            if(hits<(w*h)/3)continue;
            int gx=(turn==1?r:turn==3?l:x+(w-2)/2),gy=(turn==0?t:turn==2?b:y+(h-2)/2);
            const int dx[]={0,1,0,-1},dy[]={-1,0,1,0};
            int ex=gx+dx[turn],ey=gy+dy[turn],ex2=ex+!(turn&1),ey2=ey+(turn&1);
            if(ex<=0||ey<=0||ex2>=35||ey2>=35||AirReserved(ex,ey)||AirReserved(ex2,ey2)||
               VHDeck(ex,ey)!=deck||VHDeck(ex2,ey2)!=deck||
               (!bypass && original[ey][ex] && original[ey2][ex2]))continue;
            memcpy(worldMap,original,sizeof original);
            if(bypass){
                for(int j=t-1;j<=b+1;j++)for(int i=l-1;i<=r+1;i++)
                    if(i==l-1||i==r+1||j==t-1||j==b+1)worldMap[j][i]=0;
            }
            for(int j=t;j<=b;j++)for(int i=l;i<=r;i++)
                worldMap[j][i]=(i==l||i==r||j==t||j==b);
            worldMap[gy][gx]=worldMap[gy+(turn&1)][gx+!(turn&1)]=0;
            worldMap[ey][ex]=worldMap[ey2][ex2]=0;
            if(!VerticalConnected()){memcpy(worldMap,original,sizeof original);continue;}
            float cx=x+w/2+.5f,cy=y+h/2+.5f;
            if(HatchAdd(cx,cy,kind,material)<0){memcpy(worldMap,original,sizeof original);return 0;}
            CellMetaFillRoom(x,y,w,h,1,material,ACOUSTIC_DEFAULT,CELLFLAG_ROOM_V2);
            for(int j=t;j<=b;j++)for(int i=l;i<=r;i++)if((i==l||i==r||j==t||j==b)&&worldMap[j][i]){
                cellMeta[j][i].flags|=CELLFLAG_ROOMWALL|CELLFLAG_ROOM_V2;
                cellMeta[j][i].themeId=(unsigned char)material;
            }
            RoomPropAdd(cx,cy,ROOMPROP_LANDMARK_FIRST+kind);
            RoomPropAdd(x+.5f,y+1.5f,ROOMPROP_CONTROL_FIRST+kind*2);
            RoomPropAdd(x+w-.5f,y+h-1.5f,ROOMPROP_CONTROL_FIRST+kind*2+1);
            roomCount=1;RoomThemeBind();return 1;
        }
    }
    memcpy(worldMap,original,sizeof original);return 0;
}
