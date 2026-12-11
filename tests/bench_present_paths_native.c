/* Private Win32 desktop benchmark of CPU Only/GDI fallback geometry, with
   actual window RGB readback and ABBA presentation+GdiFlush timing.
   gcc -std=c99 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -Iinclude
   tests/bench_present_paths_native.c -Wl,--gc-sections -lgdi32 -luser32 -lwinmm -o present-paths.exe */
#define CANITY_D3D11_PRESENTER
#include "common.h"
static int denyLetterbox;
static HBITMAP WINAPI QaCompatibleBitmap(HDC dc,int w,int h) {
    return denyLetterbox ? NULL : CreateCompatibleBitmap(dc,w,h);
}
#define CreateCompatibleBitmap QaCompatibleBitmap
#include "../src/platform/plat_win32.c"
#undef CreateCompatibleBitmap
HWND g_hwnd;
int winW,winH;

#define REQUIRE(x) do{if(!(x)){fprintf(stderr,"line %d: %s (winerr=%lu)\n",__LINE__,#x,GetLastError());return 1;}}while(0)
static LARGE_INTEGER freq;
static unsigned color(unsigned x,unsigned y,unsigned frame){
    return ((x*17u+y*39u+frame*29u)&255u)|
           (((x*7u+y*13u+frame*8u)&255u)<<8)|(((x*33u+y*29u+frame*53u)&255u)<<16);
}
static void pattern(unsigned *s,int w,int h,unsigned frame) {
    for(int y=0;y<h;y++)for(int x=0;x<w;x++)s[(size_t)y*w+x]=color(x,y,frame);
}
/* 9f52312 path, with pre-acquired letterbox surface like its steady-state. */
static void baseFrame(const PlatPresentRect *r,HDC buf) {
    HDC d=GetDC(g_hwnd);
    if(r->fullBleed) {
        SetStretchBltMode(d,COLORONCOLOR);
        StretchBlt(d,0,0,r->cw,r->ch,s_memDC,0,0,s_targetW,s_targetH,SRCCOPY);
    } else {
        RECT area={0,0,r->cw,r->ch};
        FillRect(buf,&area,(HBRUSH)GetStockObject(BLACK_BRUSH));
        SetStretchBltMode(buf,COLORONCOLOR);
        StretchBlt(buf,r->dx,r->dy,r->dw,r->dh,s_memDC,0,0,s_targetW,s_targetH,SRCCOPY);
        BitBlt(d,0,0,r->cw,r->ch,buf,0,0,SRCCOPY);
    }
    ReleaseDC(g_hwnd,d);
}
static HBITMAP Dib(HDC d,int w,int h,unsigned **p) {
    BITMAPINFO bi={0};
    bi.bmiHeader.biSize=sizeof bi.bmiHeader;bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;
    bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;
    return CreateDIBSection(d,&bi,DIB_RGB_COLORS,(void**)p,NULL,0);
}
static int verify(const char *tag,const PlatPresentRect *r) {
    HDC d=GetDC(g_hwnd),a=CreateCompatibleDC(d),b=CreateCompatibleDC(d);
    unsigned *got=NULL,*ref=NULL;
    HBITMAP am=Dib(a,r->cw,r->ch,&got),bm=Dib(b,r->cw,r->ch,&ref);
    REQUIRE(a&&b&&am&&bm&&got&&ref&&SelectObject(a,am)&&SelectObject(b,bm));
    REQUIRE(BitBlt(a,0,0,r->cw,r->ch,d,0,0,SRCCOPY));
    GdiFlush();
    if (denyLetterbox) {
        /* 9f52312 fails to draw in this case: compare equivalent direct
           Win32 primitives instead of comparing with a retained old frame. */
        RECT all={0,0,r->cw,r->ch};
        FillRect(d,&all,(HBRUSH)GetStockObject(BLACK_BRUSH));
        SetStretchBltMode(d,COLORONCOLOR);
        REQUIRE(StretchBlt(d,r->dx,r->dy,r->dw,r->dh,s_memDC,0,0,s_targetW,s_targetH,SRCCOPY));
    } else {
        HDC stage=CreateCompatibleDC(d);HBITMAP sm=CreateCompatibleBitmap(d,r->cw,r->ch);
        REQUIRE(stage&&sm&&SelectObject(stage,sm));
        baseFrame(r,stage);GdiFlush();
        DeleteDC(stage);DeleteObject(sm);
    }
    REQUIRE(BitBlt(b,0,0,r->cw,r->ch,d,0,0,SRCCOPY));
    GdiFlush();
    int mismatch=0,sz=r->cw*r->ch;
    for(int i=0;i<sz;i++)if((got[i]^ref[i])&0xffffff) {
        if(!mismatch)fprintf(stderr,"%s first mismatch %d,%d %06x != %06x\n",tag,i%r->cw,i/r->cw,got[i]&0xffffff,ref[i]&0xffffff);
        ++mismatch;
    }
    printf("%s: %d mismatches / %d displayed RGB pixels\n",tag,mismatch,sz);
    DeleteDC(a);DeleteDC(b);DeleteObject(am);DeleteObject(bm);ReleaseDC(g_hwnd,d);
    return mismatch!=0;
}
static int order(const void *a,const void *b){
    double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);
}
static int64_t ticks(void){LARGE_INTEGER v;QueryPerformanceCounter(&v);return v.QuadPart;}
static double ms(int64_t v){return (double)v*1000.0/freq.QuadPart;}
static int bench(const char *tag,const PlatPresentRect *r,int w,int h) {
    unsigned *p=PlatAcquireTarget(w,h);REQUIRE(p);pattern(p,w,h,17);
    REQUIRE(SetWindowPos(g_hwnd,NULL,0,0,r->cw,r->ch,SWP_NOACTIVATE|SWP_NOZORDER));
    HDC d=GetDC(g_hwnd),b=CreateCompatibleDC(d);
    HBITMAP bm=CreateCompatibleBitmap(d,r->cw,r->ch);
    REQUIRE(d&&b&&bm&&SelectObject(b,bm));
    ReleaseDC(g_hwnd,d);
    enum { EACH=36, TOTAL=4*EACH };
    double sample[2][TOTAL];int used[2]={0,0};
    for(int run=0;run<8;run++){
        int after=(run%4==1||run%4==2);
        for(int i=-5;i<EACH;i++){
            p[0]=color(i+16,0,run);
            int64_t begin=ticks();
            if(after)PlatPresentFrame(r,p,w,h);else baseFrame(r,b);
            GdiFlush();
            if(i>=0)sample[after][used[after]++]=ms(ticks()-begin);
        }
    }
    for(int i=0;i<2;i++){
        REQUIRE(used[i]==TOTAL);qsort(sample[i],TOTAL,sizeof(double),order);
        printf("%s %s n=%d p50=%.3f p95=%.3f max=%.3f\n",tag,i?"new":"9f52312",TOTAL,
            sample[i][TOTAL/2],sample[i][(TOTAL*95+99)/100-1],sample[i][TOTAL-1]);
    }
    DeleteDC(b);DeleteObject(bm);return 0;
}
int main(void) {
    QueryPerformanceFrequency(&freq);SetProcessDPIAware();
    char name[80];snprintf(name,sizeof name,"CANITY-CPU-Present-%lu",GetCurrentProcessId());
    HDESK prev=GetThreadDesktop(GetCurrentThreadId());
    HDESK desk=CreateDesktopA(name,NULL,NULL,0,DESKTOP_CREATEWINDOW|DESKTOP_READOBJECTS|DESKTOP_WRITEOBJECTS,NULL);
    REQUIRE(desk&&SetThreadDesktop(desk));
    WNDCLASSA wc={0};wc.lpfnWndProc=DefWindowProcA;wc.lpszClassName=name;wc.hInstance=GetModuleHandleA(NULL);
    REQUIRE(RegisterClassA(&wc));
    g_hwnd=CreateWindowExA(WS_EX_NOACTIVATE,name,name,WS_POPUP|WS_VISIBLE,0,0,960,713,NULL,NULL,wc.hInstance,NULL);
    REQUIRE(g_hwnd&&GetForegroundWindow()!=g_hwnd);
    unsigned *p=PlatAcquireTarget(640,360);REQUIRE(p);
    PlatPresentRect a={0,3,85,954,537,960,713};
    pattern(p,640,360,3);PlatPresentFrame(&a,p,640,360);GdiFlush();REQUIRE(!verify("bars new",&a));
    pattern(p,640,360,7);PlatPresentFrame(&a,p,640,360);GdiFlush();REQUIRE(!verify("bars cached after full redraw",&a));
    PlatPresentRect b={0,72,0,815,713,960,713};
    pattern(p,640,360,15);PlatPresentFrame(&b,p,640,360);GdiFlush();REQUIRE(!verify("changed geometry at same size",&b));
    PlatPresentRect c={1,0,0,960,713,960,713};
    pattern(p,640,360,19);PlatPresentFrame(&c,p,640,360);GdiFlush();REQUIRE(!verify("full bleed",&c));
    pattern(p,640,360,25);PlatPresentFrame(&a,p,640,360);GdiFlush();REQUIRE(!verify("return to cached backbuffer",&a));
    SetWindowPos(g_hwnd,NULL,0,0,1001,717,SWP_NOACTIVATE|SWP_NOZORDER);
    PlatPresentRect z={0,0,78,1001,563,1001,717};
    denyLetterbox=1;
    pattern(p,640,360,31);PlatPresentFrame(&z,p,640,360);GdiFlush();REQUIRE(!verify("forced bitmap failure draws full HWND",&z));
    denyLetterbox=0;
    pattern(p,640,360,47);PlatPresentFrame(&z,p,640,360);GdiFlush();REQUIRE(!verify("compatible buffer restored",&z));
    s_useDIB=0;
    pattern(p,640,360,51);PlatPresentFrame(&z,p,640,360);GdiFlush();
    s_useDIB=1; REQUIRE(!verify("raw memory StretchDIBits",&z));
    SetWindowPos(g_hwnd,NULL,0,0,960,713,SWP_NOACTIVATE|SWP_NOZORDER);
    p=PlatAcquireTarget(960,713);REQUIRE(p);
    pattern(p,960,713,66);PlatPresentFrame(&c,p,960,713);GdiFlush();REQUIRE(!verify("native 1:1 unchanged direct path",&c));
    REQUIRE(!bench("1:1 source in bars 1920x1080 -> 1920x1200",
        &(PlatPresentRect){0,0,60,1920,1080,1920,1200},1920,1080));
    REQUIRE(!bench("720p in 2K-ish bars 1280x720 -> 2304x1440",
        &(PlatPresentRect){0,0,72,2304,1296,2304,1440},1280,720));
    REQUIRE(!bench("no scaling 2560x1440",
        &(PlatPresentRect){1,0,0,2560,1440,2560,1440},2560,1440));
    PlatShutdown();DestroyWindow(g_hwnd);UnregisterClassA(name,wc.hInstance);
    REQUIRE(SetThreadDesktop(prev)&&CloseDesktop(desk));
    return 0;
}

