#ifndef CANITY_WEB
static int WallCombineRecord(int x,int top,int end,int aoTop,int aoBot,
        int texX,int material,int mip,int k8,int addR,int addG,int addB,
        unsigned eventFog,float texPos,float step,float depth) {
    /* Negative post-shade channels are not a defined shift in the original
       C kernel. Keep such regions on CPU rather than changing its behavior. */
    if(top<0||end<=top||end>renderH||end>UINT16_MAX||
       aoTop<INT16_MIN||aoTop>INT16_MAX||aoBot<INT16_MIN||aoBot>INT16_MAX||
       texX<0||texX>=WALL_COMBINE_EDGE||material<-1||material>=WALL_COMBINE_ARCH||
       mip<0||mip>=WALL_COMBINE_MIPS||k8<0||k8>1023||
       addR<0||addR>INT16_MAX||addG<0||addG>INT16_MAX||addB<0||addB>INT16_MAX||
       eventFog>232||!isfinite(texPos)||texPos<0||
       !isfinite(step)||step<=0||!isfinite(depth)||depth<0.05f)return 0;
    WallCombineColumn c={0};
    c.top=(uint16_t)top;c.end=(uint16_t)end;
    c.aoTop=(int16_t)aoTop;c.aoBot=(int16_t)aoBot;
    c.texX=(uint16_t)texX;c.mat=(uint16_t)(material+1);
    c.mip=(uint16_t)mip;c.k8=(uint16_t)k8;
    c.addR=(int16_t)addR;c.addG=(int16_t)addG;c.addB=(int16_t)addB;
    c.eventFog=(uint16_t)eventFog;
    memcpy(&c.texPosBits,&texPos,sizeof texPos);memcpy(&c.stepBits,&step,sizeof step);
    memcpy(&c.depthBits,&depth,sizeof depth);
    c.flags=WALL_COMBINE_VALID|(material>=0?WALL_COMBINE_ARCHITECTURE:0)|
            (levelEvent==EV_BLOOD_MOON?WALL_COMBINE_BLOOD:0);
    /* Very short spans keep their cheap native drawing. For all deferred
       spans pos/step are bounded to the exact, non-denormal SM5 kernel domain. */
    /* Always keep a few CPU-rendered canaries so a fast same-frame copy
       still has real reference pixels. Rotate the stripe to sample new rays. */
    if(s_wallDefer&&x!=renderW/2&&((unsigned)x&63u)!=s_wallWitnessPhase &&
       end-top>=WALL_COMBINE_MIN_DEFERRED &&
       texPos<=128.0f && step>=0.0001f && step<=128.0f)
        c.flags|=WALL_COMBINE_DEFERRED;
    s_wallColumns[x]=c;
    return (c.flags&WALL_COMBINE_DEFERRED)!=0;
}

static WallCombineAtlas WallCombineMaterialView(void) {
    /* This is the identical native vertical weight formula from BOTH wall paths.
       It is constant, not conditional on quality, room or the camera. */
    static int initialized;
    if(!initialized){
        for(int i=0;i<64;i++){
            float v=((float)i+0.5f)/64.0f;
            float dv=v-0.46f;
            float fall=1.0f-dv*dv*3.2f;
            if(fall<0.18f)fall=0.18f;
            s_wallVertical[i]=(int)(fall*256.0f);
        }
        initialized=1;
    }
    WallCombineAtlas view;
    for(int i=0;i<WALL_COMBINE_MIPS;i++)view.mip[i]=mipChain[i];
    for(int i=0;i<WALL_COMBINE_ARCH;i++)view.arch[i]=&sceneTexture[i][0][0][0];
    view.bump=&bump[0][0];view.vertical=s_wallVertical;view.generation=s_wallAtlasGeneration;
    return view;
}

/* Restore only the omitted opaque spans. Texture/material generation, DDA,
   shade, props ordering and post-processing stay native. This runs on the
   existing disjoint wall workers only when the transaction fails. */
