#ifndef CANITY_UI_FIELD_STYLE_H
#define CANITY_UI_FIELD_STYLE_H
#include "common.h"
#include "ui.h"
#include "ui_theme.h"
#include "render.h"
#include "wall_combine.h"

/* Only a completed volume render is a Combine receipt. A requested but failed
   or pending device must never advertise the field display. Web stays classic. */
static inline int UiFieldRouteIsCombine(int route,int disposition) {
    return route==PLAT_GPU_WALL_ACTIVE && disposition==PLAT_GPU_WALL_DISP_VOLUME;
}
static inline int UiFieldCombine(void) {
#ifdef CANITY_WEB
    return 0;
#else
    return UiFieldRouteIsCombine(PlatGpuWallRoute(),PlatGpuWallDisposition());
#endif
}
/* Use the original four facility signatures. Only the surface treatment
   depends on the active renderer; a backend change never changes the tier. */
static inline unsigned UiFieldAccent(void){return UiThemeColor(0);}
static inline unsigned UiFieldInk(void){return UiThemeColor(1);}
static inline unsigned UiFieldBg(void){return UiThemeColor(2);}
static inline unsigned UiFieldEdge(void){return UiThemeColor(5);}
static inline unsigned UiFieldDim(void){
    unsigned hi=UiFieldInk(),lo=UiFieldEdge();
    return ((hi&0xFEFEFEu)>>1)+((lo&0xFEFEFEu)>>1);
}
#define UI_FIELD_BG (UiFieldBg())
#define UI_FIELD_EDGE (UiFieldEdge())
#define UI_FIELD_INK (UiFieldInk())
#define UI_FIELD_DIM (UiFieldDim())
#define UI_FIELD_ACCENT (UiFieldAccent())
/* Alarm/failed actions retain their meaning regardless of the player's tier. */
#define UI_FIELD_WARN UI_WARN
static inline void UiFieldPlate(int x0,int y0,int x1,int y1,int active) {
    if(x1<=x0 || y1<=y0)return;
    BlendRectWin(x0,y0,x1,y1,UI_FIELD_BG,active?.89f:.74f);
    FrameRectWin(x0,y0,x1,y1,UI_FIELD_EDGE,.75f,1);
    if(active)BlendRectWin(x0,y0,x0+1,y1,UI_FIELD_ACCENT,1);
}
#endif
