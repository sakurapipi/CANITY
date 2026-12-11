// Optional CANITY wall-raster probe. D3D11 hardware, no runtime shader compiler.
Buffer<uint> Columns : register(t0);
Buffer<uint> Atlas : register(t1);
RWBuffer<uint> Color : register(u0);
cbuffer Frame : register(b0) {
    uint left, count, shift, serial;
    uint4 sections[16]; // x origin, y origin, width, packed buffer start word
}

int s16(uint x) { return (int(x << 16)) >> 16; }
uint pack(uint3 c) { return (c.r << 16) | (c.g << 8) | c.b; }
uint3 unpack(uint p) { return (uint3(p>>16,p>>8,p)&255u); }
uint fog(uint color,uint tint,uint a) { return pack((unpack(color)*(256u-a)+unpack(tint)*a)>>8); }
uint shade(uint c,int f) { return pack((unpack(c)*(uint)f)>>8); }
uint mipOffset(uint i) {
    switch(i) { case 1:return 16384u; case 2:return 20480u; case 3:return 21504u;
      case 4:return 21760u; default:return 0u; }
}

[numthreads(64,1,1)]
void cs(uint3 id:SV_DispatchThreadID) {
    if(id.x>=count)return;
    if(id.x==0u)Color[0]=serial;
    uint x=id.x+left;
    uint4 region=sections[x>>shift];
    uint off=x*12u;
    uint flags=Columns[off+9]&65535u;
    if(!(flags&1u))return;
    uint span=Columns[off], begin=span&65535u, end=span>>16;
    uint ao=Columns[off+1];
    int aot=s16(ao), aob=s16(ao>>16);
    uint tm=Columns[off+2], tx=tm&65535u, mat=tm>>16;
    uint rk=Columns[off+3], mip=rk&65535u, k8=rk>>16;
    uint rg=Columns[off+4], bf=Columns[off+5], aFog=bf>>16;
    int3 add=int3(s16(rg),s16(rg>>16),s16(bf));
    precise float pos=asfloat(Columns[off+6]);
    precise float step=asfloat(Columns[off+7]);
    bool arch=(flags&2u)!=0u;
    uint extent=128u>>mip, base=mipOffset(mip);
    if(arch)base=21824u+(mat-1u)*16384u;
    int n=int(end-begin)+1;
    uint output=region.w+(begin-region.y)*region.z+(x-region.x);
    [loop] for(uint y=begin;y<end;++y) {
        uint ty=uint(int(pos))&127u;
        pos=pos+step; // Exact iterative native float additions, not start + n*step.
        uint vi=arch?ty/2u:((y-begin)*64u)/uint(n);
        uint ti=arch?((ty&~1u)*128u+(tx&~1u)):((ty>>mip)*extent+(tx>>mip));
        uint t=Atlas[base+ti], v=Atlas[152896u+vi];
        int bump=asint(Atlas[136512u+ty*128u+tx]);
        uint gain=uint(clamp(int((k8*v)>>8)+bump,0,1023));
        // The native implementation caps the bright end only. Preserve the
        // signed channel bits until the first blend or AO strips them.
        int3 chan=min(int3((unpack(t)*gain)>>8)+add,255);
        uint color=pack(asuint(chan));
        if(flags&4u)color=fog(color,0x3d2429u,40u);
        if(aFog)color=fog(color,0x27363fu,aFog);
        if(int(y)>=aob)color=shade(color,max(116,256-(int(y)-aob)*13));
        if(int(y)<aot)color=shade(color,max(140,256-(aot-int(y))*11));
        Color[output]=color;
        output+=region.z;
    }
}
