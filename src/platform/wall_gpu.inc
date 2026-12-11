/* Experimental wall compute, independent of the presenter and of player data.
 * CPU walls are complete before submission. Every eligible GPU word must
 * agree before any GPU pixel can enter the completed CPU frame. */
#include <stdarg.h>
#include "wall_combine_shader.inc"
#define WALL_RELEASE(p) do { if(p){(p)->lpVtbl->Release(p);(p)=NULL;} }while(0)
#ifndef CANITY_GPU_WALL_RUNTIME_DLL
#define CANITY_GPU_WALL_RUNTIME_DLL L"d3d11.dll"
#endif

enum { WALL_ATLAS_ARCH=21824, WALL_ATLAS_BUMP=136512, WALL_ATLAS_VERTICAL=152896,
       WALL_ATLAS_WORDS=152960, WALL_FINISH_US=2500 };
typedef struct WallWarm {
    LONG refs,ready;
    HRESULT result;
    HMODULE library;
    ID3D11Device *dev;
    ID3D11DeviceContext *ctx;
    ID3D11ComputeShader *shader;
    DXGI_ADAPTER_DESC1 adapter;
    D3D_FEATURE_LEVEL level;
} WallWarm;

static WallWarm *s_wallWarm;
static LONG s_wallWarmLive;
static struct {
    WallWarm *gpu;
    ID3D11Buffer *cols,*tex,*params;
    ID3D11ShaderResourceView *colsView,*texView;
    ID3D11Texture2D *color,*staging;
    ID3D11UnorderedAccessView *colorView;
    int width,height,coldFailure,retries,busy,pending;
    ULONGLONG retryAt;
    uint32_t atlasGeneration;
    int route,loggedFallback,logBusy;
    unsigned logFrames;
    const WallCombineColumn *columns;
    int left,right,ymin,ymax,logSkipped;
    int16_t starts[MAX_SCREEN+1],ends[MAX_SCREEN+1],nextStart[MAX_SCREEN],nextEnd[MAX_SCREEN];
    unsigned valid,words,arch,fog,blood,mips;
    LARGE_INTEGER started;
    double submitMs;
    uint32_t expected,actual;
    int badX,badY;
} s_wall;
static int s_wallEnabled=-1,s_wallLog=-1,s_wallTest=-1;

