/*
 * Canity — 渲染层：像素缓冲 / 贴图与查表 / 多线程光栅 / 3D / 精灵 / 地图
 *
 * 只依赖 common.h 的类型；运行期要读的游戏状态通过 game.h / entity.h 取。
 */
#ifndef CANITY_RENDER_H
#define CANITY_RENDER_H

#include "common.h"

/* ---- 内部分辨率与像素缓冲 ---- */
extern int renderW, renderH;
/* Windows quality controls cosmetic effects; Web keeps legacy render scaling. */
int RenderCosmeticQuality(void);
void RenderRefreshCosmeticDetail(void);
extern int pixelBudget;      /* v1.9：动态像素预算 */
extern int pitchLookEnabled;  /* Optional vertical look. */
extern float pitchRatio;     /* [-1, 1], native perspective range +/-50 degrees. */
extern int horizon;          /* Signed pixel offset, published before render workers run. */
extern unsigned int* pixels;
extern unsigned char* vignetteMask;

/* Legacy projection. Pitch translates the horizon only; it never changes
   depth, scale, horizontal FOV or the wall/sprite occlusion distance. Keep UI
   and the held weapon in screen space rather than applying these helpers. */
#define RENDER_EYE_HEIGHT 0.5f
#define VOLUME_LOOK_RADIANS 0.872664626f
#define RENDER_LOOK_LIMIT_RADIANS 0.104719755f
static inline int RenderLevelCenterY(void) { return renderH / 2; }
static inline float RenderProjectionCenterY(void) {
    return (float)(RenderLevelCenterY() + (pitchLookEnabled ? horizon : 0));
}
/* Callers reject nonpositive/near-plane depths before asking for scale. */
static inline float RenderProjectionScale(float depth) {
    return (float)renderH / depth;
}
static inline float RenderProjectHeight(float worldZ, float unit) {
    return RenderProjectionCenterY() + (RENDER_EYE_HEIGHT - worldZ) * unit;
}
static inline float RenderProjectionRowSlope(int y) {
    return (RenderProjectionCenterY() - (float)y) / (float)(renderH > 0 ? renderH : 1);
}

/* ---- 贴图 ---- */
extern unsigned int texture[TEX_HEIGHT][TEX_WIDTH];

/* ---- 按列预计算表 ---- */
extern float zBuffer[MAX_SCREEN];
extern float flashTab[MAX_SCREEN];
extern int ceilTab[MAX_SCREEN];
extern float floorGain[MAX_SCREEN];   /* 0.52 + cone*1.30，按列预计算 */

/* ---- GDI 双缓冲 ---- */

/* ---- 主题 ---- */
extern unsigned int floorBaseA, floorBaseB;
extern int themeId;

/* ---- 像素写入原语 ----
   这是全屏最热的路径，保留 static inline：每个编译单元一份，编译器照常内联。
   （ui.c 的文字绘制也要用 PutPixel。） */
static inline void PutPixel(int x, int y, unsigned int color) {
    if (x >= 0 && x < renderW && y >= 0 && y < renderH) pixels[y * renderW + x] = color;
}

static inline void PutPixelBlend(int x, int y, unsigned int color, float alpha) {
    if (x < 0 || x >= renderW || y < 0 || y >= renderH) return;
    unsigned int dst = pixels[y * renderW + x];
    int r = (int)(((color >> 16) & 0xFF) * alpha + ((dst >> 16) & 0xFF) * (1.0f - alpha));
    int g = (int)(((color >> 8) & 0xFF) * alpha + ((dst >> 8) & 0xFF) * (1.0f - alpha));
    int b = (int)((color & 0xFF) * alpha + (dst & 0xFF) * (1.0f - alpha));
    pixels[y * renderW + x] = (unsigned int)((r << 16) | (g << 8) | b);
}

/* 加色混合：灯光用，越亮越接近白 */
extern float spriteLight;   /* v1.9：当前精灵的光照衰减系数 */

static inline void PutPixelAdd(int x, int y, unsigned int color, float a) {
    a *= spriteLight;                      /* 精灵统一吃光照 */
    if (a <= 0.004f) return;
    if (x < 0 || x >= renderW || y < 0 || y >= renderH) return;
    unsigned int d = pixels[(size_t)y * renderW + x];
    int r = (int)((d >> 16) & 0xFF) + (int)(((color >> 16) & 0xFF) * a);
    int g = (int)((d >> 8) & 0xFF) + (int)(((color >> 8) & 0xFF) * a);
    int b = (int)(d & 0xFF) + (int)((color & 0xFF) * a);
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    pixels[(size_t)y * renderW + x] = (unsigned int)((r << 16) | (g << 8) | b);
}