static unsigned WallReplayShade(unsigned c,unsigned f) {
    return ((((c & 0x00ff00ffu)*f)>>8)&0x00ff00ffu) |
           ((((c & 0x0000ff00u)*f)>>8)&0x0000ff00u);
}
static void RenderWallReplayBand(int x0,int x1) {
    for(int x=x0;x<x1;x++){
        const WallCombineColumn *c=&s_wallColumns[x];
        if(!(c->flags&WALL_COMBINE_DEFERRED))continue;
        const int n=c->end-c->top+1,tx=c->texX,mip=c->mip,edge=TEX_WIDTH>>mip;
        const int isRoom=(c->flags&WALL_COMBINE_ARCHITECTURE)!=0, mat=(int)c->mat-1;
        const uint32_t *m=mipChain[mip];
        float pos,step;
        memcpy(&pos,&c->texPosBits,4);
        memcpy(&step,&c->stepBits,4);
        unsigned *dst=pixels+(size_t)c->top*renderW+x;
        /* Same global constant values as the published atlas; computed once
           by WallCombineMaterialView before the consumer or this phase. */
        for(int y=c->top;y<c->end;y++,dst+=renderW){
            const int ty=(int)pos&(TEX_HEIGHT-1);pos+=step;
            const unsigned color=isRoom?sceneTexture[mat][0][ty&~1][tx&~1]:
                                       m[(ty>>mip)*edge+(tx>>mip)];
            /* The quotient is at most 63 and with renderH <= MAX_SCREEN,
               any noninteger is farther from its boundary than a float ULP. */
            const int vy=isRoom?ty*64/TEX_HEIGHT:(y-c->top)*64/n;
            int gain=((c->k8*s_wallVertical[vy])>>8)+bump[ty][tx];
            if(gain<0)gain=0;
            if(gain>1023)gain=1023;
            int r=(int)((((color>>16)&255u)*(unsigned)gain)>>8)+c->addR;
            int g=(int)((((color>>8)&255u)*(unsigned)gain)>>8)+c->addG;
            int b=(int)(((color&255u)*(unsigned)gain)>>8)+c->addB;
            if(r>255)r=255;
            if(g>255)g=255;
            if(b>255)b=255;
            unsigned out=(unsigned)((r<<16)|(g<<8)|b);
            if(c->flags&WALL_COMBINE_BLOOD)out=EventFogBlend(out,0x3d2429u,40);
            if(c->eventFog)out=EventFogBlend(out,0x27363fu,c->eventFog);
            if(y>=c->aoBot){
                int f=256-(y-c->aoBot)*13;
                out=WallReplayShade(out,(unsigned)(f<116?116:f));
            }
            if(y<c->aoTop){
                int f=256-(c->aoTop-y)*11;
                out=WallReplayShade(out,(unsigned)(f<140?140:f));
            }
            *dst=out;
        }
    }
}
#endif

