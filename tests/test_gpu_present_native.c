/* Isolated Windows native GPU presenter test. No main loop, inputs, profile or foreground.
   gcc -std=c99 -O2 -Wall -Wextra -Werror -ffunction-sections -fdata-sections -Iinclude
   tests/test_gpu_present_native.c -Wl,--gc-sections -lgdi32 -luser32 -lwinmm -o test-gpu.exe */
#define CANITY_D3D11_PRESENTER
#include "common.h"
static const wchar_t *testDll=L"d3d11.dll";
#define CANITY_GPU_RUNTIME_DLL testDll
static ULONGLONG testNow=10000;
#define CANITY_GPU_NOW() testNow
static HANDLE entered,startupGate;
static volatile LONG coldJobs;
static void holdStartup(void){
    InterlockedIncrement(&coldJobs);SetEvent(entered);
    WaitForSingleObject(startupGate,10000);
}
#define CANITY_GPU_WARM_TEST_BEGIN() holdStartup()
#include "../src/platform/plat_win32.c"
HWND g_hwnd;
int winW,winH;
#define MUST(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s, winerr=%lu\n",__LINE__,#x,GetLastError());return 1;}}while(0)
static double sample[256];
static LARGE_INTEGER frequency;
static int64_t tick(void){LARGE_INTEGER t;QueryPerformanceCounter(&t);return t.QuadPart;}
static double elapsed(int64_t a){return 1.e3*a/frequency.QuadPart;}
static int order(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
static void stat(const char *tag,int n,int o){
    qsort(sample,n,sizeof *sample,order);
    printf("%s n=%d p50=%.3f p95=%.3f p99=%.3f max=%.3f occluded=%d\n",
        tag,n,sample[n/2],sample[(n*95+99)/100-1],sample[(n*99+99)/100-1],sample[n-1],o);
}
static unsigned int sampleColor(int x,int y) {
    return ((unsigned)(x*29+y*17)&255u) | (((unsigned)(x*13+y*3)&255u)<<8) |
           (((unsigned)(x*3+y*31)&255u)<<16);
}
static int verify(const PlatPresentRect *r,const unsigned *s,int w,int h) {
    /* Read the actual unorm hardware backbuffer, no screenshots/desktop access. */
    HRESULT hr=GpuCompose(r,s,w,h);MUST(SUCCEEDED(hr));
    D3D11_TEXTURE2D_DESC td;ID3D11Texture2D_GetDesc(s_gpu.back,&td);
    td.Usage=D3D11_USAGE_STAGING;td.BindFlags=td.MiscFlags=0;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D *st=NULL;
    MUST(SUCCEEDED(ID3D11Device_CreateTexture2D(s_gpu.dev,&td,NULL,&st)));
    ID3D11DeviceContext_CopyResource(s_gpu.ctx,(ID3D11Resource*)st,(ID3D11Resource*)s_gpu.back);
    D3D11_MAPPED_SUBRESOURCE map;
    MUST(SUCCEEDED(ID3D11DeviceContext_Map(s_gpu.ctx,(ID3D11Resource*)st,0,D3D11_MAP_READ,0,&map)));
    BITMAPINFO bi={0};bi.bmiHeader.biSize=sizeof bi.bmiHeader;bi.bmiHeader.biWidth=r->cw;bi.bmiHeader.biHeight=-r->ch;
    bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
    unsigned *ref=NULL; HDC dc=CreateCompatibleDC(NULL);
    HBITMAP bm=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&ref,NULL,0);
    MUST(dc&&bm&&ref);HGDIOBJ old=SelectObject(dc,bm);MUST(old);
    memset(ref,0,(size_t)r->cw*r->ch*4);
    SetStretchBltMode(dc,COLORONCOLOR);
    MUST(StretchBlt(dc,r->dx,r->dy,r->dw,r->dh,s_memDC,0,0,w,h,SRCCOPY));GdiFlush();
    long bad=0;
    for(int y=0;y<r->ch;++y){
        const unsigned *row=(const unsigned*)((const char*)map.pData+(size_t)y*map.RowPitch);
        for(int x=0;x<r->cw;++x) if(((row[x]^ref[(size_t)y*r->cw+x])&0xffffff)!=0) {
            if(!bad)printf("first RGB mismatch %d,%d GPU=%06x GDI=%06x\n",x,y,row[x]&0xffffff,ref[(size_t)y*r->cw+x]&0xffffff);
            ++bad;
        }
    }
    ID3D11DeviceContext_Unmap(s_gpu.ctx,(ID3D11Resource*)st,0);ID3D11Texture2D_Release(st);
    SelectObject(dc,old);DeleteObject(bm);DeleteDC(dc);
    printf("RGB %dx%d -> %dx%d rect=%d,%d %dx%d: %ld mismatches of %d\n",
        w,h,r->cw,r->ch,r->dx,r->dy,r->dw,r->dh,bad,r->cw*r->ch);
    return bad!=0;
}
static int run(const PlatPresentRect *r,int w,int h,int count) {
    unsigned *src=PlatAcquireTarget(w,h);MUST(src);
    for(int y=0;y<h;y++)for(int x=0;x<w;x++)src[(size_t)y*w+x]=sampleColor(x,y);
    SetWindowPos(g_hwnd,NULL,0,0,r->cw,r->ch,SWP_NOACTIVATE|SWP_NOZORDER);
    int bad=verify(r,src,w,h);
    ID3D11Query *q=NULL;D3D11_QUERY_DESC qd={D3D11_QUERY_EVENT,0};
    MUST(SUCCEEDED(ID3D11Device_CreateQuery(s_gpu.dev,&qd,&q)));
    int occ=0;
    for(int i=-16;i<count;i++){
        src[0]=(unsigned)i;int64_t t=tick();
        HRESULT hr=GpuCompose(r,src,w,h);MUST(SUCCEEDED(hr));
        hr=IDXGISwapChain_Present(s_gpu.chain,0,0);MUST(SUCCEEDED(hr));
        if(i>=0){sample[i]=elapsed(tick()-t);occ+=(hr==DXGI_STATUS_OCCLUDED);}
    }
    stat("D3D upload+compose+Present (submission)",count,occ);
    occ=0;
    for(int i=-8;i<count;i++){
        int64_t t=tick();HRESULT hr=GpuCompose(r,src,w,h);MUST(SUCCEEDED(hr));
        ID3D11DeviceContext_End(s_gpu.ctx,(ID3D11Asynchronous*)q);ID3D11DeviceContext_Flush(s_gpu.ctx);
        BOOL done=FALSE; HRESULT qhr;do{qhr=ID3D11DeviceContext_GetData(s_gpu.ctx,(ID3D11Asynchronous*)q,&done,sizeof done,0);}while(qhr==S_FALSE);
        MUST(SUCCEEDED(qhr)&&done);
        if(i>=0){sample[i]=elapsed(tick()-t);occ+=(hr==DXGI_STATUS_OCCLUDED);}
    }
    stat("D3D upload+compose+GPU-event (no Present)",count,0);
    occ=0;
    for(int i=-8;i<count;i++){
        int64_t t=tick();HRESULT hr=GpuCompose(r,src,w,h);MUST(SUCCEEDED(hr));
        hr=IDXGISwapChain_Present(s_gpu.chain,0,0);MUST(SUCCEEDED(hr));
        ID3D11DeviceContext_End(s_gpu.ctx,(ID3D11Asynchronous*)q);ID3D11DeviceContext_Flush(s_gpu.ctx);
        BOOL done=FALSE; HRESULT qhr;do{qhr=ID3D11DeviceContext_GetData(s_gpu.ctx,(ID3D11Asynchronous*)q,&done,sizeof done,0);}while(qhr==S_FALSE);
        MUST(SUCCEEDED(qhr)&&done);
        if(i>=0){sample[i]=elapsed(tick()-t);occ+=(hr==DXGI_STATUS_OCCLUDED);}
    }
    stat("D3D upload+compose+Present+GPU-event",count,occ);ID3D11Query_Release(q);
    s_presentMode=PRESENT_CPU_ONLY;
    for(int i=-8;i<count;i++){
        int64_t t=tick();PlatPresentFrame(r,src,w,h);GdiFlush();if(i>=0)sample[i]=elapsed(tick()-t);
    }
    stat("GDI present+flush",count,0);s_presentMode=PRESENT_GPU_COMBINE;
    return bad;
}
static int awaitRoute(const PlatPresentRect *r,unsigned *s,int w,int h,int wanted){
    DWORD start=GetTickCount();
    do{
        PlatPresentFrame(r,s,w,h);
        if(PlatPresentRoute()==wanted)return 1;
        Sleep(2);
    }while((DWORD)(GetTickCount()-start)<10000);
    return 0;
}
static int sameGdiPixel(const PlatPresentRect *r,COLORREF expected){
    HDC check=GetDC(g_hwnd);COLORREF got=GetPixel(check,r->dx,r->dy);
    ReleaseDC(g_hwnd,check);
    if(got!=expected)fprintf(stderr,"Expected RGB %06lx, sampled %06lx\n",(unsigned long)expected,(unsigned long)got);
    return got==expected;
}
int main(int argc,char**argv) {
    int n=argc>1?atoi(argv[1]):80;
    MUST(n>=4&&n<=256); QueryPerformanceFrequency(&frequency); MUST(timeBeginPeriod(1)==TIMERR_NOERROR);
    char name[96];snprintf(name,sizeof name,"CANITY-GPU-Test-%lu",GetCurrentProcessId());
    HDESK olddesk=GetThreadDesktop(GetCurrentThreadId());
    int hidden=argc>2&&!strcmp(argv[2],"hidden");
    HDESK desk=hidden?NULL:CreateDesktopA(name,NULL,NULL,0,DESKTOP_CREATEWINDOW|DESKTOP_READOBJECTS|DESKTOP_WRITEOBJECTS,NULL);
    MUST(hidden||(desk&&SetThreadDesktop(desk)));SetProcessDPIAware();
    WNDCLASSA wc={0};wc.lpfnWndProc=DefWindowProcA;wc.lpszClassName="CANITY-GPU-QA";wc.hInstance=GetModuleHandleA(NULL);
    MUST(RegisterClassA(&wc));
    g_hwnd=CreateWindowExA(WS_EX_NOACTIVATE,wc.lpszClassName,name,WS_POPUP|(hidden?0:WS_VISIBLE),0,0,2560,1440,NULL,NULL,wc.hInstance,NULL);
    MUST(g_hwnd&&GetForegroundWindow()!=g_hwnd);
    PlatPresentRect a={1,0,0,2560,1440,2560,1440},b={0,0,180,2560,1440,2560,1800};
    PlatPresentRect scaled={0,0,180,2560,1440,2560,1800}, odd={0,0,23,1377,775,1377,821};
    unsigned *s=PlatAcquireTarget(2560,1440);MUST(s);
    PlatPresentFrame(&a,s,2560,1440);MUST(!s_gpu.dll&&PlatPresentRoute()==PRESENT_ROUTE_CPU);
    DXGI_ADAPTER_DESC1 fake={0};fake.VendorId=0x1414;fake.DeviceId=0x8c;MUST(!GpuRealAdapter(&fake));
    fake.VendorId=0x10de;fake.Flags=DXGI_ADAPTER_FLAG_SOFTWARE;MUST(!GpuRealAdapter(&fake));
    fake.Flags=DXGI_ADAPTER_FLAG_REMOTE;MUST(!GpuRealAdapter(&fake));
    fake.Flags=0;MUST(GpuRealAdapter(&fake));
    entered=CreateEventW(NULL,TRUE,FALSE,NULL);startupGate=CreateEventW(NULL,TRUE,FALSE,NULL);
    MUST(entered&&startupGate);
    GpuSelectMode(PRESENT_GPU_COMBINE);
    MUST(!GpuFrame(g_hwnd,&a,s,2560,1440)&&!s_gpu.dll&&PlatPresentRoute()==PRESENT_ROUTE_NATIVE);
    SetWindowPos(g_hwnd,NULL,0,0,b.cw,b.ch,SWP_NOACTIVATE|SWP_NOZORDER);
    /* The cold worker is deliberately held. Mode switches, real window pixels,
       native fast path and changing client dimensions must progress without
       waiting on it. No worker is allowed to touch the HWND. */
    const int64_t first=tick();
    s[0]=0x00934a18u;PlatPresentFrame(&b,s,2560,1440);GdiFlush();
    double kickoffMs=elapsed(tick()-first);
    MUST(PlatPresentRoute()==PRESENT_ROUTE_PENDING&&!s_gpu.dev);
    MUST(WaitForSingleObject(entered,2000)==WAIT_OBJECT_0&&coldJobs==1);
    if(!hidden)MUST(sameGdiPixel(&b,RGB(0x93,0x4a,0x18)));
    (void)PlatPresentNeedsFrame();MUST(!PlatPresentNeedsFrame());
    const DWORD windowed=WS_OVERLAPPEDWINDOW|(hidden?0:WS_VISIBLE);
    const DWORD borderless=WS_POPUP|(hidden?0:WS_VISIBLE);
    RECT size={0,0,947,533};MUST(AdjustWindowRectEx(&size,windowed,FALSE,WS_EX_NOACTIVATE));
    SetWindowLongPtr(g_hwnd,GWL_STYLE,(LONG_PTR)windowed);
    MUST(SetWindowPos(g_hwnd,NULL,0,0,size.right-size.left,size.bottom-size.top,SWP_NOACTIVATE|SWP_NOZORDER|SWP_FRAMECHANGED));
    RECT client;MUST(GetClientRect(g_hwnd,&client)&&client.right==947&&client.bottom==533);
    PlatPresentRect small={1,0,0,947,533,947,533};PlatPresentFrame(&small,s,2560,1440);GdiFlush();
    MUST(!s_gpu.dev&&coldJobs==1&&PlatPresentRoute()==PRESENT_ROUTE_PENDING);
    SetWindowLongPtr(g_hwnd,GWL_STYLE,(LONG_PTR)borderless);
    MUST(SetWindowPos(g_hwnd,NULL,0,0,b.cw,b.ch,SWP_NOACTIVATE|SWP_NOZORDER|SWP_FRAMECHANGED));
    MUST(GetClientRect(g_hwnd,&client)&&client.right==b.cw&&client.bottom==b.ch);
    GpuSelectMode(PRESENT_CPU_ONLY);PlatPresentFrame(&b,s,2560,1440);
    MUST(!s_warm&&!s_gpu.dev&&PlatPresentRoute()==PRESENT_ROUTE_CPU);
    GpuSelectMode(PRESENT_GPU_COMBINE);
    for(int q=0;q<10;++q)MUST(!GpuFrame(g_hwnd,&b,s,2560,1440)&&PlatPresentRoute()==PRESENT_ROUTE_PENDING);
    MUST(coldJobs==1);
    MUST(!GpuFrame(g_hwnd,&a,s,2560,1440)&&PlatPresentRoute()==PRESENT_ROUTE_NATIVE);
    SetEvent(startupGate);
    DWORD drain=GetTickCount();
    while(InterlockedCompareExchange(&s_warmLive,0,0)&&(DWORD)(GetTickCount()-drain)<10000)Sleep(2);
    MUST(!InterlockedCompareExchange(&s_warmLive,0,0)&&!s_warm&&!s_gpu.dev&&coldJobs==1);
    printf("Held driver startup: CPU HWND frames/selection/resize/native continue; cancellation discarded old device; jobs=%ld first_CPU_ms=%.2f\n",(long)coldJobs,kickoffMs);
    testDll=L"CANITY-absent-D3D11-QA.dll";
    s[0]=0x00a65c31u;PlatPresentFrame(&b,s,2560,1440);GdiFlush();
    MUST(awaitRoute(&b,s,2560,1440,PRESENT_ROUTE_FALLBACK));GdiFlush();
    MUST(!s_gpu.dll&&!s_gpu.dev&&PlatPresentRoute()==PRESENT_ROUTE_FALLBACK);
    if(!hidden){HDC check=GetDC(g_hwnd);COLORREF got=GetPixel(check,b.dx,b.dy);ReleaseDC(g_hwnd,check);
        printf("after forced runtime failure: GDI HWND pixel=%06lx\n",(long)got);
        MUST(got==RGB(0xa6,0x5c,0x31));}
    testDll=L"d3d11.dll";PlatPresentFrame(&b,s,2560,1440);MUST(PlatPresentRoute()==PRESENT_ROUTE_FALLBACK&&!s_gpu.dev);
    GpuSelectMode(PRESENT_GPU_COMBINE);
    int64_t t=tick();MUST(awaitRoute(&b,s,2560,1440,PRESENT_ROUTE_D3D11));
    printf("Hardware vendor=%04lx device=%04lx flags=%lu name=%ls feature=0x%x present=0x%08lx startup_ms=%.2f\n",
        (unsigned long)s_gpu.adapter.VendorId,(unsigned long)s_gpu.adapter.DeviceId,(unsigned long)s_gpu.adapter.Flags,
        s_gpu.adapter.Description,s_gpu.level,(unsigned long)(DWORD)s_gpu.lastPresent,elapsed(tick()-t));
    MUST(PlatPresentRoute()==PRESENT_ROUTE_D3D11);
    MUST(!GpuFrame(g_hwnd,&a,s,2560,1440)&&PlatPresentRoute()==PRESENT_ROUTE_NATIVE);
    int bad=run(&a,2560,1440,n);bad|=run(&b,2560,1440,n);bad|=run(&scaled,1280,720,n);bad|=run(&odd,947,533,n/2);
    /* Check actual Windows window-fit downscales, both integral and fractional. */
    PlatPresentRect half={1,0,0,1280,720,1280,720}, fit={0,0,3,2235,1257,2235,1263};
    unsigned *large=PlatAcquireTarget(2560,1440);MUST(large);
    for(int y=0;y<1440;y++)for(int x=0;x<2560;x++)large[(size_t)y*2560+x]=sampleColor(x,y);
    bad|=verify(&half,large,2560,1440);bad|=verify(&fit,large,2560,1440);
    MUST(!GpuFailure(DXGI_ERROR_DEVICE_REMOVED)&&PlatPresentRoute()==PRESENT_ROUTE_FALLBACK&&!s_gpu.dev&&!s_gpu.dll);
    s=PlatAcquireTarget(2560,1440);s[0]=0x002a61d4u;
    SetWindowPos(g_hwnd,NULL,0,0,b.cw,b.ch,SWP_NOACTIVATE|SWP_NOZORDER);
    PlatPresentFrame(&b,s,2560,1440);GdiFlush();MUST(!s_gpu.dll&&PlatPresentRoute()==PRESENT_ROUTE_FALLBACK);
    if(!hidden){HDC check=GetDC(g_hwnd);COLORREF got=GetPixel(check,b.dx,b.dy);ReleaseDC(g_hwnd,check);
        printf("after simulated device loss: GDI HWND pixel=%06lx\n",(long)got);
        MUST(got==RGB(0x2a,0x61,0xd4));}
    LONG starts=coldJobs;
    for(int i=0;i<64;++i){testNow+=15;MUST(!GpuFrame(g_hwnd,&b,s,2560,1440));}
    MUST(coldJobs==starts&&PlatPresentRoute()==PRESENT_ROUTE_FALLBACK);
    testNow+=40;
    MUST(awaitRoute(&b,s,2560,1440,PRESENT_ROUTE_D3D11)&&coldJobs==starts+1);
    bad|=verify(&b,s,2560,1440); /* exact same GDI RGB after the actual device rebuild */
    MUST(!GpuFailure(DXGI_ERROR_DEVICE_RESET));
    testNow+=3999;MUST(!GpuFrame(g_hwnd,&b,s,2560,1440)&&coldJobs==starts+1);
    testNow+=1;MUST(awaitRoute(&b,s,2560,1440,PRESENT_ROUTE_D3D11)&&coldJobs==starts+2);
    MUST(!GpuFailure(DXGI_ERROR_DEVICE_REMOVED));testNow+=600000;
    MUST(!GpuFrame(g_hwnd,&b,s,2560,1440)&&PlatPresentRoute()==PRESENT_ROUTE_FALLBACK&&coldJobs==starts+2);
    MUST(!GpuFrame(g_hwnd,&a,s,2560,1440)&&PlatPresentRoute()==PRESENT_ROUTE_NATIVE);
    MUST(!GpuFrame(g_hwnd,&b,s,2560,1440)&&PlatPresentRoute()==PRESENT_ROUTE_FALLBACK);
    printf("Two automatically recreated hardware devices on simulated transient loss; third loss stays CPU. Final cold-start count=%ld\n",(long)coldJobs);
    PlatShutdown();CloseHandle(entered);CloseHandle(startupGate);DestroyWindow(g_hwnd);g_hwnd=NULL;UnregisterClassA(wc.lpszClassName,wc.hInstance);
    MUST(hidden||(SetThreadDesktop(olddesk)&&CloseDesktop(desk)));
    timeEndPeriod(1);
    printf("default CPU, missing runtime immediate/sticky GDI fallback, software+remote rejection, simulated device loss/immediate GDI/deferred real recovery: OK\n");
    return bad;
}
