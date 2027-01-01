#include "music_pcm.h"
#include "network/net_protocol.h"
#include <stdio.h>
#include <math.h>
#include <assert.h>
#include <stdint.h>
#include <string.h>
int main(void){
    FILE *in=fopen("ArtSource/Characters/Mason.bin","rb");
    uint32_t h[4];
    assert(in && fread(h,4,4,in)==4 && !memcmp(h,"B17A",4));
    assert(h[1]==15 && h[2]==11 && h[3]>1000 && h[3]<20000);
    float zlo=100,zhi=-100;unsigned used=0;
    for(unsigned i=0;i<h[3];i++){
        unsigned bone=fgetc(in),mat=fgetc(in);
        float pos[9];
        assert(bone<h[1] && mat<h[2] && fread(pos,4,9,in)==9);
        used|=1u<<bone;
        for(int j=0;j<9;j++){
            assert(isfinite(pos[j]));
            if(j%3==2){zlo=fminf(zlo,pos[j]);zhi=fmaxf(zhi,pos[j]);}
        }
    }
    assert(fgetc(in)==EOF && used==32767 && zlo>=-0.001 && zlo<.02 && zhi>1.70f);
    fclose(in);
    printf("Mason: %u triangles %u bones %u materials z %.3f..%.3f\n",h[3],h[1],h[2],zlo,zhi);
    for(int i=0;i<6;i++){
        char path[48];snprintf(path,sizeof path,"embedded:%d.mp3",i);
        assert(MusicPcmLoad(i,path) && MusicPcmAvailable(i));
    }
    MusicPcmShutdown();
    puts("6 embedded audio streams decoded");
    NetCoopPingPacket inPing={0},out={0};uint8_t buf[80];
    inPing.x=1;inPing.y=1;
    size_t n=NetEncodeCoopPing(buf,sizeof buf,&inPing);
    assert(NetDecodeCoopPing(buf,n,&out));
    assert(!NetDecodeCoopPing(buf,n-1,&out));
    inPing.x=NAN;
    n=NetEncodeCoopPing(buf,sizeof buf,&inPing);
    assert(!NetDecodeCoopPing(buf,n,&out));
    puts("ping validation OK");
}
