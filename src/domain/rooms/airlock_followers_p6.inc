/* Special pursuers use the same portal as the five ordinary monsters.
 * Keep their real sector anchors on this side until admission. The only
 * cabin-only state lives here, never in the map arrays. */
static int specialPose6(int i,float *x,float *y){
    switch(i){
    case 0:*x=WardenX();*y=WardenY();return WardenActive();
    case 1:*x=SpiderX();*y=SpiderY();return SpiderActive();
    case 2:*x=ScavengerX();*y=ScavengerY();return ScavengerActive();
    case 3:*x=CollectorX();*y=CollectorY();return CollectorActive();
    default:*x=parasite.x;*y=parasite.y;return parasite.active;
    }
}
static void moveSpecial6(int i,float x,float y,float stun){
    switch(i){
    case 0:WardenCart260(x,y,stun);break;
    case 1:SpiderCart260(x,y,stun);break;
    case 2:ScavengerCart260(x,y,stun);break;
    case 3:CollectorCart260(x,y,stun);break;
    default:parasite.x=x;parasite.y=y;parasite.stun=fmaxf(stun,parasite.stun);parasite.repath=0;break;
    }
}
static void tickSpecials6(float dt){
    for(int k=0;k<AIR_P6_SPECIAL_COUNT;k++){
        AirP6ActorWire *a=&specials6[k];
        if(!a->entered){
            if(hiding7 || doorGrace7>0)continue;
            if((air.phase!=AIR_ENTRY&&air.phase!=AIR_SEAL)||AirEntryOpening()*1.25f<1.02f)continue;
            static const int slots[]={EVO_WARDEN,EVO_SPIDER,EVO_SCAV,EVO_COLLECTOR};
            if(k<4 && Pred256GetAction(slots[k])==PRED_ACT_STAGGER&&Pred256ActionRemaining(slots[k])>.001f)continue;
            float x,y;if(!specialPose6(k,&x,&y)||!isfinite(x)||!isfinite(y))continue;
            int cx=(int)x,cy=(int)y;if(cx<1||cy<1||cx>=MAP_WIDTH-1||cy>=MAP_HEIGHT-1||!AiAnchorCell(x,y,&cx,&cy))continue;
            int d=distanceToHatch[cy][cx];if(d<0||d>8)continue;
            float tx=exitX,ty=exitY,speed=k==0?2.2f:k==1?2.8f:1.9f;
            if(d>0){
                int j=0;for(;j<4;j++){
                    int nx=cx+ax4[j],ny=cy+ay4[j];
                    if(nx<1||ny<1||nx>=MAP_WIDTH-1||ny>=MAP_HEIGHT-1)continue;
                    if(distanceToHatch[ny][nx]==d-1&&AiLaneClear(x,y,nx+.5f,ny+.5f))break;
                }
                tx=cx+.5f+(j<4?ax4[j]:0);ty=cy+.5f+(j<4?ay4[j]:0);
            }
            if(d==0&&inMouth(x,y)&&AiLaneClear(x,y,tx,ty)){
                *a=(AirP6ActorWire){1,1.24f,transferY(x,y),.55f,0,speed};
                PlaySfx(SFX_STEP,.43f);
            }else{
                AIMoveToward(&x,&y,tx,ty,speed,fminf(dt,hypotf(tx-x,ty-y)/speed));
                moveSpecial6(k,x,y,0);continue;
            }
        }
        if(a->stun>0){a->stun=fmaxf(0,a->stun-dt);continue;}
        float tx=air.x,ty=air.y;
        if(AirLocker7()){tx=2.6f+1.12f*cosf(air.time*.76f+k);ty=2.71f+.28f*sinf(air.time+k);}
        AirP6EffectTarget(k+AIR_THREAT_SLOTS,a->x,a->y,&tx,&ty);
        if(retiring7()){
            if(backOutside7(k+AIR_THREAT_SLOTS,a->x,a->y,dt))continue;
            tx=AirEntryOpening()>.92f?1.19f:1.65f;ty=2.5f;
        }
        if(!cabinClear(a->x,a->y,tx,ty)){ty=fminf(3.2f,fmaxf(1.51f,ty));if(a->y<1.43f||a->y>3.28f)tx=a->x;}
        float dx=tx-a->x,dy=ty-a->y,dist=hypotf(dx,dy);
        float step=fminf(a->speed*dt*AirP6EffectSpeed(k+AIR_THREAT_SLOTS,a->x,a->y),fmaxf(0,dist-(hiding7?0:.53f)))/fmaxf(.001f,dist);
        AirFollower v={1,a->x,a->y,a->hit};moveFollower(&v,dx*step,dy*step);a->x=v.x;a->y=v.y;
        a->hit=fmaxf(0,a->hit-dt);
        if(contact7(k+AIR_THREAT_SLOTS,a->x,a->y,dt,&a->hit)){
            float loss=k==0?12.f:k==1?9.f:8.f;
            if(k==1)AirP6EffectSpawnWeb(air.x,air.y,8.f);
            sanity=fmaxf(0,sanity-Plan20PawnInterruptHit(RelicContactLoss(ProtocolContactLoss(loss*RunDamageTakenMul()*BenchFearDamageMul(),loss),currentLevel)));
            floorTookDamage=tookDamage=1;AddHitFlash(.72f);PlaySfx(SFX_IMPACT,.64f);a->hit=2.2f;
        }
    }
}
static int ejectPursuers6(void){
    /* Retreat is transactional: do not overlap the emerging player, any
       maze actor, or another returning body. If no capacity, leave the
       station and its actual followers untouched. */
    AirDoor d;if(!AirGetDoor(0,&d))return 0;
    AirFollower plan[AIR_THREAT_SLOTS+AIR_P6_SPECIAL_COUNT]={{0}};
    for(int i=0;i<AirP6ThreatSlots();i++)if(AirFollowerAt(i,NULL,NULL)){
        float bx=0,by=0,best=1e10f;
        for(int row=0;row<8;row++)for(int lane=0;lane<3;lane++){
            float x=d.x-(.45f+.50f*row),y=d.y+(lane-1)*.25f;
            if(Blocked(x,y)||Dist2(x,y,posX,posY)<.48f*.48f||
               !mazePlayerActors(x,y)||!AiLaneClear(d.x-.30f,d.y,x,y))continue;
            int clash=0;for(int j=0;j<i;j++)if(plan[j].entered&&Dist2(x,y,plan[j].x,plan[j].y)<.45f*.45f){clash=1;break;}
            float score=Dist2(x,y,d.x,d.y);
            if(!clash&&score<best){best=score;bx=x;by=y;}
        }
        /* A reserved approach may turn after its guaranteed clear cells.
           Nearby legal centers are a deterministic fallback, but never a
           wall, blocked lane or occupied body. */
        if(best>=1e9f)for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++){
            float ax=x+.5f,ay=y+.5f,score=Dist2(ax,ay,d.x,d.y);
            if(score>16.f||score>=best||Blocked(ax,ay)||Dist2(ax,ay,posX,posY)<.48f*.48f||
               !mazePlayerActors(ax,ay)||!AiLaneClear(d.x-.30f,d.y,ax,ay))continue;
            int clash=0;for(int j=0;j<i;j++)if(plan[j].entered&&Dist2(ax,ay,plan[j].x,plan[j].y)<.45f*.45f){clash=1;break;}
            if(!clash){best=score;bx=ax;by=ay;}
        }
        if(best>=1e9f)return 0;
        plan[i]=(AirFollower){1,bx,by,0};
    }
    for(int i=0;i<AirP6ThreatSlots();i++)if(plan[i].entered){
        if(i<AIR_THREAT_SLOTS){Monster *m=i<3?&monHunters[i]:&lightBeasts[i-3];m->x=plan[i].x;m->y=plan[i].y;m->repath=0;}
        else moveSpecial6(i-AIR_THREAT_SLOTS,plan[i].x,plan[i].y,0);
    }
    return 1;
}
static void retirePursuers6(void){
    /* Only enemies actually in the sealed compartment receive discharge. */
    for(int i=0;i<AIR_THREAT_SLOTS;i++)if(followers.actors[i].entered){
        Monster *m=i<3?&monHunters[i]:&lightBeasts[i-3];m->active=0;
    }
    for(int i=0;i<AIR_P6_SPECIAL_COUNT;i++)if(specials6[i].entered){
        switch(i){case 0:WardenReset();break;case 1:SpiderReset();break;case 2:ScavengerReset();break;
        case 3:CollectorReset();break;default:parasite.active=0;break;}
    }
}
void AirCollapseJournal(int restore){
    static struct {int layout,rest,skip;AirDoor docks[2];AirFollowWire ordinary;AirP6ActorWire special[AIR_P6_SPECIAL_COUNT];Airlock257 room;} j;
    if(!restore){j.layout=extLayout;j.rest=extRest;j.skip=extSkip;j.ordinary=followers;j.room=air;
        memcpy(j.docks,socketsP6,sizeof socketsP6);memcpy(j.special,specials6,sizeof specials6);}
    else{extLayout=j.layout;extRest=j.rest;extSkip=j.skip;followers=j.ordinary;air=j.room;
        memcpy(socketsP6,j.docks,sizeof socketsP6);memcpy(specials6,j.special,sizeof specials6);}
}