#include "legacy/render_246_wall.inc"
#include "training_drills_256.h"
static int RenderPortalColumn(int x, const WallRay* ray) {
    /* Portable range: the upper aperture is solid to walkers but not
       to stones. Draw the rail and recessed lower landing in that span. */
    if(trainingMode && PracticeAtrium259() && !VHVolume() &&
       !ray->side && ray->stepX>0 && VHAperture(ray->mapX,ray->mapY)){
        float d=ray->perpWallDist,scale=RenderProjectionScale(d);
        float top=pitchLookEnabled?RenderProjectHeight(1,scale):renderH*.5f-renderH*.5f/d;
        float bot=pitchLookEnabled?RenderProjectHeight(0,scale):renderH*.5f+renderH*.5f/d;
        if(bot<=top)return 1;
        int lo=(int)fmaxf(0,top),hi=(int)fminf((float)renderH,bot);
        float u=posY+d*ray->rayDirY;
        float post=fabsf(2.f*u-roundf(2.f*u));
        RecordOpaqueWall(x,lo,hi);
        for(int y=lo;y<hi;y++){
            float v=(y-top)/(bot-top),z=(1.f-v)*1.46f;
            unsigned c=v<.09f?0x363838:v<.58f?0x161e25:0x354344;
            if(v>.22f && v<.25f && post>.20f)c=0x998664;
            if(z<VH_RAIL_TOP && post<.072f)c=0x635644;
            if(fabsf(z-VH_RAIL_TOP)<.023f)c=0xbc9259;
            if(fabsf(z-VH_RAIL_LOW)<.020f)c=0x685a49;
            pixels[(size_t)y*renderW+x]=ArtScale(c,fminf(1.f,2.7f/d));
        }
        return 1;
    }
    int gate=VerticalStair(ray->mapX,ray->mapY);
    if(gate && VHOpen() && !VHVolume()){
        float d=ray->perpWallDist,scale=RenderProjectionScale(d);
        float top=pitchLookEnabled?RenderProjectHeight(1,scale):renderH*.5f-renderH*.5f/d;
        float bot=pitchLookEnabled?RenderProjectHeight(0,scale):renderH*.5f+renderH*.5f/d;
        if(bot<=top)return 1;
        int lo=(int)fmaxf(0,top),hi=(int)fminf((float)renderH,bot);
        float u=ray->side?posX+d*ray->rayDirX:posY+d*ray->rayDirY;
        u=fabsf(u-floorf(u)-.5f);
        int up=VerticalHeight(posX,posY)<VerticalHeight(ray->mapX+.5f,ray->mapY+.5f);
        RecordOpaqueWall(x,lo,hi);
        for(int y=lo;y<hi;y++){
            float v=(y-top)/(bot-top);
            unsigned tint=(u>.43f || v<.08f)?0x25292b:((int)(v*28)&1)?0x524e49:0x464746;
            if(u<.17f && fabsf(v-.43f-(up?1:-1)*(u-.08f))<.026f)
                tint=(gate&1)?0xeeb552:0x5ecaca;
            pixels[(size_t)y*renderW+x]=ArtScale(tint,fminf(1.f,2.7f/d));
        }
        return 1;
    }
    /* Portable renderer: draw the linked door ON the wall hit by this ray,
       not as a camera-facing freestanding exit or a sprite visible through walls. */
    if(air.enabled){
        for(int prev=0;prev<2;prev++){
            AirDoor d;
            if(!AirGetDoor(prev,&d))continue;
            int cx=(int)(d.x+.05f*d.nx),cy=(int)(d.y+.05f*d.ny);
            if(ray->mapX!=cx || ray->mapY!=cy || ray->side!=(d.nx?0:1))continue;
            float rx=posX+ray->perpWallDist*ray->rayDirX-d.x;
            float ry=posY+ray->perpWallDist*ray->rayDirY-d.y;
            float u=fabsf(rx*d.ny-ry*d.nx);
            if(u>.455f || ray->rayDirX*d.nx+ray->rayDirY*d.ny<=0)continue;
            float scale=RenderProjectionScale(ray->perpWallDist);
            float top=pitchLookEnabled?RenderProjectHeight(1,scale):renderH*.5f-renderH*.5f/fmaxf(.05f,ray->perpWallDist);
            float bot=pitchLookEnabled?RenderProjectHeight(0,scale):renderH*.5f+renderH*.5f/fmaxf(.05f,ray->perpWallDist);
            if(bot<=top)return 1;
            int lo=(int)fmaxf(0,top),hi=(int)fminf((float)renderH,bot);
            RecordOpaqueWall(x,lo,hi);
            int open=!prev && breakerOpen && ProtocolExitReady();
            int p6portal=AirP6External()&&!prev&&(isEndlessRun||currentLevel<Sys256RunLastFloor());
            float gap=open?(p6portal?AirEntryOpening():CircuitGateLift()):0.f;
            for(int y=lo;y<hi;y++){
                float v=(y-top)/(bot-top);
                unsigned col=u>.394f || v<.085f || v>.968f?0x635e54:open?0x172123:((int)(v*12)%2?0x484a48:0x383c3d);
                if(open && u<.345f){
                    float z=1.36f*(1-v);
                    for(int k=0;k<3;k++){
                        float r=.12f+.074f*k,hi=.81f+.115f*k,lo=.37f-.102f*k;
                        if((u<r && (fabsf(z-hi)<.011f || fabsf(z-lo)<.007f)) ||
                           (fabsf(u-r)<.008f && z>lo && z<hi))col=0x50554e;
                        if(u<.4f*r && fabsf(z-hi+.033f)<.012f)col=0xc9a477;
                    }
                }
                if(p6portal && open && u<.39f && v>.085f && v<.968f &&
                   1.36f*(1-v)<gap*1.24f && ray->rayDirX>.001f){
                    float z=1.36f*(1-v);
                    col=CabinPreviewPixel6(ry,z,ray->rayDirY/ray->rayDirX,(z-.704f)/fmaxf(.1f,d.x-posX));
                }
                if(open && gap<1 && u<.354f && v>.086f && v<.96f-.874f*gap)
                    col=(int)((v+gap*.874f)*8)%2?0x484a48:0x383c3d;
                if(u>.36f && u<.382f && v>.32f && v<.66f)col=prev?0xc28752:open?0x61c6a4:0xbb5c49;
                pixels[(size_t)y*renderW+x]=ArtScale(col,fminf(1.f,.35f+.82f/(1+.09f*ray->perpWallDist)));
            }
            return 1;
        }
    }
    return 0;
}

