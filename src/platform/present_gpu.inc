/* Opt-in presentation of the already-finished CPU frame. No changes to scene,
   quality, input, saves, or pacing. This is private to plat_win32.c. */
#include "present_shaders.inc"

static struct {
    HMODULE dll;
    ID3D11Device *dev;
    ID3D11DeviceContext *ctx;
    IDXGISwapChain *chain;
    ID3D11Texture2D *back, *tex;
    ID3D11ShaderResourceView *srv;
    ID3D11RenderTargetView *rtv;
    ID3D11VertexShader *vs;
    ID3D11PixelShader *ps;
    ID3D11Buffer *geometry;
    UINT lastGeometry[8];
    int cw,ch,sw,sh,occluded;
    HRESULT lastPresent;
    DXGI_ADAPTER_DESC1 adapter;
    D3D_FEATURE_LEVEL level;
} s_gpu;
static const GUID gpu_iid_dxdev={0x77db970f,0x6276,0x48ba,{0xba,0x28,0x07,0x01,0x43,0xb4,0x39,0x2c}};
static const GUID gpu_iid_ad1={0x29038f61,0x3839,0x4626,{0x91,0xfd,0x08,0x68,0x79,0x01,0x1a,0x05}};
static const GUID gpu_iid_factory={0x7b7166ec,0x21c7,0x44ae,{0xb2,0x1a,0xc9,0xae,0x32,0x1a,0xe3,0x69}};
static const GUID gpu_iid_tex={0x6f15aaf2,0xd208,0x4e89,{0x9a,0xb4,0x48,0x95,0x35,0xd3,0x4f,0x9c}};
#define GPU_DROP(p) do { if(p){ (p)->lpVtbl->Release(p); (p)=NULL; } } while(0)

static void GpuWarmCancel(void);
static void GpuClose(void) {
    GpuWarmCancel();
    if(s_gpu.ctx) ID3D11DeviceContext_ClearState(s_gpu.ctx);
    GPU_DROP(s_gpu.srv); GPU_DROP(s_gpu.tex); GPU_DROP(s_gpu.geometry);
    GPU_DROP(s_gpu.ps); GPU_DROP(s_gpu.vs); GPU_DROP(s_gpu.rtv); GPU_DROP(s_gpu.back);
    GPU_DROP(s_gpu.chain);
    if(s_gpu.ctx) ID3D11DeviceContext_Flush(s_gpu.ctx);
    GPU_DROP(s_gpu.ctx); GPU_DROP(s_gpu.dev);
    if(s_gpu.dll) FreeLibrary(s_gpu.dll);
    memset(&s_gpu,0,sizeof s_gpu);
}
static int s_presentMode;
static int s_presentRoute;
static int s_gpuUnavailable, s_retryCount, s_routeDirty, s_wantsGpu;
static ULONGLONG s_retryAt;
#ifndef CANITY_GPU_NOW
#define CANITY_GPU_NOW() GetTickCount64()
#endif
static void GpuRoute(int route) {
    if(s_presentRoute==route)return;
    s_presentRoute=route;s_routeDirty=1;
    /* Status text is drawn before Present, so request the next idle draw. */
}

static int GpuRealAdapter(const DXGI_ADAPTER_DESC1 *d) {
    /* Reject unknown, software and remote drivers, including Basic Render/WARP. */
    return d && d->VendorId && !(d->Flags&(DXGI_ADAPTER_FLAG_SOFTWARE|DXGI_ADAPTER_FLAG_REMOTE))
           && !(d->VendorId==0x1414 && d->DeviceId==0x8c);
}
#ifndef CANITY_GPU_RUNTIME_DLL
#define CANITY_GPU_RUNTIME_DLL L"d3d11.dll"
#endif
/* Device/driver startup can take hundreds of milliseconds on hybrid laptops.
   A worker has NO HWND and owns a fresh, unpublished device/context. The
   window thread keeps drawing the same CPU framebuffer while initialization
   runs. Only that thread creates/resizes the swapchain and presents.
   Separate caller/worker references allow cancel/exit without a join, and
   the live guard bounds cold starts even if the player toggles modes rapidly. */
