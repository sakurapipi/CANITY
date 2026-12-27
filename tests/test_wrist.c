#include "wrist_target.h"
#include <assert.h>
#include <stdio.h>

int main(void){
    Container boxes[3]={{0}};
    boxes[0]=(Container){.active=1,.locked=1,.x=14.91f,.y=14.82f};
    boxes[1]=(Container){.active=1,.locked=1,.x=5.99f,.y=10.5f};
    boxes[2]=(Container){.active=1,.x=10.4f,.y=11.5f};
    /* Corner of the square is included. The fifth tile is excluded
       even when its centre happens to be closer. */
    assert(WristChestTarget(boxes,3,1,10.01f,10.01f)==0);
    assert(WristChestTarget(boxes,3,1,9.99f,10.01f)==1);
    assert(WristChestTarget(boxes,3,1,10.01f,10.01f)==0);
    assert(WristChestTarget(boxes,3,1,10.01f,9.99f)==2);
    assert(WristChestTarget(boxes,3,1,9.99f,10.01f)==1);
    boxes[1].locked=0;
    assert(WristChestTarget(boxes,3,1,9.99f,10.01f)==2);
    boxes[2].searched=1;
    assert(WristChestTarget(boxes,3,1,9.99f,10.01f)==-1);
    boxes[0].mimicHost=1;
    assert(WristChestTarget(boxes,3,1,10.01f,10.01f)==-1);
    boxes[0].mimicHost=0;
    assert(WristChestTarget(boxes,3,1,19.0f,14.01f)==-1);
    assert(WristChestTarget(boxes,3,1,18.99f,14.01f)==0);
    boxes[0].locked=0;
    assert(WristChestTarget(boxes,3,1,18.99f,14.01f)==-1);
    assert(WristChestTarget(boxes,3,2,18.99f,14.01f)==0);
    assert(WristChestTarget(boxes,0,2,18.99f,14.01f)==-1);
    puts("Wrist meter: 13 range, priority, transition and reset checks passed");
    return 0;
}