static int WallEnv(const wchar_t *name) {
    wchar_t s[4];
    DWORD n=GetEnvironmentVariableW(name,s,4);
    return n==1&&s[0]>=L'1'&&s[0]<=L'3'?(int)(s[0]-L'0'):0;
}
int PlatGpuWallPreviewEnabled(void) {
    if(s_wallEnabled<0)s_wallEnabled=WallEnv(L"CANITY_GPU_WALL_PREVIEW")==1;
    return s_wallEnabled;
}
int PlatGpuWallRoute(void) {
    if(!PlatGpuWallPreviewEnabled()||PlatPresentMode()!=PRESENT_GPU_COMBINE)return PLAT_GPU_WALL_OFF;
    return s_wall.route?s_wall.route:PLAT_GPU_WALL_PENDING;
}
static void WallLog(const char *fmt,...) {
    if(s_wallLog<0)s_wallLog=WallEnv(L"CANITY_GPU_WALL_TEST_LOG")==1;
    if(!s_wallLog)return;
    wchar_t dir[MAX_PATH],path[MAX_PATH];
    DWORD n=GetEnvironmentVariableW(L"CANITY_DATA_DIR",dir,MAX_PATH);
    if(!n||n>=MAX_PATH)return;
    int m=swprintf(path,MAX_PATH,L"%ls\\gpu-wall-preview.log",dir);
    if(m<=0||m>=MAX_PATH)return;
    HANDLE f=CreateFileW(path,FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(f==INVALID_HANDLE_VALUE)return;
    char line[640];va_list ap;va_start(ap,fmt);
    m=vsnprintf(line,sizeof line,fmt,ap);va_end(ap);
    if(m>0&&m<(int)sizeof line){DWORD used;WriteFile(f,line,(DWORD)m,&used,NULL);}
    CloseHandle(f);
}

static void WallWarmRelease(WallWarm *w) {
    if(!w||InterlockedDecrement(&w->refs))return;
    WALL_RELEASE(w->shader);WALL_RELEASE(w->ctx);WALL_RELEASE(w->dev);
    if(w->library)FreeLibrary(w->library);
    HeapFree(GetProcessHeap(),0,w);
}
static DWORD WINAPI WallWarmWorker(void *arg) {
    WallWarm *w=(WallWarm*)arg;
    IDXGIDevice1 *dx=NULL;IDXGIAdapter *adapter=NULL;IDXGIAdapter1 *a1=NULL;
    const D3D_FEATURE_LEVEL level=D3D_FEATURE_LEVEL_11_0;
    union { FARPROC raw;PFN_D3D11_CREATE_DEVICE fn; } open;
    HRESULT hr=DXGI_ERROR_UNSUPPORTED;
    (void)SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    w->library=LoadLibraryExW(CANITY_GPU_WALL_RUNTIME_DLL,NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!w->library)goto done;
    open.raw=GetProcAddress(w->library,"D3D11CreateDevice");
    if(!open.raw)goto done;
    hr=open.fn(NULL,D3D_DRIVER_TYPE_HARDWARE,NULL,0,&level,1,D3D11_SDK_VERSION,&w->dev,&w->level,&w->ctx);
    if(FAILED(hr))goto done;
    hr=ID3D11Device_QueryInterface(w->dev,&gpu_iid_dxdev,(void**)&dx);if(FAILED(hr))goto done;
    hr=IDXGIDevice1_GetAdapter(dx,&adapter);if(FAILED(hr))goto done;
    hr=IDXGIAdapter_QueryInterface(adapter,&gpu_iid_ad1,(void**)&a1);if(FAILED(hr))goto done;
    hr=IDXGIAdapter1_GetDesc1(a1,&w->adapter);if(FAILED(hr))goto done;
    if(!GpuRealAdapter(&w->adapter)){hr=DXGI_ERROR_UNSUPPORTED;goto done;}
    hr=ID3D11Device_CreateComputeShader(w->dev,wall_combine_cs,sizeof wall_combine_cs,NULL,&w->shader);
done:
    WALL_RELEASE(a1);WALL_RELEASE(adapter);WALL_RELEASE(dx);
    w->result=hr;InterlockedExchange(&w->ready,1);
    WallWarmRelease(w);InterlockedExchange(&s_wallWarmLive,0);return 0;
}
static void WallDropSurfaces(void) {
    s_wall.busy=s_wall.pending=0;
    WALL_RELEASE(s_wall.colorView);WALL_RELEASE(s_wall.color);WALL_RELEASE(s_wall.staging);
    s_wall.width=s_wall.height=0;
}
static void WallDropGpu(void) {
    WallWarm *start=s_wallWarm;s_wallWarm=NULL;WallWarmRelease(start);
    if(s_wall.gpu)ID3D11DeviceContext_ClearState(s_wall.gpu->ctx);
    WallDropSurfaces();
    WALL_RELEASE(s_wall.colsView);WALL_RELEASE(s_wall.cols);
    WALL_RELEASE(s_wall.texView);WALL_RELEASE(s_wall.tex);
    WALL_RELEASE(s_wall.params);
    WallWarmRelease(s_wall.gpu);s_wall.gpu=NULL;
    s_wall.atlasGeneration=0;s_wall.columns=NULL;
}
void PlatGpuWallShutdown(void) { WallDropGpu();memset(&s_wall,0,sizeof s_wall); }
static int WallFault(const char *reason,HRESULT hr,int permanent) {
    WallLog("fallback reason=%s hr=%08lx\n",reason,(unsigned long)(uint32_t)hr);
    WallDropGpu();s_wall.route=PLAT_GPU_WALL_FALLBACK;
    s_wall.retryAt=0;s_wall.coldFailure=permanent;
    if(!permanent) {
        if(s_wall.retries>=2)s_wall.coldFailure=1;
        else s_wall.retryAt=GetTickCount64()+(s_wall.retries++?4000u:1000u);
    }
    return 0;
}
static int WallHResult(const char *reason,HRESULT hr) {
    HRESULT removed=s_wall.gpu?ID3D11Device_GetDeviceRemovedReason(s_wall.gpu->dev):S_OK;
    if(FAILED(removed))hr=removed;
    return WallFault(reason,hr,hr!=DXGI_ERROR_DEVICE_REMOVED && hr!=DXGI_ERROR_DEVICE_RESET);
}
int PlatGpuWallWanted(void) {
    return PlatGpuWallPreviewEnabled()&&PlatPresentMode()==PRESENT_GPU_COMBINE&&
        !s_wall.coldFailure&&(!s_wall.retryAt||GetTickCount64()>=s_wall.retryAt);
}
static HRESULT WallOpen(void) {
    if(s_wall.gpu)return S_OK;
    if(!s_wallWarm) {
        if(InterlockedCompareExchange(&s_wallWarmLive,1,0)!=0)return S_FALSE;
        WallWarm *w=HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof *w);
        if(!w){InterlockedExchange(&s_wallWarmLive,0);return E_OUTOFMEMORY;}
        w->refs=2;
        HANDLE t=CreateThread(NULL,0,WallWarmWorker,w,0,NULL);
        if(!t){
            HRESULT hr=HRESULT_FROM_WIN32(GetLastError());
            WallWarmRelease(w);WallWarmRelease(w);InterlockedExchange(&s_wallWarmLive,0);return hr;
        }
        CloseHandle(t);s_wallWarm=w;s_wall.route=PLAT_GPU_WALL_PENDING;return S_FALSE;
    }
    if(!InterlockedCompareExchange(&s_wallWarm->ready,0,0))return S_FALSE;
    if(FAILED(s_wallWarm->result))return s_wallWarm->result;
    s_wall.gpu=s_wallWarm;s_wallWarm=NULL;
    char adapter[150];
    if(!WideCharToMultiByte(CP_UTF8,0,s_wall.gpu->adapter.Description,-1,adapter,sizeof adapter,NULL,NULL))
        strcpy(adapter,"unknown");
    WallLog("hardware vendor=%04x device=%04x level=%04x adapter=%s\n",
        (unsigned)s_wall.gpu->adapter.VendorId,(unsigned)s_wall.gpu->adapter.DeviceId,
        (unsigned)s_wall.gpu->level,adapter);
    return S_OK;
}
static HRESULT WallBuffer(UINT words,ID3D11Buffer **buffer,ID3D11ShaderResourceView **view,
                          D3D11_USAGE usage,UINT bind,const void *initial) {
    D3D11_BUFFER_DESC b={0};b.ByteWidth=words*4u;b.Usage=usage;b.BindFlags=bind;
    if(usage==D3D11_USAGE_DYNAMIC)b.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
    D3D11_SUBRESOURCE_DATA data={0};data.pSysMem=initial;
    HRESULT hr=ID3D11Device_CreateBuffer(s_wall.gpu->dev,&b,initial?&data:NULL,buffer);
    if(FAILED(hr)||!view)return hr;
    D3D11_SHADER_RESOURCE_VIEW_DESC d={0};
    d.Format=DXGI_FORMAT_R32_UINT;d.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;d.Buffer.NumElements=words;
    return ID3D11Device_CreateShaderResourceView(s_wall.gpu->dev,(ID3D11Resource*)*buffer,&d,view);
}
static HRESULT WallAtlas(const WallCombineAtlas *a) {
    if(!a||!a->generation||!a->bump||!a->vertical)return E_INVALIDARG;
    if(s_wall.atlasGeneration==a->generation)return S_OK;
    for(unsigned i=0;i<WALL_COMBINE_MIPS;++i)if(!a->mip[i])return E_INVALIDARG;
    for(unsigned i=0;i<WALL_COMBINE_ARCH;++i)if(!a->arch[i])return E_INVALIDARG;
    uint32_t *data=malloc(WALL_ATLAS_WORDS*sizeof *data);
    if(!data)return E_OUTOFMEMORY;
    unsigned i=0;
    for(unsigned level=0;level<WALL_COMBINE_MIPS;++level){
        unsigned n=128u>>level;n*=n;memcpy(data+i,a->mip[level],n*sizeof *data);i+=n;
    }
    if(i!=WALL_ATLAS_ARCH){free(data);return E_FAIL;}
    for(unsigned mat=0;mat<WALL_COMBINE_ARCH;++mat) {
        memcpy(data+i,a->arch[mat],16384u*sizeof *data);i+=16384u;
    }
    if(i!=WALL_ATLAS_BUMP){free(data);return E_FAIL;}
    for(unsigned j=0;j<16384u;++j)data[i++]=(uint32_t)(int32_t)a->bump[j];
    if(i!=WALL_ATLAS_VERTICAL){free(data);return E_FAIL;}
    memcpy(data+i,a->vertical,64u*sizeof *data);
    WALL_RELEASE(s_wall.texView);WALL_RELEASE(s_wall.tex);
    HRESULT hr=WallBuffer(WALL_ATLAS_WORDS,&s_wall.tex,&s_wall.texView,D3D11_USAGE_IMMUTABLE,
         D3D11_BIND_SHADER_RESOURCE,data);
    free(data);
    if(SUCCEEDED(hr))s_wall.atlasGeneration=a->generation;
    return hr;
}
static HRESULT WallResources(int w,int h) {
    HRESULT hr;
    if(!s_wall.cols){
        hr=WallBuffer(MAX_SCREEN*12u,&s_wall.cols,&s_wall.colsView,D3D11_USAGE_DYNAMIC,D3D11_BIND_SHADER_RESOURCE,NULL);
        if(FAILED(hr))return hr;
        hr=WallBuffer(4,&s_wall.params,NULL,D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER,NULL);
        if(FAILED(hr))return hr;
    }
    if(s_wall.width==w&&s_wall.height==h)return S_OK;
    WallDropSurfaces();
    D3D11_TEXTURE2D_DESC d={0};
    d.Width=(UINT)w;d.Height=(UINT)h;d.Format=DXGI_FORMAT_R32_UINT;
    d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;d.BindFlags=D3D11_BIND_UNORDERED_ACCESS;
    hr=ID3D11Device_CreateTexture2D(s_wall.gpu->dev,&d,NULL,&s_wall.color);
    if(FAILED(hr))return hr;
    hr=ID3D11Device_CreateUnorderedAccessView(s_wall.gpu->dev,(ID3D11Resource*)s_wall.color,NULL,&s_wall.colorView);
    if(FAILED(hr))return hr;
    d.BindFlags=0;d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    hr=ID3D11Device_CreateTexture2D(s_wall.gpu->dev,&d,NULL,&s_wall.staging);
    if(SUCCEEDED(hr)){s_wall.width=w;s_wall.height=h;}
    return hr;
}
static int WallCheck(const WallCombineColumn *columns,int w,int h) {
    if(!columns||w<1||w>MAX_SCREEN||h<1||h>MAX_SCREEN)return 0;
    s_wall.left=w;s_wall.right=0;s_wall.ymin=h;s_wall.ymax=0;
    memset(s_wall.starts,0xff,(size_t)(h+1)*sizeof *s_wall.starts);
    memset(s_wall.ends,0xff,(size_t)(h+1)*sizeof *s_wall.ends);
    s_wall.valid=s_wall.words=s_wall.arch=s_wall.fog=s_wall.blood=s_wall.mips=0;
    for(int x=0;x<w;++x) {
        const WallCombineColumn *c=columns+x;
        if(!c->flags)continue;
        if(!(c->flags&WALL_COMBINE_VALID)||(c->flags&~7u)||c->top>=c->end||c->end>h||
           c->texX>=128u||c->mip>=WALL_COMBINE_MIPS||c->k8>1023u||c->eventFog>255u||
           ((c->flags&WALL_COMBINE_ARCHITECTURE)?(!c->mat||c->mat>WALL_COMBINE_ARCH):c->mat!=0u))
            return 0;
        float start,step,depth;
        memcpy(&start,&c->texPosBits,4);memcpy(&step,&c->stepBits,4);memcpy(&depth,&c->depthBits,4);
        if(!isfinite(start)||!isfinite(step)||!isfinite(depth)||
           fabsf(start)>1048576.f||step<=0.f||step>128.f||depth<=0.f)return 0;
        if(x<s_wall.left)s_wall.left=x;
        s_wall.right=x+1;
        if(c->top<s_wall.ymin)s_wall.ymin=c->top;
        if(c->end>s_wall.ymax)s_wall.ymax=c->end;
        s_wall.nextStart[x]=s_wall.starts[c->top];s_wall.starts[c->top]=(int16_t)x;
        s_wall.nextEnd[x]=s_wall.ends[c->end];s_wall.ends[c->end]=(int16_t)x;
        ++s_wall.valid;s_wall.words+=c->end-c->top;
        s_wall.arch+=(c->flags&WALL_COMBINE_ARCHITECTURE)!=0;
        s_wall.fog+=c->eventFog!=0;s_wall.blood+=(c->flags&WALL_COMBINE_BLOOD)!=0;
        s_wall.mips|=1u<<c->mip;
    }
    return s_wall.valid!=0;
}
static double WallMs(LARGE_INTEGER begin) {
    LARGE_INTEGER now,f;QueryPerformanceCounter(&now);QueryPerformanceFrequency(&f);
    return f.QuadPart>0?1000.0*(now.QuadPart-begin.QuadPart)/f.QuadPart:0.0;
}
static void WallBusy(void) {
    s_wall.route=PLAT_GPU_WALL_FALLBACK;s_wall.pending=0;
    if(s_wall.logBusy<4){++s_wall.logBusy;WallLog("fallback reason=busy gpu_copy_pending=1\n");}
}
static HRESULT WallTryMap(D3D11_MAPPED_SUBRESOURCE *p) {
    return ID3D11DeviceContext_Map(s_wall.gpu->ctx,(ID3D11Resource*)s_wall.staging,0,
        D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,p);
}
int PlatGpuWallSubmit(const WallCombineColumn *cols,const WallCombineAtlas *atlas,int w,int h) {
    if(!PlatGpuWallWanted())return 0;
    if(s_wallTest<0)s_wallTest=WallEnv(L"CANITY_GPU_WALL_TEST_FAIL");
    if(s_wallTest==1)return WallFault("injected",E_FAIL,1);
    if(s_wallTest==3&&s_wall.logFrames){s_wallTest=0;return WallFault("injected-reset",DXGI_ERROR_DEVICE_RESET,0);}
    if(s_wall.pending)return 0;
    QueryPerformanceCounter(&s_wall.started);
    if(!WallCheck(cols,w,h)){
        s_wall.route=PLAT_GPU_WALL_FALLBACK;
        if(!s_wall.logSkipped){s_wall.logSkipped=1;WallLog("fallback reason=unsupported-or-empty-columns\n");}
        return 0;
    }
    HRESULT hr=WallOpen();
    if(hr==S_FALSE)return 0;
    if(FAILED(hr))return WallHResult("device-or-shader",hr);
    ID3D11DeviceContext *c=s_wall.gpu->ctx;
    D3D11_MAPPED_SUBRESOURCE mapped;
    if(s_wall.busy) {
        hr=WallTryMap(&mapped);
        if(hr==DXGI_ERROR_WAS_STILL_DRAWING){WallBusy();return 0;}
        if(FAILED(hr))return WallHResult("staging-not-ready",hr);
        ID3D11DeviceContext_Unmap(c,(ID3D11Resource*)s_wall.staging,0);s_wall.busy=0;
    }
    if(FAILED(hr=WallResources(w,h)))return WallHResult("surfaces",hr);
    if(FAILED(hr=WallAtlas(atlas)))return WallHResult("atlas",hr);
    hr=ID3D11DeviceContext_Map(c,(ID3D11Resource*)s_wall.cols,0,D3D11_MAP_WRITE_DISCARD,0,&mapped);
    if(FAILED(hr))return WallHResult("column-upload",hr);
    memcpy(mapped.pData,cols,(size_t)w*sizeof *cols);
    ID3D11DeviceContext_Unmap(c,(ID3D11Resource*)s_wall.cols,0);
    UINT params[4]={(UINT)s_wall.left,(UINT)s_wall.ymin,
       (UINT)(s_wall.right-s_wall.left),(UINT)(s_wall.ymax-s_wall.ymin)};
    ID3D11DeviceContext_UpdateSubresource(c,(ID3D11Resource*)s_wall.params,0,NULL,params,0,0);
    ID3D11ShaderResourceView *v[2]={s_wall.colsView,s_wall.texView},*none[2]={NULL,NULL};
    ID3D11UnorderedAccessView *unbound=NULL;
    ID3D11DeviceContext_CSSetConstantBuffers(c,0,1,&s_wall.params);
    ID3D11DeviceContext_CSSetShaderResources(c,0,2,v);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(c,0,1,&s_wall.colorView,NULL);
    ID3D11DeviceContext_CSSetShader(c,s_wall.gpu->shader,NULL,0);
    ID3D11DeviceContext_Dispatch(c,(params[2]+63u)/64u,1,1);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(c,0,1,&unbound,NULL);
    ID3D11DeviceContext_CSSetShaderResources(c,0,2,none);
    D3D11_BOX bounds={0,0,0,params[2],params[3],1};
    ID3D11DeviceContext_CopySubresourceRegion(c,(ID3D11Resource*)s_wall.staging,0,0,0,0,
        (ID3D11Resource*)s_wall.color,0,&bounds);
    ID3D11DeviceContext_Flush(c); /* Start work while native CPU planes render. */
    s_wall.busy=s_wall.pending=1;s_wall.columns=cols;s_wall.submitMs=WallMs(s_wall.started);
    return 1;
}
static int WallSpan(const unsigned *src,unsigned *dest,int y,int a,int b,int mode) {
    if(a>=b)return 1;
    size_t bytes=(size_t)(b-a)*sizeof *src;
    if(mode){memcpy(dest+a,src+(a-s_wall.left),bytes);return 1;}
    if(!memcmp(dest+a,src+(a-s_wall.left),bytes))return 1;
    int q=a;while(q<b&&dest[q]==src[q-s_wall.left])++q;
    s_wall.badX=q;s_wall.badY=y;s_wall.expected=dest[q];s_wall.actual=src[q-s_wall.left];
    return 0;
}
static int WallBlitSpans(const D3D11_MAPPED_SUBRESOURCE *m,unsigned *pix,int w,int copy) {
    uint64_t active[(MAX_SCREEN+63)/64]={0};
    int minBlock=s_wall.left>>6,maxBlock=(s_wall.right+63)>>6;
    /* Sweep the only O(width) top/bottom events. Densely connected wall
       spans compare/copy as contiguous native words instead of walking every
       pixel with a 48-byte strided descriptor. Uncovered pixels never read. */
    for(int y=s_wall.ymin;y<s_wall.ymax;++y){
        for(int x=s_wall.ends[y];x>=0;x=s_wall.nextEnd[x])active[x>>6]&=~(UINT64_C(1)<<(x&63));
        for(int x=s_wall.starts[y];x>=0;x=s_wall.nextStart[x])active[x>>6]|=UINT64_C(1)<<(x&63);
        unsigned *dest=pix+(size_t)y*w;
        const unsigned *src=(const unsigned*)((const char*)m->pData+(size_t)(y-s_wall.ymin)*m->RowPitch);
        int run=-1;
        for(int block=minBlock;block<maxBlock;++block){
            int base=block*64;uint64_t bits=active[block];
            if(bits==UINT64_MAX){if(run<0)run=base;continue;}
            if(run>=0){
                int end=__builtin_ctzll(~bits);
                if(!WallSpan(src,dest,y,run,base+end,copy))return 0;
                bits&=~((UINT64_C(1)<<end)-1);run=-1;
            }
            while(bits){
                int start=__builtin_ctzll(bits);
                uint64_t gap=~(bits|((UINT64_C(1)<<start)-1));
                if(!gap){run=base+start;break;}
                int end=__builtin_ctzll(gap);
                if(!WallSpan(src,dest,y,base+start,base+end,copy))return 0;
                bits&=~((UINT64_C(1)<<end)-1);
            }
        }
        if(run>=0&&!WallSpan(src,dest,y,run,64*maxBlock,copy))return 0;
    }
    return 1;
}
int PlatGpuWallFinish(const WallCombineColumn *cols,unsigned *cpu,int w,int h) {
    if(!s_wall.pending)return 0;
    s_wall.pending=0;
    if(!cpu||!PlatGpuWallWanted()||cols!=s_wall.columns||w!=s_wall.width||h!=s_wall.height){
        s_wall.route=PLAT_GPU_WALL_FALLBACK;return 0;
    }
    ID3D11DeviceContext *c=s_wall.gpu->ctx;
    D3D11_MAPPED_SUBRESOURCE map;HRESULT hr;
    LARGE_INTEGER start;QueryPerformanceCounter(&start);
    do {
        hr=WallTryMap(&map);
        if(hr!=DXGI_ERROR_WAS_STILL_DRAWING)break;
        if(WallMs(start)>WALL_FINISH_US/1000.0){WallBusy();return 0;}
        SwitchToThread();
    }while(1);
    if(FAILED(hr))return WallHResult("readback",hr);
    double readMs=WallMs(start);
    s_wall.busy=0;
    unsigned first;
    memcpy(&first,(const char*)map.pData+(size_t)(cols[s_wall.left].top-s_wall.ymin)*map.RowPitch,sizeof first);
    /* Do not adopt a single pixel until the full native wall comparison passes. */
    int ok=WallBlitSpans(&map,cpu,w,0);
    if(s_wallTest==2&&ok){
        int i=s_wall.left;
        s_wall.badX=i;s_wall.badY=cols[i].top;
        s_wall.expected=cpu[(size_t)cols[i].top*w+i];s_wall.actual=s_wall.expected^1u;ok=0;
    }
    if(ok)WallBlitSpans(&map,cpu,w,1);
    ID3D11DeviceContext_Unmap(c,(ID3D11Resource*)s_wall.staging,0);
    const double endMs=WallMs(start);
    if(!ok){
        WallLog("compare x=%d y=%d native=%08x gpu=%08x\n",s_wall.badX,s_wall.badY,s_wall.expected,s_wall.actual);
        return WallFault("mismatch",E_FAIL,1);
    }
    s_wall.route=PLAT_GPU_WALL_ACTIVE;
    if(s_wall.logFrames<16u||s_wall.logFrames%120==0u)
        WallLog("active %dx%d cols=%u committed_pixels=%u exact=1 arch=%u fog=%u blood=%u mips=%x upload_bytes=%u readback_bytes=%u sample=%08x submit_ms=%.3f wait_ms=%.3f compare_copy_ms=%.3f\n",
          w,h,s_wall.valid,s_wall.words,s_wall.arch,s_wall.fog,s_wall.blood,s_wall.mips,
          (unsigned)(w*sizeof *cols),(unsigned)((s_wall.right-s_wall.left)*(s_wall.ymax-s_wall.ymin)*4),
          first,s_wall.submitMs,readMs,endMs-readMs);
    ++s_wall.logFrames;return 1;
}
#undef WALL_RELEASE