static int WallTextureColumn(const WallRay* ray) {
    float hit=ray->side==0 ? posY+ray->perpWallDist*ray->rayDirY : posX+ray->perpWallDist*ray->rayDirX;
    int column=(int)((hit-floorf(hit))*(float)TEX_WIDTH);
    if(column<0)column=0;
    if(column>=TEX_WIDTH)column=TEX_WIDTH-1;
    return (ray->side==0 ? ray->rayDirX>0 : ray->rayDirY<0) ? TEX_WIDTH-column-1 : column;
}

static void RenderWallSurface(int x, const WallRay* ray) {
    if(RenderPortalColumn(x,ray))return;
    int mark=TrailRayCode(ray);
    if(!pitchLookEnabled && !mark) { RenderWallSurfaceLegacy246(x,renderH/2,ray); return; }
    float rayDirX = ray->rayDirX;
    float rayDirY = ray->rayDirY;
    int mapX = ray->mapX;
    int mapY = ray->mapY;
    int architectureMaterial=-1;
    if(!storyMaterialActive && mapX>=0 && mapY>=0 && mapX<MAP_WIDTH && mapY<MAP_HEIGHT &&
       (cellMeta[mapY][mapX].flags&(CELLFLAG_ROOM_V2|CELLFLAG_ROOMWALL)))
        architectureMaterial=SceneMaterialAt(mapX,mapY);
    int side = ray->side;
    float perpWallDist = ray->perpWallDist;
    /* Both endpoints share forward depth. Pitch cannot turn one of them
       into a tiny/negative denominator at a nearby wall or corner. */
    float unit = RenderProjectionScale(perpWallDist);
    int yBottom = (int)RenderProjectHeight(0.0f, unit);
    int yTop = (int)RenderProjectHeight(1.0f, unit);
    if(!pitchLookEnabled){
        float lift=.5f*renderH/fmaxf(.05f,perpWallDist);
        yTop=(int)(renderH/2-lift);yBottom=(int)(renderH/2+lift);
    }
    if (yBottom <= yTop) return;
    int startF = yTop;
    int drawStart = yTop < 0 ? 0 : yTop;
    int drawEnd = yBottom > renderH ? renderH : yBottom;
    if (drawEnd <= drawStart) return;
    RecordOpaqueWall(x,drawStart,drawEnd);

    int texX=WallTextureColumn(ray);
    float span = (float)(yBottom - yTop);
    if (span < 1.0f) span = 1.0f;
    float step = (float)TEX_HEIGHT / span;
    /* v2.0：每像素吃掉的 texel 数 → mip 级。step>1.5 说明在缩小，退到低一级 */
    int mipLod = 0;
    {
        float st = step;
        while (st > 1.5f && mipLod < MIP_LEVELS - 1) { st *= 0.5f; mipLod++; }
    }
    const unsigned int* mipSrc = mipChain[mipLod];
    int mipW = TEX_WIDTH >> mipLod;
    int mipMaskY = (TEX_HEIGHT >> mipLod) - 1;
    int mipShift = mipLod;
    float texPos = (float)(drawStart - startF) * step;

    /* v1.9 光照：
       ① 距离衰减改成 1/(1+d*k) 曲线 —— 近处亮、远处平滑收黑，没有硬断崖
       ② 距离雾：远处叠加一点冷色（青蓝），空间感立刻出来
       ③ 手电光斑用 smoothstep 软边，不再是硬切一刀 */
    /* v1.10：手电削弱。
       原来开灯只有 1/(1+d*0.22) 的衰减 —— 10 格外还亮着，等于整张地图都看得见。
       现在拆成两部分：
         环境光 amb：永远很暗（开灯 0.42 倍，关灯更暗）
         手电项   ：有效距离 8 格，按 (1-d/8)² 衰减，超出即 0
       所以光照范围由"手电照到哪"决定，不再是"整条走廊"。 */
    int lightOnW = SmokeTorchOn();
    float amb = 1.0f / (1.0f + perpWallDist * (lightOnW ? 0.70f : 0.50f));
    /* v1.12：手电换成和荧光棒同一套光效 ——
       锥形（横向 flashTab）× 平方距离衰减，再叠一层暖色加色。
       原来只有"乘法提亮"，画面偏冷、也不像有个灯泡在照。 */
    float reach = 1.0f - perpWallDist / (9.0f*BenchLightRangeMul());
    if (reach < 0.0f) reach = 0.0f;
    reach *= reach;
    float flash = flashTab[x];
    float dimW = s_frameDim256;
    float torch = lightOnW ? (flash * reach * 0.62f * dimW) : 0.0f;

    float ambientMul=(levelEvent==EV_BLACKOUT?.60f:1) * s_frameAmbient256;
    unsigned eventFog=EventFogAmount(perpWallDist);
    float lit = (amb * (lightOnW?.045f+.215f*SmokeTorchMul():.045f)*ambientMul + torch) * smokeDim;
    if (side == 1) lit *= 0.62f;

    float cone = flash - 0.35f;
    if (cone < 0.0f) cone = 0.0f;
    cone = cone * cone * (3.0f - 2.0f * cone > 1.0f ? 1.0f : 3.0f - 2.0f * cone);   /* smoothstep */

    /* 距离雾（冷色，加法叠加，零额外采样） */
    float fog = perpWallDist * 0.085f;
    if (fog > 0.85f) fog = 0.85f;
    if (!lightOnW) fog *= 0.04f;    /* 留一点，纯粹压黑会没有纵深 */

    /* 光斑也受有效距离约束：远处不许再加亮 */
    /* 光球照明：命中点离任一荧光棒越近越亮（暖色） */
    float hx = posX + rayDirX * perpWallDist;
    float hy = posY + rayDirY * perpWallDist;
    float fl = FlareLightAt(hx, hy);
    lit += fl;
    if (lit > 1.35f) lit = 1.35f;

    /* v1.12：手电改**白光**（略偏冷），和荧光棒的暖橙拉开差别 */
    int addR = (int)((cone * reach * (float)(themeLitR + 24) * 0.42f + fog * (float)themeAmbR
                      + fl * 210.0f + torch * (float)themeLitR) * smokeDim);
    int addG = (int)((cone * reach * (float)(themeLitG + 24) * 0.42f + fog * (float)themeAmbG
                      + fl * 150.0f + torch * (float)themeLitG) * smokeDim);
    int addB = (int)((cone * reach * (float)(themeLitB + 24) * 0.42f + fog * (float)themeAmbB
                      + fl * 78.0f  + torch * (float)themeLitB) * smokeDim);

    /* ==================================================================
     * 2026-11-06（v2.4-rc C4）：**主题房间的补光色**
     * ------------------------------------------------------------------
     * 计划里明确"不做第二套纹理集"（双倍纹理常驻内存），
     * 所以房间的辨识度靠**墙面补光**表现：
     *   同一张贴图，但这个房间的光偏冷/偏橙/偏紫。
     *
     * 成本：**每列一次**（不是每像素），普通区直接返回 0 跳过。
     * 这也是为什么不做地板 —— 地板是逐像素的，加查表会掉帧。
     * ================================================================ */
    {

        int tr = 0, tg = 0, tb = 0;
        if (!storyMaterialActive && architectureMaterial<0 && CellTintRGB(mapX, mapY, &tr, &tg, &tb)) {
            float k = smokeDim;          /* 浓烟里补光同样被压 */
            addR += (int)(tr * k);
            addG += (int)(tg * k);
            addB += (int)(tb * k);
        }
    }

    /* Room walls use the floor material; no screen-relative decorative bands. */
    int k8 = (int)(lit * 256.0f);
    if (k8 < 0) k8 = 0;
    else if (k8 > SHADE_LUT_MAX - 1) k8 = SHADE_LUT_MAX - 1;
    k8 = shadeLut[k8];      /* gamma 校正，和地板共用同一张表 */

    unsigned int* dst = pixels + (size_t)drawStart * renderW + x;

    /* v1.9：墙脚 / 墙顶 AO —— 沿墙面上下各压暗 16 像素，
       墙角有了"厚度"，不再是均匀一片贴图 */
    int aoBot = (architectureMaterial>=0?yBottom:drawEnd) - 16;
    int aoTop = (architectureMaterial>=0?yTop:drawStart) + 16;
#ifndef CANITY_WEB
    if(!mark&&s_wallCollect&&WallCombineRecord(x,drawStart,drawEnd,aoTop,aoBot,texX,architectureMaterial,mipLod,
                      k8,addR,addG,addB,eventFog,texPos,step,perpWallDist))return;
#endif

    /* v2.1：竖直方向的光斑。
       原来亮度只按 x 算（flashTab[x]），同一列从上到下完全一样，
       整面墙就是一块均匀灰板 —— 贴纸感的真正来源。
       这里预生成 64 项竖直权重（中间亮、上下收），每像素多一次查表。 */
    int vLut[64];
    {
        for (int i = 0; i < 64; i++) {
            float v = ((float)i + 0.5f) / 64.0f;
            float dv = v - 0.46f;                    /* 略偏上：视线落点在下半 */
            float fall = 1.0f - dv * dv * 3.2f;      /* 中间 1，两端 <0 */
            if (fall < 0.18f) fall = 0.18f;
            vLut[i] = (int)(fall * 256.0f);
        }
    }

    for (int y = drawStart; y < drawEnd; y++) {
        int texY = ((int)texPos) & (TEX_HEIGHT - 1);
        texPos += step;
        /* v2.0：走了 mip 就按低位采样（lod 0 时与原路径完全等价） */
        unsigned int t = architectureMaterial>=0
            ?sceneTexture[architectureMaterial][0][texY&~1][texX&~1]
            :mipSrc[((texY >> mipShift) & mipMaskY) * mipW + (texX >> mipShift)];
        if(mark)t=TrailTint(mark,texX,texY,t);
        int vy = (int)(((float)(y - drawStart) * 64.0f) / (float)(drawEnd - drawStart + 1));
        /* The current room's lighting is attached to the actual wall, not
           the clipped viewport span: walking closer cannot stretch the wash. */
        if(architectureMaterial>=0)vy=texY*64/TEX_HEIGHT;
        if (vy < 0) vy = 0;
        if (vy > 63) vy = 63;
        int k8v = (k8 * vLut[vy]) >> 8;              /* 竖直光斑 */
        k8v += bump[texY][texX];                     /* v2.0：凹凸 */
        if (k8v < 0) k8v = 0;
        if (k8v > 1023) k8v = 1023;
        int r = (int)(((t >> 16) & 0xFF) * k8v) >> 8;
        int g = (int)(((t >> 8) & 0xFF) * k8v) >> 8;
        int b = (int)((t & 0xFF) * k8v) >> 8;

        r += addR; g += addG; b += addB;



        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (b > 255) b = 255;
        unsigned color=(unsigned)((r<<16)|(g<<8)|b);
        if(levelEvent==EV_BLOOD_MOON)color=EventFogBlend(color,0x3d2429u,40);
        *dst=eventFog?EventFogBlend(color,0x27363fu,eventFog):color;
        dst += renderW;
    }

    /* v1.9：AO 从逐像素判断里挪出来，改成两段小循环。
       热点循环里少两次比较 + 三次乘法，而这两段只有 32 行。 */
    {
        int yb0 = aoBot > drawStart ? aoBot : drawStart;
        if(yb0>drawEnd)yb0=drawEnd;
        unsigned int* p = pixels + (size_t)(yb0<drawEnd?yb0:drawStart) * renderW + x;
        for (int y = yb0; y < drawEnd; y++, p += renderW) {
            int f = 256 - (y - aoBot) * 13;
            if (f < 116) f = 116;
            unsigned int c = *p;
            int rr = (int)((c >> 16) & 0xFF) * f >> 8;
            int gg = (int)((c >> 8) & 0xFF) * f >> 8;
            int bb = (int)(c & 0xFF) * f >> 8;
            *p = (unsigned int)((rr << 16) | (gg << 8) | bb);
        }
        int yet = aoTop < drawEnd ? aoTop : drawEnd;
        p = pixels + (size_t)drawStart * renderW + x;
        for (int y = drawStart; y < yet; y++, p += renderW) {
            int f = 256 - (aoTop - y) * 11;
            if (f < 140) f = 140;
            unsigned int c = *p;
            int rr = (int)((c >> 16) & 0xFF) * f >> 8;
            int gg = (int)((c >> 8) & 0xFF) * f >> 8;
            int bb = (int)(c & 0xFF) * f >> 8;
            *p = (unsigned int)((rr << 16) | (gg << 8) | bb);
        }
    }
}

static void RenderWallBand(int x0, int x1) {
    for (int x = x0; x < x1; x++) {
        RecordOpaqueWall(x,0,0);
#ifndef CANITY_WEB
        /* Each worker is responsible for this same disjoint x-range. */
        if(s_wallCollect)s_wallColumns[x]=(WallCombineColumn){0};
#endif
        WallRay ray = CastWallRay(x);
        RenderWallSurface(x, &ray);
    }
}