/* ---- 生命周期 ---- */
void GenerateVignette(void);
void InitPixels(void);
void GenerateThemeTextures(int id);
void BuildShadeTables(void);
void ApplyFov(void);
void UpdatePitch(void);
#ifndef CANITY_WEB
int VolumeActive(void);
void VolumeGround(float x,float y,float radius,unsigned color,int dashed);
void VolumeBeacon(float x,float y);
void VolumeDampener(float x,float y);
#endif
void RenderSetLookMode(int enabled); /* Explicit legacy/experimental switch, starting level. */
void RenderAddPitchInput(float delta); /* Available at every wall distance. */
void InitWorkers(void);
void ShutdownWorkers(void);

/* ---- 光栅化 ---- */
void Render3D(void);
void RenderHitFlash(void);
void RenderSprites(void);
int MapEventLaneWidth(void);
void RenderMap(void);
/* 2026-11-08（审计 P1-3）：DrawParasiteSprite 无定义（跳脸怪已删），已删。 */

/* 基准测试用：单独跑某个渲染阶段（1=地板 2=墙体 3=后处理） */
void RunPhase(int phase);

/* v8 内置中文字形：
   cjk_glyphs.c 里是 12px 单色点阵（由 l10n/bake_cjk_atlas.py 从 OFL 字体生成），
   cjktext.c 只负责 UTF-8 解码。字宽/字高与 8x12 英文点阵同一套。 */
#define CJK_CELL_W 12
#define CJK_CELL_H 12
unsigned StationGlyphRow(unsigned cp,int row);
int  CjkHasNonAscii(const char* s);
/* 解一个 UTF-8 码点并前移指针；返回 0 表示字符串结束。 */
unsigned int CjkDecodeOne(const char** s);
/* 12*scale 行位图（scale 1..4 预烘），每行最高位是左侧像素；找不到返回 NULL。 */
const unsigned long long* CjkRows(unsigned int cp, int scale);


/* ==================================================================
 * v2.4-rc P1：道具绘制（billboard）
 * ------------------------------------------------------------------
 * baseZ  = 底边离地高度（墙高 = 1.0）；0 = 贴地
 * halfH  = 投影高度（墙高 = 1.0）
 * 绘制时按精灵的**内容包围盒**还原宽高比，并把包围盒底边对齐到 baseZ。
 * ================================================================== */
void DrawBakedProp(int spr, float wx, float wy, float baseZ, float halfH, float lightK);

/* 2026-11-16：拆到 domain/render/render_decoy.c 的诱饵模型入口。
   只有这一个符号对外；其余部件仍是该文件内的 static。 */
void DrawDecoyModel(int idx);
void DrawBakedPropArt(int sprite,float wx,float wy,float baseZ,float halfH,float lightK);

/* 2026-11-16：屏幕投影结果 + 投影函数。
   原来只是 render.c 的内部工具；拆出 render_decoy.c 后需要一个共享契约。 */
typedef struct {
    int ok; float ty;
    int x0, x1, y0, y1; /* Visible bounds for screen-space effects. */
    int centerX, baseY, width, height; /* Legacy level-camera geometry, then translated. */
} SpriteBox;
SpriteBox ProjectSprite(float wx, float wy, float baseZ, float halfH);

/* 2026-11-16：精灵绘制队列（render_spritequeue.c）与手持模型（render_viewmodel.c）。 */
typedef struct { float d2; int kind, idx; } SpriteDrawEntry;
int CollectSpriteScenery(SpriteDrawEntry* list, int n);
int CollectSpriteActorsAndMarkers(SpriteDrawEntry* list, int n);
int CollectSpriteEffectsAndExit(SpriteDrawEntry* list, int n);
void DrawViewModel(void);

/* 2026-11-16：拆到 domain/render/render_props.c 的世界道具/投掷物绘制。 */
void DrawOrbSprite(float wx, float wy, float z, float worldR,                           unsigned int coreCol, unsigned int haloCol,                           float alphaMul);
void DrawNewMonsters(void);
void DrawShotModel(int idx);
void DrawEchoRadarPulse(void);
void DrawGluePuddle(void);

/* 2026-11-16：拆分后 render_props.c 也要用（原为 render.c 内部工具）。 */
void DrawTrackedCreature(int slot,int spr,float wx,float wy,float halfH,float heading,
                         float phase,unsigned tint,float tintMix,float activity);
void DrawCreatureActor(int spr,float wx,float wy,float halfH,float lightK,int zTest,float facing,float stride,unsigned int tint,float tintMix,float activity);

/* 2026-11-16：拆到 domain/render/render_surface.c。 */
void InitPixels(void);
void CraftFrameRow(int y, unsigned int* row);
extern unsigned char* craftTex;   /* 布偶层乘数表（render_surface.c 拥有） */

#endif /* CANITY_RENDER_H */
