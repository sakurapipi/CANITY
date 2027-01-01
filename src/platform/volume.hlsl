// Single opaque pass, standard D3D clipping with a finite near plane.
cbuffer Camera : register(b0) {
    float4 eye,lens,tone,haze;
    float4 lights[4], smoke[4], torch;
};
struct Vertex { float3 p; float2 uv; uint rgb; uint mat; };
StructuredBuffer<Vertex> vertices : register(t0);
Texture2D<float4> atlas : register(t1);
SamplerState tiles : register(s0);
Texture2D<float> shadowMap : register(t2);
SamplerComparisonState shadowTest : register(s1);
float4 shadowClip(float3 c){
    // Torch is just below and to the right of the player eye.
    c.xy-=float2(.105,-.098);
    return float4(c.xy*.8,c.z-.043,c.z);
}
float4 shadow(uint id:SV_VertexID):SV_Position{
    Vertex v=vertices[id];
    if(v.mat==24||v.mat==25||v.mat==26)return float4(0,0,-1,1);
    float3 d=v.p-eye.xyz;
    float f=dot(d.xy,lens.xy);
    return shadowClip(float3(dot(d.xy,float2(-lens.y,lens.x)),d.z*lens.z-f*lens.w,f*lens.z+d.z*lens.w));
}
float visibility(float3 c,float ndl){
    float4 p=shadowClip(c);
    float2 uv=p.xy/max(.01,p.w)*float2(.5,-.5)+.5;
    if(c.z<.12||any(uv<.001)||any(uv>.999))return 1;
    float bias=.000011+(.000155+.00032*(1-ndl))/max(.125,p.w);
    float sum=0;
    [unroll]for(int i=-1;i<=1;i++)
    [unroll]for(int j=-1;j<=1;j++)
        sum+=shadowMap.SampleCmpLevelZero(shadowTest,uv+float2(i,j)*.00086,p.z/p.w-bias);
    return sum/9;
}
struct Out {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float3 world : TEXCOORD1;
    float3 camera : TEXCOORD2;
    nointerpolation float3 rgb : COLOR0;
    nointerpolation uint mat : TEXCOORD3;
};
Out vs(uint id:SV_VertexID) {
    Vertex a=vertices[id];
    float3 d=a.p-eye.xyz;
    float f=dot(d.xy,lens.xy);
    float3 c=float3(dot(d.xy,float2(-lens.y,lens.x)),d.z*lens.z-f*lens.w,f*lens.z+d.z*lens.w);
    bool hand=a.mat==24||a.mat==25;
    if(hand)c=a.p;
    Out o;
    o.pos=float4(c.x*tone.x,c.y*tone.y,(c.z-.018)*(hand?.032:1),c.z);
    o.world=a.p;
    o.camera=c;
    o.rgb=float3(a.rgb>>16,(a.rgb>>8)&255,a.rgb&255)/255;
    o.mat=a.mat;
    o.uv=a.uv;
    return o;
}
float hash(float3 p){
    p=frac(p*.1031);
    p+=dot(p,p.yzx+33.33);
    return frac((p.x+p.y)*p.z);
}
float fleck(float3 p){
    float3 u=floor(p),s=frac(p);
    s=s*s*(3-2*s);
    return lerp(lerp(lerp(hash(u),hash(u+float3(1,0,0)),s.x),
                lerp(hash(u+float3(0,1,0)),hash(u+float3(1,1,0)),s.x),s.y),
                lerp(lerp(hash(u+float3(0,0,1)),hash(u+float3(1,0,1)),s.x),
                lerp(hash(u+float3(0,1,1)),hash(u+float3(1,1,1)),s.x),s.y),s.z);
}
float4 ps(Out i):SV_Target {
    float3 n=normalize(cross(ddy(i.world),ddx(i.world)));
    float3 color=i.rgb;
    float3 q=i.camera;
    float r=max(.001,length(q));
    float3 D=i.world-eye.xyz;
    bool hand=i.mat==24||i.mat==25;
    float diffuse=saturate(abs(dot(n,normalize(hand?q:D))));
    float3 key=float3(.41,-.34,.84);
    float rim=1-diffuse;
    float3 surfacePoint=i.world;
    if(i.mat<21)surfacePoint.xy+=torch.zw;
    float noise=hash(floor(surfacePoint*160));
    if(i.mat<21){
        float2 tc=(frac(i.uv)*127+0.5)/128;
        tc.y=(i.mat+tc.y)/21;
        color*=atlas.SampleLevel(tiles,tc,0).rgb;
        float edge=min(frac(i.uv.y),1-frac(i.uv.y));
        if(i.mat%3==0)color*=.56+.44*smoothstep(0,.135,edge);
        else color*=.86+.14*smoothstep(0,.025,edge);
    }
    float grime=0,detail=0,grain;
    [branch] if(i.mat==28){
        // Station steel has a planar, cabin-anchored finish. Keep the broad
        // roll marks plus a faint tapered brush, without evaluating four
        // separate 3D lattice-noise fields over the same opaque panel.
        float broad=2*abs(frac(i.uv.y*1.5+.075*i.uv.x)-.5);
        float brush=2*abs(frac(i.uv.y*6+.13*i.uv.x)-.5);
        grain=.965+.065*broad+.018*(brush-.5)*(1-smoothstep(1.5,4.5,r));
        color*=.93+.10*broad;
    }else{
        grime=fleck(surfacePoint*float3(6,6,4));
        detail=fleck(surfacePoint*float3(35,35,9));
        grain=.90+noise*.15;
        if(i.mat<21){
            float damp=saturate(.8-i.world.z*1.9+grime*.56);
            float stain=smoothstep(.51,.81,grime*.72+.28*detail);
            color*=lerp(float3(1,.99,.98),float3(.84,.88,.86),saturate(.55*stain+damp*.35));
            if(i.mat%3==0)color*=.78+.34*detail;
        }else color*=.60+grime*.30+detail*.28;
        if(i.mat==27)color*=float3(.73,.68,.63)*(.47+grime*.49+detail*.41);
    }
    if(i.mat==26)discard;
    if(hand){
        float3 lit=color*(i.mat==25?1.30:(.44+.38*diffuse+.43*abs(dot(n,key)))*(tone.z>0?.95:.42))*grain;
        return float4(lit,1);
    }
    float cone=smoothstep(.63+torch.y,.99,q.z/r);
    float visible=i.mat==28?1:visibility(q,diffuse);
    float br=r*(torch.x>0?torch.x:1);
    float beam=tone.z*(.095+cone*1.64)*(.08+.92*visible)/(1+.135*br+.060*br*br);
    float shafts=.012*cone*visible*tone.z;
    float3 light=(.058+.075*exp(-r*.52)+beam*(.25+.91*diffuse))*float3(1,.97,.91);
    light+=float3(.11,.18,.24)*(.29+rim*rim)*exp(-.18*r);
    float fog=1-exp(-r*haze.w);
    [unroll] for(int k=0;k<4;k++){
        float3 lamp=lights[k].xyz;
        bool cabinOnly=lamp.z < -100;
        if(cabinOnly)lamp.z=-lamp.z-100;
        float3 l=lamp-i.world;
        if(!cabinOnly||i.mat==28)light+=float3(1,.47,.21)*lights[k].w/(.24+dot(l,l));
        float opacity=0;
        if(smoke[k].w>0){
            if(smoke[k].z<0){
                // Negative z packs the new RC horizontal radius; legacy z
                // remains a height. CPU and GPU use the same edge/height fade.
                float sr=-smoke[k].z;
                float2 s=smoke[k].xy-eye.xy;
                float t=saturate(dot(s,D.xy)/max(.0001,dot(D.xy,D.xy)));
                float edge=saturate((sr-length(s-D.xy*t))/min(.35,sr));
                float height=max(0,eye.z+D.z*t);
                opacity=smoke[k].w*edge*(1-.55*saturate(height/1.6));
            }else{
                float3 s=smoke[k].xyz-eye.xyz;
                float3 off=s-D*saturate(dot(s,D)/(r*r));
                opacity=saturate(smoke[k].w*(1-dot(off,off)*.24));
            }
        }
        fog=lerp(fog,1,opacity);
    }
    // The shadow pass sees the cut from an offset torch, not the eye.
    // Station steel receives the fixed cabin wash, never a false jamb silhouette.
    if(i.mat==28)light=max(light,float3(.44,.4,.36));
    float3 result=color*light*grain;
    if(i.mat==22) result=color*(1.32+grain*.15);
    if(i.mat==23)result+=float3(.035,.13,.18)*(.25+rim*rim*beam);
    // Dry stone, wood and tissue do not inherit the machine room's enamel response.
    float roughSpec=1;
    if(i.mat<21&&i.mat%3==1){
        uint family=i.mat/3;
        roughSpec=(family==5?1:family==4?.72:family==1?.48:family==3?.40:.12);
    }
    if(i.mat!=26&&i.mat!=22)result+=roughSpec*beam*(.025+.065*pow(diffuse,16))*float3(.8,.9,1);
    if(i.mat==27)result+=float3(.16,.17,.21)*rim*rim*.65;
    result=lerp(result,haze.rgb,fog)+shafts;
    if(i.mat==22)result*=.94+.06*sin(eye.w*2.2);
    // The retained boiler family alone has permanent oil/water patches.
    // The exact flooded-cell tint is authored upstream by EventWetCell.
    bool flooded=all(abs(i.rgb-float3(113,169,174)/255)<.003);
    if(i.mat<21&&i.mat%3==1&&(i.mat/3==5||flooded)){
        float wet=smoothstep(.57,.78,grime+.08*detail);
        result+=wet*beam*rim*float3(.12,.15,.17);
    }
    return float4(pow(saturate(result),tone.www),1);
}
