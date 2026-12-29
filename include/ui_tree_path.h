/* Local graph overlays: always follow the actual prerequisite chain. */
#ifndef CANITY_UI_TREE_PATH_H
#define CANITY_UI_TREE_PATH_H
#include "common.h"
#include "ui.h"
typedef int (*TreeQuery)(int);


/* Prefer the deepest terminal reachable within the selected family. A split
 * uses stable node IDs as the tiebreaker; picking either fork follows that fork.
 * Never label a terminal belonging to a different family or a hidden node. */
static inline int TreeRouteTip(int selected,int count,TreeQuery parent,TreeQuery family) {
    if(selected<0 || selected>=count)return -1;
    int result=selected,longest=0,group=family(selected);
    for(int i=0;i<count;++i) {
        int n=i,steps=0;
        while(n>=0 && n<count && n!=selected && family(n)==group && steps<count) {
            n=parent(n);++steps;
        }
        if(n==selected && steps>longest){result=i;longest=steps;}
    }
    return result;
}
static inline int TreeContains(RECT region,RECT r) {
    return r.right>r.left && r.bottom>r.top && r.left>=region.left && r.top>=region.top &&
           r.right<=region.right && r.bottom<=region.bottom;
}
static inline int TreeIntersects(RECT a,RECT b) {
    return b.right>b.left && b.bottom>b.top && a.left<b.right && a.right>b.left &&
           a.top<b.bottom && a.bottom>b.top;
}
/* Anchor the label on the real terminal. Try four sides without covering any
 * node. In a packed overview, or when panned offscreen, the pinned footer wins. */
static inline void TreeDrawTerminal(int tip,const char *name,RECT area,int count,const RECT* boxes,unsigned color) {
    if(tip<0 || renderW<=0 || renderH<=0 || !name || !*name)return;
    RECT t=boxes[tip]; if(!TreeContains(area,t))return;
    int baseW=(TextSmallLiteralWidth(name)*winW+renderW-1)/renderW;
    int baseH=((FONT_H+2)*winH+renderH-1)/renderH;
    int first=(t.bottom-t.top)>=2*baseH+6?2:1;
    for(int sz=first;sz>=1;--sz) {
        int width=baseW*sz+10,ht=baseH*sz+6;
        int cx=(t.left+t.right)/2,cy=(t.top+t.bottom)/2;
        int xs[]={cx-width/2,cx-width/2,t.right+4,t.left-width-4};
        int ys[]={t.top-ht-4,t.bottom+4,cy-ht/2,cy-ht/2};
        for(int k=0;k<4;++k){
            RECT r={xs[k],ys[k],xs[k]+width,ys[k]+ht};
            if(!TreeContains(area,r))continue;
            int freeSpace=1;
            for(int i=0;i<count && freeSpace;++i)if(TreeIntersects(r,boxes[i]))freeSpace=0;
            if(!freeSpace)continue;
            BlendRectWin(r.left,r.top,r.right,r.bottom,0x101920,1);
            BlendRectWin(r.left,r.top,r.left+2,r.bottom,color,1);
            UiFitSettingLine((RECT){r.left+5,r.top+3,r.right-5,r.bottom-3},name,color,0);
            return;
        }
    }
}
/* Show a full label opposite the pointer, without changing hit boxes. */
static inline void TreeHoverName(RECT area,RECT node,int id,const char *name) {
    if(!TreeContains(area,node) || !name || renderH<=0)return;
    int h=(FONT_H+3)*winH/renderH+8;
    int y=node.top+node.bottom>area.top+area.bottom?area.top:area.bottom-h;
    RECT box={area.left,y,area.right,y+h};
    if(!TreeContains(area,box) || TreeIntersects(box,node))return;
    char text[160];snprintf(text,sizeof text,"%02d  /  %s",id+1,name);
    BlendRectWin(box.left,y,box.right,y+h,0x101920,1);
    UiFitSettingLine(box,text,0xF2C36B,0);
}
#endif