typedef struct {
    LONG refs, ready;
    const wchar_t *runtime;
    HRESULT hr;
    HMODULE dll;
    ID3D11Device *dev;
    ID3D11DeviceContext *ctx;
    IDXGIFactory *factory;
    DXGI_ADAPTER_DESC1 adapter;
    D3D_FEATURE_LEVEL level;
} GpuWarm;
static GpuWarm *s_warm;
static LONG s_warmLive;
static void GpuWarmRelease(GpuWarm *w) {
    if(!w||InterlockedDecrement(&w->refs))return;
    GPU_DROP(w->factory);GPU_DROP(w->ctx);GPU_DROP(w->dev);
    if(w->dll)FreeLibrary(w->dll);
    HeapFree(GetProcessHeap(),0,w);
}
static void GpuWarmCancel(void) {
    GpuWarm *w=s_warm;s_warm=NULL;GpuWarmRelease(w);
}
static DWORD WINAPI GpuWarmWorker(void *arg) {
    GpuWarm *w=(GpuWarm*)arg;
    IDXGIDevice1 *dx=NULL; IDXGIAdapter *ad=NULL; IDXGIAdapter1 *ad1=NULL;
    const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_1,D3D_FEATURE_LEVEL_10_0};
    union { FARPROC raw; PFN_D3D11_CREATE_DEVICE fn; } create;
    HRESULT hr=E_FAIL;
#ifdef CANITY_GPU_WARM_TEST_BEGIN
    CANITY_GPU_WARM_TEST_BEGIN();
#endif
    w->dll=LoadLibraryExW(w->runtime,NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!w->dll)goto out;
    create.raw=GetProcAddress(w->dll,"D3D11CreateDevice");
    if(!create.raw)goto out;
    hr=create.fn(NULL,D3D_DRIVER_TYPE_HARDWARE,NULL,D3D11_CREATE_DEVICE_BGRA_SUPPORT,
         levels,(UINT)(sizeof levels/sizeof levels[0]),D3D11_SDK_VERSION,&w->dev,&w->level,&w->ctx);
    if(FAILED(hr))goto out;
    hr=ID3D11Device_QueryInterface(w->dev,&gpu_iid_dxdev,(void**)&dx); if(FAILED(hr))goto out;
    hr=IDXGIDevice1_GetAdapter(dx,&ad); if(FAILED(hr))goto out;
    hr=IDXGIAdapter_QueryInterface(ad,&gpu_iid_ad1,(void**)&ad1); if(FAILED(hr))goto out;
    hr=IDXGIAdapter1_GetDesc1(ad1,&w->adapter); if(FAILED(hr))goto out;
    if(!GpuRealAdapter(&w->adapter)){hr=DXGI_ERROR_UNSUPPORTED;goto out;}
    hr=IDXGIAdapter_GetParent(ad,&gpu_iid_factory,(void**)&w->factory);
out:
    GPU_DROP(ad1);GPU_DROP(ad);GPU_DROP(dx);w->hr=hr;
    InterlockedExchange(&w->ready,1);
    GpuWarmRelease(w);InterlockedExchange(&s_warmLive,0);return 0;
}
static HRESULT GpuOpen(HWND hwnd,int cw,int ch) {
    IDXGIFactory *fac=NULL;HRESULT hr;
    if(!s_warm) {
        if(InterlockedCompareExchange(&s_warmLive,1,0)!=0)return S_FALSE;
        GpuWarm *w=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *w);
        if(!w){InterlockedExchange(&s_warmLive,0);return E_OUTOFMEMORY;}
        w->refs=2;w->runtime=CANITY_GPU_RUNTIME_DLL;
        HANDLE task=CreateThread(NULL,0,GpuWarmWorker,w,0,NULL);
        if(!task){
            hr=HRESULT_FROM_WIN32(GetLastError());GpuWarmRelease(w);GpuWarmRelease(w);
            InterlockedExchange(&s_warmLive,0);return hr;
        }
        CloseHandle(task);s_warm=w;return S_FALSE;
    }
    if(!InterlockedCompareExchange(&s_warm->ready,0,0))return S_FALSE;
    hr=s_warm->hr;
    if(FAILED(hr)){GpuWarmCancel();return hr;}
    fac=s_warm->factory;s_warm->factory=NULL;
    s_gpu.dll=s_warm->dll;s_warm->dll=NULL;
    s_gpu.dev=s_warm->dev;s_warm->dev=NULL;
    s_gpu.ctx=s_warm->ctx;s_warm->ctx=NULL;
    s_gpu.level=s_warm->level;s_gpu.adapter=s_warm->adapter;
    GpuWarmCancel();
    DXGI_SWAP_CHAIN_DESC sc={0};
    sc.BufferDesc.Width=(UINT)cw; sc.BufferDesc.Height=(UINT)ch;
    sc.BufferDesc.Format=DXGI_FORMAT_B8G8R8A8_UNORM; sc.SampleDesc.Count=1;
    sc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT; sc.BufferCount=1;
    sc.OutputWindow=hwnd; sc.Windowed=TRUE;
    /* Flip permanently invalidates GDI on this HWND, even after destruction.
       Use the interoperable blt model so device failures can fall back immediately. */
    sc.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
    hr=IDXGIFactory_CreateSwapChain(fac,(IUnknown*)s_gpu.dev,&sc,&s_gpu.chain);
    if(FAILED(hr))goto out;
    hr=IDXGIFactory_MakeWindowAssociation(fac,hwnd,DXGI_MWA_NO_ALT_ENTER|DXGI_MWA_NO_WINDOW_CHANGES);
    if(FAILED(hr))goto out;
    s_gpu.cw=cw; s_gpu.ch=ch;
