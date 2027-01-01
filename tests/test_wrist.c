#include "wrist_target.h"
#include <assert.h>
#include <stdio.h>

int main(void){
    Container boxes[3]={{0}};
    boxes[0]=(Container){.active=1,.locked=1,.x=15.91f,.y=15.82f};
    boxes[1]=(Container){.active=1,.locked=1,.x=4.99f,.y=10.5f};
    boxes[2]=(Container){.active=1,.x=10.4f,.y=11.5f};
    /* Corner of the square is included. The sixth tile is excluded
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
    assert(WristChestTarget(boxes,3,1,21.0f,15.01f)==-1);
    assert(WristChestTarget(boxes,3,1,20.99f,15.01f)==0);
    boxes[0].locked=0;
    assert(WristChestTarget(boxes,3,1,20.99f,15.01f)==-1);
    assert(WristChestTarget(boxes,3,2,20.99f,15.01f)==0);
    assert(WristChestTarget(boxes,0,2,20.99f,15.01f)==-1);
    boxes[0]=(Container){.active=1,.locked=1,.x=10.5f,.y=11.5f};
    boxes[1]=(Container){.active=1,.locked=1,.x=14.5f,.y=14.5f};
    boxes[2]=(Container){.active=1,.x=12.5f,.y=11.5f};
#define PICK(t) WristSelect(boxes,3,2,10.5f,10.5f,1,1,0,t,91)
    assert(PICK(0)==1); /* ordinary lock beats a nearby vault */
    boxes[1].locked=0;
    assert(PICK(1)==1 && PICK(1.59f)==1);
    assert(PICK(1.61f)==2);
    boxes[2].searched=1;
    assert(PICK(2)==0);
    boxes[0].searched=1;
    assert(PICK(3)==1); /* unlocked but not searched */
    boxes[1].searched=1;
    assert(PICK(4)==-1);
#undef PICK
    WristNeedleState a={0},b={0};
    assert(WristNeedleResponse(&a,0,0,8,1,1)==0);
    assert(WristNeedleResponse(&b,0,0,8,1.30f,1)==0);
    float base=WristNeedleResponse(&a,.66f,.04f,8,1,1);
    float fast=WristNeedleResponse(&b,.66f,.04f,8,1.30f,1);
    assert(fast>base && fast<.66f);
    for(int i=2;i<=60;i++){
        base=WristNeedleResponse(&a,.66f,i*.04f,8,1,1);
        fast=WristNeedleResponse(&b,.66f,i*.04f,8,1.30f,1);
    }
    assert(fabsf(base-.66f)<.001f && fabsf(fast-.66f)<.001f);
    puts("Wrist meter: range, priority, transition, reset and calibrated response checks passed");
    return 0;
}
