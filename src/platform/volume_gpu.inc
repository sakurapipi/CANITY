/* Geometry pass shares the hardware adapter and loss handling with Combine.
 * No window handles or save data here. Read back only after the complete pass
 * so software HUD, accessibility postprocessing and captures see one frame. */
#include "volume.h"
#include "volume_vs.inc"
#include "volume_ps.inc"
#include "volume_shadow.inc"
static struct {
    ID3D11VertexShader *vs,*shadow;
    ID3D11Texture2D *torch;
    ID3D11DepthStencilView *writeShadow;
    ID3D11ShaderResourceView *readShadow;
    ID3D11SamplerState *compare;
    ID3D11PixelShader *ps;
    ID3D11Buffer *vb,*cb;
    ID3D11Texture2D *tiles,*color,*depth,*read;
    ID3D11ShaderResourceView *geometry,*atlas;
    ID3D11RenderTargetView *rt;
    ID3D11DepthStencilView *ds;
    ID3D11RasterizerState *rs;
    ID3D11BlendState *rgbOnly;
    ID3D11SamplerState *sampler;
    int capacity,w,h;
    uint32_t generation;
} vol;
static void VolumeTargetsFree(void){
    WALL_RELEASE(vol.rt);WALL_RELEASE(vol.ds);WALL_RELEASE(vol.read);
    WALL_RELEASE(vol.color);WALL_RELEASE(vol.depth);
    vol.w=vol.h=0;
}
static void VolumeRelease(void){
    VolumeTargetsFree();
    WALL_RELEASE(vol.rgbOnly);
    WALL_RELEASE(vol.compare);WALL_RELEASE(vol.writeShadow);WALL_RELEASE(vol.readShadow);
    WALL_RELEASE(vol.torch);WALL_RELEASE(vol.shadow);
    WALL_RELEASE(vol.atlas);WALL_RELEASE(vol.geometry);
    WALL_RELEASE(vol.tiles);WALL_RELEASE(vol.vb);WALL_RELEASE(vol.cb);
    WALL_RELEASE(vol.vs);WALL_RELEASE(vol.ps);WALL_RELEASE(vol.rs);WALL_RELEASE(vol.sampler);
    memset(&vol,0,sizeof vol);
}
#define VTRY(expr) do {HRESULT res_=(expr);if(FAILED(res_))return WallHResult(#expr,res_);}while(0)
int PlatVolumeDraw(const VolVertex *v,int count,const VolView *view,const unsigned *atlas,
                   uint32_t gen,unsigned *dst,int w,int h){
    if(!PlatGpuWallWanted()||count<3||w<=0||h<=0||w>MAX_SCREEN||h>MAX_SCREEN)return 0;
    HRESULT opened=WallOpen();
    if(opened==S_FALSE)return 0;
    if(FAILED(opened))return WallHResult("3D adapter",opened);
    ID3D11Device *d=s_wall.gpu->dev;
    ID3D11DeviceContext *c=s_wall.gpu->ctx;
    if(!vol.vs){
        VTRY(ID3D11Device_CreateVertexShader(d,volume_vs,sizeof volume_vs,NULL,&vol.vs));
        VTRY(ID3D11Device_CreatePixelShader(d,volume_ps,sizeof volume_ps,NULL,&vol.ps));
        D3D11_BUFFER_DESC b={0};b.ByteWidth=sizeof *view;b.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        VTRY(ID3D11Device_CreateBuffer(d,&b,NULL,&vol.cb));
        D3D11_RASTERIZER_DESC raster={0};
        raster.CullMode=D3D11_CULL_NONE;raster.FillMode=D3D11_FILL_SOLID;raster.DepthClipEnable=TRUE;
        VTRY(ID3D11Device_CreateRasterizerState(d,&raster,&vol.rs));
        /* Keep the cleared alpha byte zero even with older prebuilt shaders.
           Readback then has the CPU framebuffer's exact 0x00RRGGBB format. */
        D3D11_BLEND_DESC blend={0};
        D3D11_RENDER_TARGET_BLEND_DESC *rt=&blend.RenderTarget[0];
        rt->SrcBlend=rt->SrcBlendAlpha=D3D11_BLEND_ONE;
        rt->DestBlend=rt->DestBlendAlpha=D3D11_BLEND_ZERO;
        rt->BlendOp=rt->BlendOpAlpha=D3D11_BLEND_OP_ADD;
        rt->RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_RED|D3D11_COLOR_WRITE_ENABLE_GREEN|D3D11_COLOR_WRITE_ENABLE_BLUE;
        VTRY(ID3D11Device_CreateBlendState(d,&blend,&vol.rgbOnly));
        D3D11_SAMPLER_DESC s={0};
        s.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;s.MaxAnisotropy=1;
        s.AddressU=s.AddressV=s.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
        s.ComparisonFunc=D3D11_COMPARISON_NEVER;
        VTRY(ID3D11Device_CreateSamplerState(d,&s,&vol.sampler));
        D3D11_TEXTURE2D_DESC t={0};
        t.Width=TEX_WIDTH;t.Height=TEX_HEIGHT*THEME_COUNT*3;t.MipLevels=t.ArraySize=t.SampleDesc.Count=1;
        t.Format=DXGI_FORMAT_B8G8R8A8_UNORM;t.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        VTRY(ID3D11Device_CreateTexture2D(d,&t,NULL,&vol.tiles));
        VTRY(ID3D11Device_CreateShaderResourceView(d,(ID3D11Resource*)vol.tiles,NULL,&vol.atlas));
        VTRY(ID3D11Device_CreateVertexShader(d,volume_shadow,sizeof volume_shadow,NULL,&vol.shadow));
        t.Width=t.Height=1536;t.Format=DXGI_FORMAT_R32_TYPELESS;
        t.BindFlags=D3D11_BIND_DEPTH_STENCIL|D3D11_BIND_SHADER_RESOURCE;
        VTRY(ID3D11Device_CreateTexture2D(d,&t,NULL,&vol.torch));
        D3D11_DEPTH_STENCIL_VIEW_DESC depth={0};
        depth.Format=DXGI_FORMAT_D32_FLOAT;depth.ViewDimension=D3D11_DSV_DIMENSION_TEXTURE2D;
        VTRY(ID3D11Device_CreateDepthStencilView(d,(ID3D11Resource*)vol.torch,&depth,&vol.writeShadow));
        D3D11_SHADER_RESOURCE_VIEW_DESC read={0};
        read.Format=DXGI_FORMAT_R32_FLOAT;read.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2D;read.Texture2D.MipLevels=1;
        VTRY(ID3D11Device_CreateShaderResourceView(d,(ID3D11Resource*)vol.torch,&read,&vol.readShadow));
        s.Filter=D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;s.ComparisonFunc=D3D11_COMPARISON_LESS_EQUAL;
        VTRY(ID3D11Device_CreateSamplerState(d,&s,&vol.compare));
        WallLog("3D geometry pipeline ready\n");
    }
    if(vol.generation!=gen||!gen){
        ID3D11DeviceContext_UpdateSubresource(c,(ID3D11Resource*)vol.tiles,0,NULL,atlas,4*TEX_WIDTH,0);
        vol.generation=gen;
    }
    if(count>vol.capacity){
        WALL_RELEASE(vol.geometry);WALL_RELEASE(vol.vb);
        vol.capacity=(count+16383)&~16383;
        D3D11_BUFFER_DESC b={0};
        b.ByteWidth=vol.capacity*sizeof *v;b.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        b.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;b.StructureByteStride=sizeof *v;
        VTRY(ID3D11Device_CreateBuffer(d,&b,NULL,&vol.vb));
        D3D11_SHADER_RESOURCE_VIEW_DESC sd={0};
        sd.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;sd.Buffer.NumElements=vol.capacity;
        VTRY(ID3D11Device_CreateShaderResourceView(d,(ID3D11Resource*)vol.vb,&sd,&vol.geometry));
    }
    if(w!=vol.w||h!=vol.h){
        VolumeTargetsFree();
        D3D11_TEXTURE2D_DESC t={0};
        t.Width=w;t.Height=h;t.MipLevels=t.ArraySize=t.SampleDesc.Count=1;
        t.Format=DXGI_FORMAT_B8G8R8A8_UNORM;t.BindFlags=D3D11_BIND_RENDER_TARGET;
        VTRY(ID3D11Device_CreateTexture2D(d,&t,NULL,&vol.color));
        VTRY(ID3D11Device_CreateRenderTargetView(d,(ID3D11Resource*)vol.color,NULL,&vol.rt));
        t.Usage=D3D11_USAGE_STAGING;t.BindFlags=0;t.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        VTRY(ID3D11Device_CreateTexture2D(d,&t,NULL,&vol.read));
        t.Usage=D3D11_USAGE_DEFAULT;t.BindFlags=D3D11_BIND_DEPTH_STENCIL;t.CPUAccessFlags=0;
        t.Format=DXGI_FORMAT_D32_FLOAT;
        VTRY(ID3D11Device_CreateTexture2D(d,&t,NULL,&vol.depth));
        VTRY(ID3D11Device_CreateDepthStencilView(d,(ID3D11Resource*)vol.depth,NULL,&vol.ds));
        vol.w=w;vol.h=h;
    }
    D3D11_BOX box={0,0,0,(UINT)(count*sizeof *v),1,1};
    ID3D11DeviceContext_UpdateSubresource(c,(ID3D11Resource*)vol.vb,0,&box,v,0,0);
    ID3D11DeviceContext_UpdateSubresource(c,(ID3D11Resource*)vol.cb,0,NULL,view,0,0);
    D3D11_VIEWPORT port={0,0,(float)w,(float)h,0,1};
    ID3D11DeviceContext_RSSetViewports(c,1,&port);
    ID3D11DeviceContext_RSSetState(c,vol.rs);
    const FLOAT bg[]={view->haze[0],view->haze[1],view->haze[2],0};
    ID3D11DeviceContext_ClearRenderTargetView(c,vol.rt,bg);
    ID3D11DeviceContext_ClearDepthStencilView(c,vol.ds,D3D11_CLEAR_DEPTH,1,0);
    D3D11_VIEWPORT torchPort={0,0,1536,1536,0,1};
    ID3D11ShaderResourceView *empty=NULL;
    ID3D11DeviceContext_PSSetShaderResources(c,2,1,&empty);
    ID3D11DeviceContext_ClearDepthStencilView(c,vol.writeShadow,D3D11_CLEAR_DEPTH,1,0);
    if(view->tone[2]>0){
        ID3D11DeviceContext_RSSetViewports(c,1,&torchPort);
        ID3D11DeviceContext_OMSetRenderTargets(c,0,NULL,vol.writeShadow);
        ID3D11DeviceContext_IASetPrimitiveTopology(c,D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ID3D11DeviceContext_VSSetShader(c,vol.shadow,NULL,0);
        ID3D11DeviceContext_PSSetShader(c,NULL,NULL,0);
        ID3D11DeviceContext_VSSetConstantBuffers(c,0,1,&vol.cb);
        ID3D11DeviceContext_VSSetShaderResources(c,0,1,&vol.geometry);
        ID3D11DeviceContext_Draw(c,count,0);
        ID3D11DeviceContext_RSSetViewports(c,1,&port);
    }
    ID3D11DeviceContext_OMSetRenderTargets(c,1,&vol.rt,vol.ds);
    ID3D11DeviceContext_OMSetBlendState(c,vol.rgbOnly,NULL,0xffffffffu);
    ID3D11DeviceContext_PSSetShaderResources(c,2,1,&vol.readShadow);
    ID3D11DeviceContext_PSSetSamplers(c,1,1,&vol.compare);
    ID3D11DeviceContext_IASetPrimitiveTopology(c,D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(c,vol.vs,NULL,0);
    ID3D11DeviceContext_PSSetShader(c,vol.ps,NULL,0);
    ID3D11DeviceContext_VSSetConstantBuffers(c,0,1,&vol.cb);
    ID3D11DeviceContext_PSSetConstantBuffers(c,0,1,&vol.cb);
    ID3D11DeviceContext_VSSetShaderResources(c,0,1,&vol.geometry);
    ID3D11DeviceContext_PSSetShaderResources(c,1,1,&vol.atlas);
    ID3D11DeviceContext_PSSetSamplers(c,0,1,&vol.sampler);
    ID3D11DeviceContext_Draw(c,count,0);
    ID3D11DeviceContext_OMSetBlendState(c,NULL,NULL,0xffffffffu);
    ID3D11DeviceContext_OMSetRenderTargets(c,0,NULL,NULL);
    ID3D11DeviceContext_CopyResource(c,(ID3D11Resource*)vol.read,(ID3D11Resource*)vol.color);
    D3D11_MAPPED_SUBRESOURCE m={0};
    double beforeMap=PlatNow();
    VTRY(ID3D11DeviceContext_Map(c,(ID3D11Resource*)vol.read,0,D3D11_MAP_READ,0,&m));
    double beforeCopy=PlatNow();
    volumeCost.mapWaitMs=(beforeCopy-beforeMap)*1000.;
    if(!m.pData || m.RowPitch<(UINT)w*sizeof *dst){
        ID3D11DeviceContext_Unmap(c,(ID3D11Resource*)vol.read,0);
        return WallHResult("3D readback pitch",E_FAIL);
    }
    VolumeCopyMapped(dst,m.pData,m.RowPitch,w,h);
    volumeCost.readbackMs=(PlatNow()-beforeCopy)*1000.;
    ID3D11DeviceContext_Unmap(c,(ID3D11Resource*)vol.read,0);
    s_wall.route=PLAT_GPU_WALL_ACTIVE;s_wall.disposition=PLAT_GPU_WALL_DISP_VOLUME;
    return 1;
}
#undef VTRY
