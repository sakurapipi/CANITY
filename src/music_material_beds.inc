/* Original material field recordings made of oscillators, filtered noise and
   short modal responses. Indices are PHYSICAL material, not room/hatch order.
   Called from startup/cache fill only; the render thread only reads samples. */
enum { MATERIAL_BEDS = 7 };
static float materialPCM[MATERIAL_BEDS][2][MUSIC_MOOD_FRAMES];
static unsigned materialReady;
typedef struct {float at,len,hz,level,pan; int sound;} PlaceSound;
enum {DROP,IRON,BOARD,ICE,VENT,PIPE,WET};
#define S(a,d,f,g,p,k) {a,d,f,g,p,k}
static const PlaceSound materialEvents[7][6]={
 /* Stone: sparse seepage, a loose slab and long staggered mine reflections. */
 {S(.76,.60,491,.19,-.80,DROP),S(2.84,.67,347,.14,.35,DROP),S(4.63,1.52,64,.15,.73,BOARD),S(9.29,.51,784,.14,-.66,DROP),S(9.54,.68,528,.10,-.43,DROP),S(13.18,1.12,104,.17,.49,PIPE)},
 /* Steel: a bolt drops twice, heavy tumbler, resonating safe door. */
 {S(.44,1.35,186,.12,.58,IRON),S(3.16,.62,631,.17,-.62,IRON),S(3.37,.53,836,.10,-.43,IRON),S(7.88,1.78,73,.21,-.22,PIPE),S(10.11,1.1,343,.10,.76,IRON),S(14.04,.86,93,.15,.2,IRON)},
 /* Dark wood: beams bend audibly before dry short splinters. */
 {S(.89,1.20,241,.15,-.71,BOARD),S(2.43,.28,442,.13,-.4,BOARD),S(5.75,1.84,118,.18,.63,BOARD),S(9.68,.25,383,.11,.32,BOARD),S(12.25,1.44,176,.19,-.52,BOARD),S(14.37,.27,417,.11,-.22,BOARD)},
 /* Ward: failing ventilator, glass IV drips and a lonely trolley wheel. */
 {S(.62,1.30,267,.14,.32,VENT),S(3.10,.46,1078,.14,-.76,DROP),S(5.48,1.77,427,.115,.76,BOARD),S(9.12,.47,943,.12,-.54,DROP),S(11.94,1.54,228,.15,.42,VENT),S(14.68,.42,823,.1,-.61,DROP)},
 /* Frost: spalling crystalline hairline fracture, then drifting cold air. */
 {S(.35,.91,1187,.12,-.65,ICE),S(2.94,.88,763,.16,.45,ICE),S(3.15,.73,1376,.10,.73,ICE),S(7.85,1.91,568,.14,-.45,VENT),S(10.45,1.12,891,.16,.68,ICE),S(13.77,.98,1140,.12,-.28,ICE)},
 /* Boiler: long valve exhale, hollow double hammer, last pipe flex. */
 {S(.21,1.02,76,.18,.55,PIPE),S(2.27,2.02,226,.17,-.56,VENT),S(6.58,.90,117,.17,.68,PIPE),S(6.95,1.18,82,.13,.56,PIPE),S(10.82,1.61,184,.13,-.53,IRON),S(13.08,1.32,102,.16,-.46,PIPE)},
 /* Flesh: paired wet contractions, intake, distended membrane settling. */
 {S(.34,.62,66,.21,-.45,WET),S(.73,.75,83,.12,-.26,WET),S(3.92,1.27,94,.17,.59,WET),S(8.33,1.7,162,.15,-.53,VENT),S(10.51,.76,74,.20,.5,WET),S(13.69,1.12,116,.14,-.66,WET)}
};
#undef S
static void materialOneShot(float* l,float* r,const PlaceSound* e,unsigned *rng){
    const float tau=TAU;
    int start=(int)(e->at*MUSIC_MOOD_RATE),n=(int)(e->len*MUSIC_MOOD_RATE);
    float slow=0,fast=0;
    for(int i=0;i<n && start+i<MUSIC_MOOD_FRAMES;i++){
        float t=(float)i/MUSIC_MOOD_RATE,u=t/e->len,ph=tau*e->hz*t;
        *rng=*rng*1664525u+1013904223u;
        float white=(float)(*rng>>8)/8388608.f-1;
        slow+=.013f*(white-slow);fast+=.22f*(white-fast);
        float v=0,env=expf(-3.9f*u)*fminf(1,t/.012f)*fminf(1,(e->len-t)/.055f);
        switch(e->sound){
        case DROP:v=sinf(ph+7.f*(1-expf(-25*t)))+.23f*sinf(ph*2.52f);break;
        case IRON:v=.61f*sinf(ph)+.31f*sinf(ph*1.419f)+.19f*sinf(ph*3.271f);break;
        case BOARD:{float bend=ph*(1+.023f*u)+.87f*sinf(43*t);
            v=(sinf(bend)+.27f*sinf(2.35f*bend)+.55f*fast)*(.12f+.88f*powf(.5f+.5f*sinf(38*t+4*sinf(5*t)),3));
            env=fminf(1,u*6)*fminf(1,(1-u)*3);break;}
        case ICE:v=.56f*sinf(ph*(1+.043f*u))+.32f*sinf(ph*1.819f)+.14f*(white-fast)*expf(-45*t);break;
        case VENT:v=(fast-slow)*1.63f+.19f*sinf(ph+2.1f*sinf(9*t));env=sinf(3.14159265f*u)*(.75f+.25f*sinf(13*t));break;
        case PIPE:v=.73f*sinf(ph+1.4f*(1-expf(-28*t)))+.29f*sinf(ph*2.72f)+fast*.30f;break;
        default:v=.81f*sinf(ph*(1-.22f*u)+1.3f*sinf(12*t))+.56f*slow+.23f*sinf(ph*2.03f);env*=fminf(1,t/.065f);break;
        }
        v*=e->level*env;
        l[start+i]+=v*(1-.62f*e->pan);r[start+i]+=v*(1+.62f*e->pan);
    }
}
static void makeMaterial(int m){
    if(materialReady&(1u<<m))return;
    float *l=materialPCM[m][0],*r=materialPCM[m][1];
    static const float idle[7]={83.f,59.8f,48.f,99.7f,139.f,49.6f,54.f};
    static const float noiseRate[7]={.019f,.038f,.012f,.060f,.032f,.027f,.008f};
    static const int delayMS[7][2]={{123,227},{37,109},{19,42},{46,77},{88,174},{59,143},{13,32}};
    unsigned rng=0x8deec911u^(113873u*(m+1));
    float wl=0,wr=0;
    for(int i=0;i<MUSIC_MOOD_FRAMES;i++){
        float t=(float)i/MUSIC_MOOD_RATE,p=TAU*idle[m]*t;
        rng=rng*1664525u+1013904223u;
        float n=(float)(rng>>8)/8388608.f-1;wl+=(n-wl)*noiseRate[m];
        rng=rng*1664525u+1013904223u;
        n=(float)(rng>>8)/8388608.f-1;wr+=(n-wr)*noiseRate[m];
        float air=.072f,body=.028f*(.72f+.28f*sinf(t*.82f));float source;
        switch(m){
        case 0:source=sinf(p)*(.55f+.45f*sinf(t*.53f));break;
        case 1:source=sinf(p)+.37f*sinf(p*2.993f);break;
        case 2:source=sinf(p+.9f*sinf(t*1.3f))*(.5f+.4f*sinf(t*.74f));break;
        case 3:source=.64f*sinf(p)+.35f*sinf(p*2)*(.5f+.5f*sinf(t*6.2f));break;
        case 4:source=.33f*sinf(p+.51f*sinf(t*2.2f));air=.17f;break;
        case 5:source=(sinf(p)+.4f*sinf(p*3))*(.66f+.34f*sinf(t*9.6f));air=.12f;break;
        default:source=sinf(p+.6f*sinf(t*2.0f))*(.24f+.76f*powf(.5f+.5f*sinf(t*3.2f),4));break;
        }
        l[i]=body*source+air*wl;r[i]=body*source+air*wr;
    }
    for(int j=0;j<6;j++)materialOneShot(l,r,&materialEvents[m][j],&rng);
    int dl=delayMS[m][0]*MUSIC_MOOD_RATE/1000,dr=delayMS[m][1]*MUSIC_MOOD_RATE/1000;
    for(int i=dr;i<MUSIC_MOOD_FRAMES;i++){
        l[i]+=.21f*r[i-dl]+.086f*l[i-dr];r[i]+=.24f*l[i-dr]+.092f*r[i-dl];
    }
    for(int i=0;i<MUSIC_MOOD_FRAMES;i++){
        float f=fminf(1,fminf((float)i,MUSIC_MOOD_FRAMES-1.f-i)/(.07f*MUSIC_MOOD_RATE));
        l[i]*=f;r[i]*=f;
    }
    materialReady|=1u<<m;
}