/* Snap only a crossing body's overlap out of the thin moving leaf. Commit
 * every displacement together; if the aisle is full the leaf waits. */
static int closeSill6(void){
    AirFollower place[AIR_THREAT_SLOTS+AIR_P6_SPECIAL_COUNT]={{0}};
    for(int i=0;i<AirP6ThreatSlots();i++){
        float x,y;if(AirFollowerAt(i,&x,&y))place[i]=(AirFollower){1,x,y,0};
    }
    for(int i=0;i<AirP6ThreatSlots();i++)if(place[i].entered && place[i].x<1.26f){
        int found=0;
        for(int col=0;col<10&&!found;col++)for(int row=0;row<3&&!found;row++){
            float x=1.28f+.42f*col,y=2.5f+(row-1)*.42f;
            if(Dist2(x,y,air.x,air.y)<.16f||!cabinClear(x,y,x,y))continue;
            int occupied=0;for(int j=0;j<AirP6ThreatSlots();j++)
                if(j!=i&&place[j].entered&&Dist2(x,y,place[j].x,place[j].y)<.16f){occupied=1;break;}
            if(!occupied){place[i].x=x;place[i].y=y;found=1;}
        }
        if(!found)return 0;
    }
    for(int i=0;i<AirP6ThreatSlots();i++)if(place[i].entered){
        if(i<AIR_THREAT_SLOTS){followers.actors[i].x=place[i].x;followers.actors[i].y=place[i].y;}
        else{specials6[i-AIR_THREAT_SLOTS].x=place[i].x;specials6[i-AIR_THREAT_SLOTS].y=place[i].y;}
    }
    return 1;
}