out:
    GPU_DROP(fac);return hr;
}
static HRESULT GpuBack(int cw,int ch) {
    HRESULT hr;
    if(s_gpu.cw!=cw||s_gpu.ch!=ch) {
        ID3D11DeviceContext_OMSetRenderTargets(s_gpu.ctx,0,NULL,NULL);
        GPU_DROP(s_gpu.rtv); GPU_DROP(s_gpu.back);
        hr=IDXGISwapChain_ResizeBuffers(s_gpu.chain,1,(UINT)cw,(UINT)ch,DXGI_FORMAT_UNKNOWN,0);
        if(FAILED(hr))return hr;
        s_gpu.cw=cw; s_gpu.ch=ch;
    }
    if(!s_gpu.back) {
        hr=IDXGISwapChain_GetBuffer(s_gpu.chain,0,&gpu_iid_tex,(void**)&s_gpu.back);
        if(FAILED(hr))return hr;
    }
    return S_OK;
}
static HRESULT GpuScaleResources(int w,int h) {
    HRESULT hr;
    if(!s_gpu.vs) {
        hr=ID3D11Device_CreateVertexShader(s_gpu.dev,gpu_vs,sizeof gpu_vs,NULL,&s_gpu.vs);
        if(FAILED(hr))return hr;
        hr=ID3D11Device_CreatePixelShader(s_gpu.dev,gpu_ps,sizeof gpu_ps,NULL,&s_gpu.ps);
        if(FAILED(hr))return hr;
        D3D11_BUFFER_DESC cb={0};
        cb.ByteWidth=32;cb.Usage=D3D11_USAGE_DEFAULT;cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        hr=ID3D11Device_CreateBuffer(s_gpu.dev,&cb,NULL,&s_gpu.geometry);
        if(FAILED(hr))return hr;
    }
    if(!s_gpu.rtv) {
        hr=ID3D11Device_CreateRenderTargetView(s_gpu.dev,(ID3D11Resource*)s_gpu.back,NULL,&s_gpu.rtv);
        if(FAILED(hr))return hr;
    }
    if(w==s_gpu.sw&&h==s_gpu.sh)return S_OK;
    GPU_DROP(s_gpu.srv); GPU_DROP(s_gpu.tex);
    D3D11_TEXTURE2D_DESC td={0};
    td.Width=(UINT)w;td.Height=(UINT)h;td.MipLevels=td.ArraySize=td.SampleDesc.Count=1;
    td.Format=DXGI_FORMAT_B8G8R8A8_UNORM;td.Usage=D3D11_USAGE_DYNAMIC;td.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;td.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    hr=ID3D11Device_CreateTexture2D(s_gpu.dev,&td,NULL,&s_gpu.tex);
    if(FAILED(hr))return hr;
    hr=ID3D11Device_CreateShaderResourceView(s_gpu.dev,(ID3D11Resource*)s_gpu.tex,NULL,&s_gpu.srv);
    if(FAILED(hr))return hr;
    s_gpu.sw=w; s_gpu.sh=h;
    return S_OK;
}
static HRESULT GpuCompose(const PlatPresentRect *r,const unsigned int *src,int w,int h) {
    HRESULT hr=GpuBack(r->cw,r->ch);
    if(FAILED(hr))return hr;
    hr=GpuScaleResources(w,h);
    if(FAILED(hr))return hr;
    D3D11_MAPPED_SUBRESOURCE upload;
    hr=ID3D11DeviceContext_Map(s_gpu.ctx,(ID3D11Resource*)s_gpu.tex,0,D3D11_MAP_WRITE_DISCARD,0,&upload);
    if(FAILED(hr))return hr;
    size_t pitch=(size_t)w*sizeof(*src);
    if(upload.RowPitch==pitch)memcpy(upload.pData,src,pitch*h);
    else for(int y=0;y<h;y++)memcpy((char*)upload.pData+(size_t)y*upload.RowPitch,src+(size_t)y*w,pitch);
    ID3D11DeviceContext_Unmap(s_gpu.ctx,(ID3D11Resource*)s_gpu.tex,0);
    if(r->fullBleed && r->cw==w && r->ch==h) {
        ID3D11DeviceContext_CopyResource(s_gpu.ctx,(ID3D11Resource*)s_gpu.back,(ID3D11Resource*)s_gpu.tex);
        return S_OK;
    }
    D3D11_VIEWPORT vp={(float)r->dx,(float)r->dy,(float)r->dw,(float)r->dh,0,1};
    ID3D11DeviceContext_RSSetViewports(s_gpu.ctx,1,&vp);
    if(!r->fullBleed) {
        const float black[4]={0,0,0,1};
        ID3D11DeviceContext_ClearRenderTargetView(s_gpu.ctx,s_gpu.rtv,black);
    }
    ID3D11DeviceContext_OMSetRenderTargets(s_gpu.ctx,1,&s_gpu.rtv,NULL);
    ID3D11DeviceContext_IASetPrimitiveTopology(s_gpu.ctx,D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(s_gpu.ctx,s_gpu.vs,NULL,0);
    ID3D11DeviceContext_PSSetShader(s_gpu.ctx,s_gpu.ps,NULL,0);
    const UINT shape[8]={(UINT)r->dx,(UINT)r->dy,(UINT)w,(UINT)h,(UINT)r->dw,(UINT)r->dh,0,0};
    if(memcmp(shape,s_gpu.lastGeometry,sizeof shape)){
        ID3D11DeviceContext_UpdateSubresource(s_gpu.ctx,(ID3D11Resource*)s_gpu.geometry,0,NULL,shape,0,0);
        memcpy(s_gpu.lastGeometry,shape,sizeof shape);
    }
    ID3D11DeviceContext_PSSetConstantBuffers(s_gpu.ctx,0,1,&s_gpu.geometry);
    ID3D11DeviceContext_PSSetShaderResources(s_gpu.ctx,0,1,&s_gpu.srv);
    ID3D11DeviceContext_Draw(s_gpu.ctx,3,0);
    ID3D11ShaderResourceView *nil=NULL;
    ID3D11DeviceContext_PSSetShaderResources(s_gpu.ctx,0,1,&nil);
    ID3D11DeviceContext_OMSetRenderTargets(s_gpu.ctx,0,NULL,NULL);
    return S_OK;
}
static int GpuFailure(HRESULT hr) {
    char msg[112];
    snprintf(msg,sizeof msg,"CANITY GPU assist unavailable (0x%08lx); using CPU/GDI.\n",(unsigned long)(DWORD)hr);
    OutputDebugStringA(msg);
    GpuClose();s_gpuUnavailable=1;s_retryAt=0;
    /* Do not retry missing runtimes/unsupported hardware or driver bugs.
       DEVICE_REMOVED/RESET may be transient (sleep, adapter change, TDR).
       At most two automatic attempts per explicit selection, never per frame. */
    if((hr==DXGI_ERROR_DEVICE_REMOVED||hr==DXGI_ERROR_DEVICE_RESET)&&s_retryCount<2) {
        s_retryAt=CANITY_GPU_NOW()+(s_retryCount?4000:1000);
        ++s_retryCount;
    }
    GpuRoute(PRESENT_ROUTE_FALLBACK);return 0;
}
static int GpuFrame(HWND hwnd,const PlatPresentRect *r,const unsigned int *src,int sw,int sh) {
    HRESULT hr;
    if(s_presentMode!=PRESENT_GPU_COMBINE)return 0;
    /* Direct native DIB blits avoid the additional 14.7 MB CPU->GPU copy. */
    if(r->fullBleed&&r->cw==sw&&r->ch==sh){s_wantsGpu=0;GpuRoute(PRESENT_ROUTE_NATIVE);return 0;}
    s_wantsGpu=1;
    if(s_gpuUnavailable){
        if(!s_retryAt||CANITY_GPU_NOW()<s_retryAt){GpuRoute(PRESENT_ROUTE_FALLBACK);return 0;}
        s_gpuUnavailable=0;s_retryAt=0;
    }
    if(!s_gpu.chain) {
        hr=GpuOpen(hwnd,r->cw,r->ch);
        if(hr==S_FALSE){GpuRoute(PRESENT_ROUTE_PENDING);return 0;}
        if(FAILED(hr))return GpuFailure(hr);
        OutputDebugStringW(L"CANITY GPU assist (presentation only): ");
        OutputDebugStringW(s_gpu.adapter.Description);OutputDebugStringW(L"\n");
    }
    if(s_gpu.occluded) {
        hr=IDXGISwapChain_Present(s_gpu.chain,0,DXGI_PRESENT_TEST);
        if(hr==DXGI_STATUS_OCCLUDED)return 1;
        if(FAILED(hr))return GpuFailure(hr);
        s_gpu.occluded=0;
    }
    hr=GpuCompose(r,src,sw,sh);
    if(FAILED(hr))return GpuFailure(hr);
    /* Never request vblank or install a rate cap; OS/compositor limits still apply. */
    hr=s_gpu.lastPresent=IDXGISwapChain_Present(s_gpu.chain,0,0);
    if(FAILED(hr))return GpuFailure(hr);
    s_gpu.occluded=(hr==DXGI_STATUS_OCCLUDED);
    GpuRoute(PRESENT_ROUTE_D3D11);
    return 1;
}
static void GpuSelectMode(int mode) {
    if(mode==PRESENT_CPU_ONLY)PlatGpuWallShutdown();
    GpuClose();s_gpuUnavailable=0;s_retryAt=0;s_retryCount=0;s_wantsGpu=0;s_presentMode=mode;
    GpuRoute(mode==PRESENT_GPU_COMBINE?PRESENT_ROUTE_PENDING:PRESENT_ROUTE_CPU);
}
static int GpuPreferencePath(wchar_t *path, size_t cap) {
    wchar_t dir[MAX_PATH];
    DWORD n=GetEnvironmentVariableW(L"CANITY_DATA_DIR",dir,MAX_PATH);
    if(!n||n>=MAX_PATH)return 0;
    int k=swprintf(path,cap,L"%ls\\present-mode.cfg",dir);
    return k>0&&(size_t)k<cap;
}
void PlatPresentLoadPreference(void) {
    int next=PRESENT_GPU_COMBINE;
    wchar_t path[MAX_PATH];
    if(GpuPreferencePath(path,MAX_PATH)){
        HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
        if(f!=INVALID_HANDLE_VALUE){
            char buf[24];DWORD n=0;
            if(!ReadFile(f,buf,sizeof buf,&n,NULL)||n!=sizeof("gpu-combine\n")-1||memcmp(buf,"gpu-combine\n",n))
                next=PRESENT_CPU_ONLY;
            CloseHandle(f);
        }
    }
    const char *override=getenv("CANITY_DEPTH_MODE");
    if(override && !strcmp(override,"cpu"))next=PRESENT_CPU_ONLY;
    if(override && !strcmp(override,"combine"))next=PRESENT_GPU_COMBINE;
    GpuSelectMode(next);
}
int PlatPresentSetMode(int mode) {
    if(mode!=PRESENT_CPU_ONLY&&mode!=PRESENT_GPU_COMBINE)return 0;
    if(mode==s_presentMode)return 1;
    wchar_t path[MAX_PATH],tmp[MAX_PATH];
    if(!GpuPreferencePath(path,MAX_PATH))return 0;
    int n=swprintf(tmp,MAX_PATH,L"%ls.%lu.tmp",path,(unsigned long)GetCurrentProcessId());
    if(n<=0||n>=MAX_PATH)return 0;
    HANDLE f=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return 0;
    const char *token=mode==PRESENT_GPU_COMBINE?"gpu-combine\n":"cpu-only\n";
    DWORD len=(DWORD)strlen(token),out=0;
    int ok=WriteFile(f,token,len,&out,NULL)&&out==len&&FlushFileBuffers(f);
    if(!CloseHandle(f))ok=0;
    if(ok)ok=MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
    if(!ok){DeleteFileW(tmp);return 0;}
    GpuSelectMode(mode);return 1;
}
int PlatPresentMode(void){return s_presentMode;}
int PlatPresentRoute(void){return s_presentRoute;}
int PlatPresentNeedsFrame(void) {
    /* Settings/paused menus render on demand; no polling frame storm while
       the worker (or a cancelled predecessor) is preparing a device. */
    if(s_routeDirty){s_routeDirty=0;return 1;}
    if(!s_wantsGpu||s_presentMode!=PRESENT_GPU_COMBINE||s_gpu.chain)return 0;
    if(s_gpuUnavailable)return s_retryAt&&CANITY_GPU_NOW()>=s_retryAt;
    if(s_warm)return InterlockedCompareExchange(&s_warm->ready,0,0)!=0;
    return !InterlockedCompareExchange(&s_warmLive,0,0);
}
#undef GPU_DROP
