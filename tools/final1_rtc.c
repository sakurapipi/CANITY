#include <rtc/rtc.h>
#include <stdio.h>
int main(void){
    rtcConfiguration cfg={0};
    cfg.disableAutoNegotiation=1;
    for(int i=0;i<5;i++){
        int pc=rtcCreatePeerConnection(&cfg);
        if(pc<0)return 1;
        int dc=rtcCreateDataChannel(pc,"canity.local");
        if(dc<0 || rtcDeleteDataChannel(dc)<0 || rtcDeletePeerConnection(pc)<0)return 2;
    }
    rtcCleanup();
    puts("5 local peer/channel lifecycles OK");
    return 0;
}
