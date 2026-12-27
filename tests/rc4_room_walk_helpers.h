/* Shared offscreen production input/renderer helpers for the RC4 walks. */
#include "game.h"
#include "protocol.h"
#include "config_256.h"
#include "room_theme.h"
#include "hatch.h"
#include "map_rooms.h"
#include "environment_256.h"
#include "world_api.h"
#include "player_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "state.h"
#include "render.h"
#include "sprites.h"
#include "ui.h"
#include "ui_field_style.h"
#include "present_api.h"
#include "plat.h"
#include "lang.h"
#include "core_rng.h"
#include "interaction.h"
#include "save.h"
#include <stdio.h>
#include <stdlib.h>
void __wrap_PlatShowCursor(int yes){(void)yes;}
void __wrap_PlatSetCapture(int yes){(void)yes;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int __wrap_PlatFocused(void){return 1;}
static void capture(const char *name){
    Render3D(); DrawHUD();
    FILE *p=fopen(name,"wb");if(!p){exit(7);}
    fprintf(p,"P6\n%d %d\n255\n",renderW,renderH);for(int i=0;i<renderW*renderH;i++){unsigned c=pixels[i];fputc(c>>16&255,p);fputc(c>>8&255,p);fputc(c&255,p);}fclose(p);
}
static int aim(float x,float y,int kind,int ix){
    for(int ring=1;ring<=4;ring++)for(int k=0;k<16;k++){
        float a=(float)(k*3.14159265/8),d=.32f*ring; float px=x+cosf(a)*d,py=y+sinf(a)*d;
        if(Blocked(px,py)||!HasLOS(px,py,x,y))continue;
        posX=px;posY=py;dirX=-cosf(a);dirY=-sinf(a);planeX=-dirY*.66f;planeY=dirX*.66f;
        InteractionRefreshTargets();if(hoverKind==kind&&hoverIndex==ix)return 1;
    }
    return 0;
}
