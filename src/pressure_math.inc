/* Pure pressure curves shared by the runtime and the isolated accounting harness. */
float PressurePreview7(int band,int plan){
    static const float floor[4]={0,4,8,13};
    float stake=band<0?0:band<7?2.f*band:14.f+.50f*(band-7);
    return fminf(THREAT_MAX,fmaxf(stake,floor[(unsigned)plan<4?plan:0])+passive7());
}
float PressureProfit7(int principal){
    if(principal<=0)return 1.f;
    /* Every 1,500 G halves the remaining distance at the first breakpoint.
       Only extraction profit receives the premium, never the stake. */
    return 1.f+.65f*principal/(1500.f+principal);
}
float PressureHearing7(float p){return 1.f+.62f*fminf(1.f,fmaxf(0.f,p/THREAT_MAX));}
