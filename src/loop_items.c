/* Transient item pools: smoke, glue and decoys. */
#include "common.h"
#include "item_effects.h"
#include "config_256.h"
#include "entity.h"
#include "world_api.h"
#include "player_api.h"
#include "state.h"
#include "mimic.h"


int flares = 0, bottles = 0;
int phaseBeacons = 0;   /* 相位信标（唯一的一种相位投掷物） */
int bricks = 0, acids = 0, smokeBombs = 0;   /* v1.16 新投掷物 */
int firePots = 0, gluePots = 0, mirrors = 0; /* v2.0 三个新投掷物（v3.3：火/镜已删，只剩 gluPots 在用） */
int echoBolts = 0;   /* 2026-11-05 回声弹 = 资源雷达：ECHO_RADIUS 内标容器 30 秒 / 活物 5 秒 */
int decoys = 0;      /* v3.3 玩家诱饵玩偶：C 键放置，每 DECOY_SHOUT_EVERY 秒发声 */
int throwSelected = 0;        /* 0=荧光棒, 1=玻璃瓶, 2=预留 */

SmokeCloud smokes[MAX_SMOKE];
GlueZone  glues[MAX_GLUE];     /* v3.3 粘胶区域 */


#include "environment_effects_p1.h"
#include "environment_256.h"
#include "vertical258.h"
void SpawnSmoke(float x, float y) {
    int slot=0;
    for(int i=0;i<MAX_SMOKE;i++){
        if(!smokes[i].active){slot=i;break;}
        if(smokes[i].life<smokes[slot].life)slot=i;
    }
    smokes[slot].x=x;smokes[slot].y=y;
    smokes[slot].life = SmokeLifetimeMax(); /* 0.65 spread + 8s active + 2s fade */
    smokes[slot].active=1;
    EnvP1SmokeBorn(slot);
}

int MonsterInGlue(float x, float y) {
    /* v3.3：**判定加上体积半径** ——
       原来只判中心点，怪贴边擦过、身体已经压到胶水上却不算，
       玩家感觉就是「有时候不生效」。
       现在按 GLUE_RADIUS + GLUE_BODY_PAD 判定：身体边缘一碰到就减速。 */
    const float r = GLUE_RADIUS + GLUE_BODY_PAD;
    for (int i = 0; i < MAX_GLUE; i++) {
        if (!glues[i].active) continue;
        float dx = x - glues[i].x, dy = y - glues[i].y;
        if (dx * dx + dy * dy < r * r && HasLOS(x,y,glues[i].x,glues[i].y)) return 1;
    }
    return 0;
}

void SpawnGlue(float x, float y) {
    int maxZones = CanityRules256Active() ? 2 : MAX_GLUE;
    if (maxZones > MAX_GLUE) maxZones = MAX_GLUE;
    int best = -1;
    float bestLife = 1e9f;
    for (int i = 0; i < maxZones; i++) {
        if (!glues[i].active) { best = i; bestLife = -1.0f; break; }
        if (glues[i].life < bestLife) { bestLife = glues[i].life; best = i; }
    }
    if (best < 0) return;
    glues[best].x = x;
    glues[best].y = y;
    glues[best].life = CanityRules256Active() ? 12.0f : GLUE_LIFE;
    glues[best].active = 1;
    /* 2026-11-05：宝箱怪不是普通怪，胶水管线扫不到它 —— 单独通知一次。
       命中后它硬直 2 秒，玩家可以趁机搜空壳（铁律二十二 登记点）。 */
    MimicOnGlue(x, y);
}

float SmokeLifetimeMax(void) {
    return CanityRules256Active()?SMOKE256_LIFE:SMOKE_LIFE;
}
float SmokeCloudDensity(const SmokeCloud *cloud) {
    if(!cloud || !cloud->active || !(cloud->life>0))return 0.f;
    if(!CanityRules256Active())return 1.f;
    const float age=fmaxf(0.f,SMOKE256_LIFE-cloud->life);
    if(age<SMOKE256_SPREAD)return age/SMOKE256_SPREAD;
    return fminf(1.f,cloud->life/SMOKE256_FADE);
}
float SmokeCloudRadius(const SmokeCloud *cloud) {
    if(!cloud || !cloud->active || !(cloud->life>0))return 0.f;
    if(!CanityRules256Active())return SMOKE_RADIUS;
    /* Area expands continuously during the 0.65s release; never exceeds
       the actual 3-cell radius. During fade it loses density, not range. */
    float spread=fminf(1.f,fmaxf(0.f,(SMOKE256_LIFE-cloud->life)/SMOKE256_SPREAD));
    return SMOKE256_RADIUS*sqrtf(spread);
}
float SmokeDensityAt(float x,float y) {
    float density=0.f;
    for(int i=0;i<MAX_SMOKE;i++){
        const SmokeCloud *c=&smokes[i];
        float r=SmokeCloudRadius(c), d2=Dist2(x,y,c->x,c->y);
        if(!(r>0) || d2>=r*r)continue;
        if(!CanityRules256Active())return 1.f;
        /* The opacity is strongest inside, with a feathered outer edge.
           Never bleed a cloud straight through a solid wall or shutter. */
        if((EnvP1FloorActive()&&!VerticalContact(x,y,c->x,c->y))||!HasLOS(c->x,c->y,x,y))continue;
        float edge=fminf(1.f,(r-sqrtf(d2))/fminf(.35f,r));
        density=fmaxf(density,SmokeCloudDensity(c)*edge);
    }
    return density;
}
int PointInSmoke(float x, float y) {
    return SmokeDensityAt(x,y)>=SMOKE256_VISION_THRESHOLD;
}

int SegmentInSmoke(float x0, float y0, float x1, float y1) {
    float dx = x1 - x0, dy = y1 - y0;
    float d = sqrtf(dx * dx + dy * dy);
    if (d < 0.001f) return PointInSmoke(x0, y0);
    dx /= d; dy /= d;
    const float step=CanityRules256Active()?.25f:.35f;
    for (float t = 0.0f; t <= d; t += step)
        if (PointInSmoke(x0 + dx * t, y0 + dy * t)) return 1;
    return PointInSmoke(x1, y1);
}

int PlayerInSmoke(void) {
    return PointInSmoke(posX,posY);
}

void UpdateSmokes(float dt) {
    if(!(dt>0.f)||!isfinite(dt))return;
    for (int i = 0; i < MAX_SMOKE; i++) {
        if (!smokes[i].active) continue;
        EnvP1SmokeStep(i,dt);
        smokes[i].life -= dt;
        if (smokes[i].life <= 0.0f) smokes[i].active = 0;
    }
    /* v3.3：粘胶区域 / 回声扫描的生命周期 */
    for (int i = 0; i < MAX_GLUE; i++) {
        if (!glues[i].active) continue;
        glues[i].life -= dt;
        if (glues[i].life <= 0.0f) { glues[i].active = 0; glues[i].life = 0.0f; }
    }
}

#ifdef _WIN32
#include "network/net_room_image.h"
void RoomFields_loop_items(RoomImageVisitor visit,void *ctx) {
#define FIELD(v) visit(ctx,&(v),sizeof(v))
    FIELD(smokes);FIELD(glues);FIELD(flares);FIELD(bottles);FIELD(phaseBeacons);
    FIELD(bricks);FIELD(acids);FIELD(smokeBombs);FIELD(firePots);FIELD(gluePots);
    FIELD(mirrors);FIELD(echoBolts);FIELD(decoys);FIELD(throwSelected);
#undef FIELD
}
#endif
