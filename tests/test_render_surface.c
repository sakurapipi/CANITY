/* Standalone renderer regression; link only render_surface.c. No window/save. */
#include "render.h"
#include "present_api.h"
#include "plat.h"

int renderW, renderH, pixelBudget=PIXEL_BUDGET, winW=1280, winH=720;
int resIndex=RES_AUTO, renderScaleIndex, uiDirty, isFullscreen;
unsigned int* pixels;
unsigned char* vignetteMask;
const int renderScales[4]={100,75,50,25};
const int resolutions[RES_COUNT][2]={{800,600},{1024,768},{1280,720},{1366,768},
    {1600,900},{1920,1080},{2560,1440},{0,0}};
int clientW=1280,clientH=720;
static int allocW,allocH,denyLarge;
static int checks,failures;
static unsigned int* buffer;

int ArtStyleDoll(void) { return 1; }
void PlatWindowSize(int* w,int* h) { *w=clientW; *h=clientH; }
unsigned int* PlatAcquireTarget(int w,int h) {
    allocW=w; allocH=h;
    if (denyLarge && (w>800 || h>600)) return NULL;
    unsigned int* next=realloc(buffer,(size_t)w*h*sizeof(*next));
    if (!next) abort();
    buffer=next;
    return buffer;
}

static void check(int condition,const char* description) {
    ++checks;
    if (!condition) { ++failures; printf("FAIL: %s (actual %dx%d, quality %d)\n",
        description,renderW,renderH,renderScaleIndex); }
}

int main(void) {
#ifdef CANITY_WEB
    pixelBudget=360000;
    clientW=2560; clientH=1440;
    int fullArea=0;
    for (renderScaleIndex=0;renderScaleIndex<4;++renderScaleIndex) {
        resIndex=6;
        InitPixels();
        const int area=renderW*renderH;
        const int budget=(int)((int64_t)pixelBudget*renderScales[renderScaleIndex]*renderScales[renderScaleIndex]/10000);
        if (renderScaleIndex==0) fullArea=area;
        check(renderScaleIndex==3 ? (renderW==200 && renderH==120) : (area<=budget && area>=budget*.96), "Web preserves legacy scaled budget and minimum canvas height");
        check(renderScaleIndex==0 || area<fullArea,"Web quality still reduces canvas resolution");
        check(pixels==buffer && allocW==renderW && allocH==renderH,"Web target uses calculated canvas dimensions");
        check(craftTex!=NULL,"Web keeps Doll texture at all tiers");
    }
#else
    for (resIndex=0;resIndex<RES_AUTO;++resIndex) {
        for (renderScaleIndex=0;renderScaleIndex<4;++renderScaleIndex) {
            InitPixels();
            check(renderW==resolutions[resIndex][0] && renderH==resolutions[resIndex][1],
                  "Windows explicit preset exact regardless of quality or physical client");
            check(pixels==buffer && allocW==renderW && allocH==renderH && vignetteMask!=NULL,
                  "Windows allocated target and vignette have applied dimensions");
            check((craftTex!=NULL)==(renderScaleIndex<3),"Windows Minimal drops decorative doll texture only");
            check(uiDirty,"Windows resize marks view dirty");
            uiDirty=0;
        }
    }
    resIndex=RES_AUTO;
    clientW=3840; clientH=2160;
    int autoW=0,autoH=0;
    for (renderScaleIndex=0;renderScaleIndex<4;++renderScaleIndex) {
        InitPixels();
        if (renderScaleIndex==0) {autoW=renderW; autoH=renderH;}
        check(renderW==autoW && renderH==autoH,"Windows Auto resolution is independent of quality");
        check(renderW*renderH<=pixelBudget && renderW*renderH>=pixelBudget*.98
            && abs(renderW*9-renderH*16)<16,"Windows Auto maintains client aspect and safe budget");
    }
    check(autoW==2560 && autoH==1440,"Windows 4K desktop fits the default QHD Auto ceiling");
    pixelBudget=600*450;clientW=1600;clientH=1200;
    InitPixels();
    check(renderW==600 && renderH==450,"Native Auto respects a lower client budget");
    pixelBudget=PIXEL_BUDGET;
    clientW=640; clientH=480;
    renderScaleIndex=3;
    InitPixels();
    check(renderW==640 && renderH==480,"Windows Auto leaves small clients at native size");
    clientW=clientH=0;
    InitPixels();
    check(renderW*renderH<=pixelBudget && abs(renderW*9-renderH*16)<16,
          "Windows Auto before HWND uses a budgeted fallback aspect");
    denyLarge=1;
    resIndex=6;
    InitPixels();
    check(pixels==buffer && renderW==800 && renderH==600 && resIndex==6,
          "Windows allocation fallback is usable and leaves requested preset intact");
#endif
    free(buffer); free(vignetteMask); free(craftTex);
    printf("Render surface: %d/%d checks passed\n",checks-failures,checks);
    return failures!=0;
}