int AirP6WardenWitness(void){
    if(!extLayout || air.phase!=AIR_ENTRY || !WardenActive())return 0;
    float x,y;
    if(AirFollowerAt(5,&x,&y))
        return !AirFollowerStunned(5)&&Dist2(x,y,air.x,air.y)<25.f&&cabinClear(x,y,air.x,air.y);
    if(!WardenWatching() || (Pred256GetAction(EVO_WARDEN)==PRED_ACT_STAGGER && Pred256ActionRemaining(EVO_WARDEN)>0))return 0;
    AirDoor d;if(!AirGetDoor(0,&d))return 0;
    x=WardenX();y=WardenY();
    if(!VerticalContact(posX,posY,x,y)||AirPortalDepth(d,x,y)<=0)return 0;
    float playerX=d.x+air.x-1.f,playerY=d.y+air.y-2.5f;
    if(playerX<=d.x||Dist2(x,y,playerX,playerY)>36.f)return 0;
    float t=(d.x-x)/(playerX-x),side=y+(playerY-y)*t-d.y;
    if(t<0||t>1||fabsf(side)>.39f)return 0;
    return HasLOS(x,y,d.x-.18f,d.y+side)&&cabinClear(1.f,2.5f+side,air.x,air.y);
}

int AirP6Acoustic(float *x,float *y,float *gain){
    if(!extLayout||!air.phase)return -1;
    if(!x||!y||!gain||!isfinite(*x)||!isfinite(*y))return 0;
    AirDoor d;
    int arriving=AirArriving();
    float opened=arriving?AirExitOpening():AirEntryOpening();
    if(opened<=0 || !AirGetDoor(arriving,&d) || !VerticalContact(posX,posY,*x,*y))return 0;
    if(!HasLOS(*x,*y,d.x-.24f*d.nx,d.y-.24f*d.ny))return 0;
    /* Bend the sound at the doorway. First segment lies in the true atlas,
       second in the cabin. The listener remains on the legal save anchor. */
    float mx=arriving?6.f:1.f,my=2.5f,dx=mx-air.x,dy=my-air.y;
    if(!cabinClear(mx,my,air.x,air.y))return 0;
    float localDist=hypotf(dx,dy),mazeDist=hypotf(*x-d.x,*y-d.y);
    if(localDist<.02f){dx=arriving?1.f:-1.f;dy=0;localDist=.02f;}
    *x=posX+dx/localDist*(localDist+mazeDist);*y=posY+dy/localDist*(localDist+mazeDist);
    *gain*=opened*.65f;return 1;
}
