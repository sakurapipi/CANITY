/* Stable species rigs, baked once per tier change. Progression is driven by
 * wear of each creature's source materials, never by moving its joints. */
#include "common.h"
#include "sprite_bake.h"

typedef struct {
    int side, walk;
    float x;
    unsigned seam;
} ModelLook;
static ModelLook Look(int pose) {
    return (ModelLook){pose >= 2, pose == 1 || pose == 3,
                       128 + (pose == 1 || pose == 3 ? 2 : 0),0x889C9C};
}
static void Pin(float x, float y, float radius) {
    cvEllipse(x, y, radius + 1, radius + 1, 0x182128, 1);
    cvEllipse(x - .6f, y - .6f, radius, radius, 0xB6B7A4, 1);
    cvLine(x - radius * .55f, y, x + radius * .55f, y, 1, 0x424C4F, 1);
}
static void Link(float x, float y, float xx, float yy, float width) {
    cvLine(x, y, xx, yy, width + 2, 0x111B22, 1);
    cvLine(x, y, xx, yy, width, 0x687675, 1);
    cvLine(x - 1, y, xx - 1, yy, width * .24f, 0xB6B8A4, .9f);
    Pin(x, y, width * .48f);
    Pin(xx, yy, width * .48f);
}
static void Armor(float x, float y, float w, float h, unsigned seam) {
    float outer[] = {x - w, y + 3, x - w + 3, y,     x + w - 3, y,
                     x + w, y + 3, x + w - 2, y + h, x - w + 2, y + h};
    cvPolyGrad(outer, 6, 0x777E76, 0x28343C, 1);
    /* Press-formed breastplates have a rolled leading face, a deeper return on
     * the right and a broad caustic. Small pins/individual fingers stay quiet. */
    if (w >= 11 && h >= 24) {
        float crown[] = {x-w+4,y+4, x-2,y+2, x+3,y+h*.43f,
                         x-1,y+h-5, x-w+5,y+h-7};
        float cheek[] = {x-2,y+2, x+w-5,y+4, x+w-3,y+h*.50f,
                         x+w-6,y+h-5, x-1,y+h-5, x+3,y+h*.43f};
        cvPolyGrad(crown,5,0xADB2A1,0x4C605E,1);
        cvPolyGrad(cheek,6,0x697672,0x293940,1);
        cvLine(x-2,y+3,x+3,y+h*.43f,1.3f,0xDDD2AE,.78f);
        cvLine(x+3,y+h*.43f,x-1,y+h-5,1,0x8A9A8D,.83f);
    }
    cvLine(x - w + 2, y + 2, x + w - 2, y + 2, 1.4f, 0xC7C1A8, 1);
    cvLine(x - w + 2, y + 4, x - w + 2, y + h - 2, 1, 0xB5B59F, .8f);
    cvLine(x + w - 2, y + 4, x + w - 2, y + h - 2, 2, 0x1D2C32, 1);
    for (int n = 0; n < 4; n++) {
        float xx = x - w + 4 + (w * 2 - 8) * (n + 1) / 5;
        cvLine(xx, y + 5, xx - 1, y + h - 5, .7f, 0xC5C3A4, .17f);
    }
    Pin(x - w + 4, y + 5, 1.3f);
    Pin(x + w - 4, y + h - 5, 1.3f);
    cvLine(x - w + 4, y + h - 3, x + w - 4, y + h - 3, 1, seam, .6f);
}
static void Tear(float x, float y, float width, float length, int index) {
    float points[] = {x - width,       y,
                      x + width,       y + 2,
                      x + width * .6f, y + length * .47f,
                      x + width * .9f, y + length * .76f,
                      x + 1,           y + length - 6,
                      x - width * .2f, y + length,
                      x - width * .6f, y + length * .58f};
    cvPolyGrad(points, 7, index % 2 ? 0x535C58 : 0x686756, 0x18232B, 1);
    cvLine(x - width, y, x - width * .6f, y + length * .58f, 1, 0x9A9C83, .75f);
    cvLine(x + 1, y + length - 6, x + 3, y + length + 2, .8f, 0x7E8C7C, .6f);
}
static void Tape(float x, float y, float w, int red) {
    float p[] = {x - w, y + 1, x + w, y - 2, x + w - 1, y + 10, x - w + 2, y + 13};
    cvPolyGrad(p, 4, red ? 0x77504A : 0x6F9390, red ? 0x473834 : 0x374F53, 1);
    cvLine(x - w + 3, y + 3, x + w - 3, y + 1, .8f, 0xC6BA9B, .45f);
}
static void ChestCage(float x, float top, float bottom, float width, ModelLook m) {
    Link(x, top, x, bottom, 3.5f);
    for (int n = 0; n < 6; n++) {
        float y = top + 5 + n * (bottom - top - 13) / 6, ww = width * (1 - n * .055f);
        cvLine(x - ww, y + 4, x, y, 3.6f, 0x6B7469, 1);
        cvLine(x, y, x + ww, y + 4, 3.6f, 0x6B7469, 1);
        cvLine(x - ww, y + 2, x, y - 1, .8f, 0xC6BE9B, .85f);
    }
    Armor(x, top, width + 2, (bottom - top) * .93f, m.seam);
    for (int n = 0; n < 4; n++)
        cvLine(x - width + 4, top + 9 + n * 10, x + width - 4, top + 6 + n * 10, 1, 0x9A9D88,.8f);
    Tape(x - width * .5f, top + 18, 7, 0);
    Tape(x + width * .45f, bottom - 14, 8, 1);
}
static void BlindHead(float x, float y, float r) {
    cvEllipse(x, y, r + 1, r * 1.42f, 0x101A22, 1);
    cvEllipse(x - 1, y - 2, r, r * 1.37f, 0x6F7A74, 1);
    cvEllipse(x - 3, y - 6, r * .63f, r * .75f, 0x99A08F, .55f);
    cvLine(x, y - r * 1.25f, x + 2, y - 2, 1, 0x303D40, .9f);
    for (int s = -1; s <= 1; s += 2) {
        float xx = x + s * r * .43f;
        cvLine(xx - 2, y - 4, xx + 2, y, 1.2f, 0xD2C6A3, 1);
        cvLine(xx - 2, y, xx + 2, y - 4, 1.2f, 0xD2C6A3, 1);
    }
    cvEllipse(x, y + r * .78f, r * .78f, r * .69f, 0x060F16, 1);
    for (int n = -2; n <= 2; n++) {
        float xx = x + n * r * .25f;
        cvLine(xx, y + r * .24f, xx + .5f, y + r * .56f, 1.7f, 0xC7BC94, 1);
        cvLine(xx, y + r * 1.14f, xx - .5f, y + r * .94f, 1.5f, 0x9A9278, 1);
    }
}
static void Hands(float x, float y, int side) {
    Armor(x, y, 3.5f, 8, 0x73877E);
    for (int finger = 0; finger < 3; finger++) {
        float xx = x - 3 + finger * 3;
        cvLine(xx,y+7,xx+side*2,y+15,1.5f,0x9A9F88,1);
    }
}
static void Hunter(int kind, int pose) {
    ModelLook m = Look(pose);
    int squat = kind == 11, tall = kind == 12;
    float head = squat ? 112 : tall ? 24 : 51, neck = squat ? 136 : tall ? 95 : 83;
    float hip = squat ? 203 : tall ? 158 : 177, width = squat ? 36 : tall ? 10 : 27;
    BlindHead(m.x + (m.side ? 3 : 0), head, squat ? 19 : tall ? 10 : 15);
    Link(m.x, head + 20, m.x, neck, 4);
    if (tall)
        for (int n = 0; n < 4; n++)
            cvLine(m.x - 5, head + 24 + n * 7, m.x + 5, head + 24 + n * 7, 1, 0xA6A58D, 1);
    ChestCage(m.x, neck, hip - 9, width, m);
    Armor(m.x, hip - 6, squat ? 23 : tall ? 8 : 15, 11, m.seam);
    for (int side = -1; side <= 1; side += 2) {
        float d = m.walk ? side * 4 : 0, sx = m.x + side * (m.side ? width * .7f : width);
        float elbow = squat ? neck + 34 : neck + 39, hand = squat ? 223 : hip + 12;
        Link(sx, neck + 8, sx + side * 8, elbow, squat ? 6 : 4.5f);
        Link(sx + side * 8, elbow, sx + side * 7, hand - 6, 4);
        Armor(sx + side * 2, neck - 3, squat ? 11 : 8, 17, m.seam);
        Hands(sx + side * 7, hand - 7, side);
        float leg = m.x + side * (squat ? 19 : tall ? 6 : 11), knee = squat ? 224 : tall ? 205 : 214;
        Link(leg, hip + 5, leg + d, knee, squat ? 7 : 5);
        Link(leg + d, knee, leg - d * .4f, 244, 4.5f);
        Armor(leg + d, knee + 3, squat ? 7 : 5, 19, m.seam);
        cvLine(leg - d * .4f - 4, 248, leg - d * .4f + 6, 248, 4, 0x777D71, 1);
    }
}
static void LampEye(float x, float y, float radius) {
    cvEllipse(x, y, radius + 2, radius + 2, 0x303D43, 1);
    cvEllipse(x, y, radius + 1, radius + 1, 0xC5B99B, 1);
    cvEllipse(x, y, radius, radius, 0xF3D5A1, 1);
    cvEllipse(x - .7f, y - .7f, radius * .58f, radius * .58f, 0xFFF8DD, 1);
}
static void LightCreature(int pose) {
    ModelLook m = Look(pose);
    for (int s = -1; s <= 1; s += 2) {
        float leg = m.x + s * 10, d = m.walk ? s * 4 : 0;
        Link(leg, 163, leg + d, 207, 4);
        Link(leg + d, 207, leg - d * .5f, 246, 3);
        Armor(leg + d, 210, 4.5f, 30, m.seam);
        cvLine(leg - 4, 249, leg + 4, 249, 3, 0xA3A68D, 1);
        Link(m.x + s * 17, 88, m.x + s * 28, 134, 4);
        Link(m.x + s * 28, 134, m.x + s * 23, 183, 3);
        Hands(m.x + s * 23, 181, s);
        Armor(m.x + s * 18, 85, 7, 21, m.seam);
    }
    ChestCage(m.x, 91, 158, 15, m);
    Link(m.x, 65, m.x, 88, 3);
    cvEllipse(m.x, 47, 14, 21, 0x29383F, 1);
    cvEllipse(m.x - 1, 44, 12, 18, 0x84918A, 1);
    LampEye(m.x - 6, 44, 4);
    LampEye(m.x + 6, 44, 4);
    Link(m.x, 54, m.x, 73, 2);
}
static void Spider(int pose) {
    ModelLook m = Look(pose);
    for (int side = -1; side <= 1; side += 2)
        for (int n = 0; n < 4; n++) {
            float x = m.x + side * (19 + n * 3), y = 150 + n * 10;
            float knee = m.x + side * (47 + n * 12), ky = 128 + n * 17;
            Link(x, y, knee, ky, 4.5f);
            Link(knee, ky, m.x + side * (86 - n * 7), 231 + n * 4, 3.2f);
            Armor(knee, ky - 4, 4.5f, 12, m.seam);
        }
    cvEllipse(m.x, 156, 35, 28, 0x27353C, 1);
    cvEllipse(m.x - 2, 150, 32, 24, 0x7B8276, 1);
    /* Convex, overlapping chitin scutes: wide at the belly, taper at the
     * ends. The existing contact points, five eyes and leg count do not move. */
    static const float shellW[] = {13,25,28,21};
    for (int n=0;n<4;n++) {
        float yy=131+n*10.5f, w=shellW[n], x=m.x-2;
        float plate[]={x-w,yy+4, x-w*.47f,yy-2, x+2,yy-3,
                       x+w*.76f,yy, x+w,yy+5, x+w*.58f,yy+10,
                       x,yy+12, x-w*.72f,yy+10};
        float shade[]={x+2,yy-3, x+w*.76f,yy, x+w,yy+5,
                       x+w*.58f,yy+10, x,yy+12, x+w*.16f,yy+4};
        cvPolyGrad(plate,8,0xA5AE94,0x53665F,1);
        cvPolyGrad(shade,6,0x747F70,0x2D4144,1);
        cvLine(x-w*.90f,yy+4,x-w*.47f,yy-1,1.2f,0xC7C7A5,.85f);
        cvLine(x-w*.63f,yy+9,x,yy+11,1.2f,0x293A3D,1);
    }
    /* Articulated face remains separate from this plated abdomen. */
    cvEllipse(m.x, 185, 20, 13, 0x737F76, 1);
    for (int n = 0; n < 5; n++)
        cvEllipse(m.x - 12 + n * 6, 183 - (n % 2) * 4, 1.8f, 1.8f, 0xD17661, 1);
    for (int s = -1; s <= 1; s += 2) {
        Link(m.x + s * 8, 194, m.x + s * 15, 209, 2);
        cvLine(m.x + s * 15, 209, m.x + s * 22, 203, 2, 0xBBB695, 1);
    }
}
static void Collector(int pose) {
    ModelLook m = Look(pose);
    float x = m.x + 19;
    for (int side = -1; side <= 1; side += 2) {
        float d = m.walk ? side * 4 : 0;
        Link(x + side * 11, 177, x + side * 15 + d, 215, 5.5f);
        Link(x + side * 15 + d, 215, x + side * 16, 245, 4);
        Armor(x + side * 15 + d, 218, 6, 22, m.seam);
        cvLine(x + side * 16 - 5, 248, x + side * 16 + 6, 248, 4, 0x8A8E7A, 1);
    }
    ChestCage(x, 104, 169, 22, m);
    cvEllipse(x + 1, 83, 13, 16, 0x737F7B, 1);
    LampEye(x, 83, 5);
    Link(x + 22, 112, x + 36, 151, 4);
    Link(x + 36, 151, x + 29, 187, 4);
    Hands(x + 29, 186, 1);
    Link(x - 21, 113, x - 41, 129, 4);
    Link(x - 41, 129, 87, 134, 4);
    /* Its defining salvaged dish, not a generic sack or blue circle. */
    cvEllipse(83, 116, 50, 25, 0x24333B, 1);
    cvEllipse(81, 113, 47, 23, 0x979889, 1);
    cvEllipse(80, 112, 42, 19, 0x5D6B6B, 1);
    /* Hammered salvage dish: recessed off-centre boss, radiating gores and
     * shaded inner bowl. Leave the original outline, rivets and repair tape. */
    static const unsigned dishLight[] = {0x758481,0x87948A,0xA5AA98,0xB7B29B,
                                         0x969D8D,0x6D7D79,0x4C6264,0x526966};
    for (int n=0;n<8;n++) {
        float a=n*.7853981634f,b=(n+1)*.7853981634f;
        float u=80+cosf(a)*40,v=112+sinf(a)*17;
        float wedge[]={u,v,80+cosf(b)*40,112+sinf(b)*17,79,116};
        cvPolyGrad(wedge,3,dishLight[n],0x3C5154,1);
        cvLine(u,v,79,116,1,0x354A4D,.52f);
    }
    cvEllipse(79,116,15,6,0x3D5050,1);
    cvEllipse(78,114,12,4.6f,0x9B9C88,1);
    cvLine(69,113,78,111,1,0xD2C6A2,.92f);
    for (int n = 0; n < 8; n++) {
        float a = n * 6.2831853f / 8;
        Pin(81 + cosf(a) * 43, 113 + sinf(a) * 20, 1.5f);
    }
    Tape(79, 108, 10, 1);
    Armor(x + 20, 169, 9, 17, m.seam);
}
static void Scavenger(int pose) {
    ModelLook m = Look(pose);
    for (int n = 0; n < 9; n++) {
        float x = 103 + n * 6;
        Tear(x,112+(n%3)*6,4,131,n);
    }
    ChestCage(m.x, 81, 147, 13, m);
    for (int side = -1; side <= 1; side += 2) {
        Link(m.x + side * 17, 87, m.x + side * 27, 141, 3.5f);
        Link(m.x + side * 27, 141, m.x + side * 29, 194, 3);
        Hands(m.x + side * 29, 192, side);
        Armor(m.x + side * 16, 81, 6, 37, m.seam);
    }
    cvEllipse(m.x, 52, 12, 18, 0x7B887F, 1);
    cvEllipse(m.x, 54, 9, 13, 0x24323B, 1);
    for (int n = 0; n < 3; n++)
        cvLine(m.x - 8, 47 + n * 6, m.x + 8, 47 + n * 6, 2, 0xB1B29C, 1);
}
static void Warden(int pose) {
    ModelLook m = Look(pose);
    float lamp = m.x + 65;
    float robe[] = {104, 143, 152, 143, 169, 190, 183, 248, 73, 248, 87, 190};
    cvPolyGrad(robe, 6, 0x717D76, 0x273740, 1);
    /* Broad fabric pleats belong behind the metal cage, not on its rim.
     * Each pair converges at the waist, then opens with the robe's hem. */
    for (int n=0;n<5;n++) {
        float root=106+n*10.5f, hem=84+n*21.0f;
        float fold[]={root,151, root+4,158, hem+9,246, hem-3,246};
        float shade[]={root+4,158,root+6,163,hem+14,246,hem+9,246};
        cvPolyGrad(fold,4,0x829085,0x536460,1);
        cvPolyGrad(shade,4,0x51635D,0x213139,1);
    }
    ChestCage(m.x, 91, 149, 28, m);
    for (int side = -1; side <= 1; side += 2) {
        Armor(m.x + side * 37, 88, 18, 14, m.seam);
        Link(m.x + side * 41, 99, m.x + side * 44, 134, 5);
        Link(m.x + side * 44, 134, m.x + side * (side == 1 ? 61 : 40), 161, 4);
        Hands(m.x + side * (side == 1 ? 61 : 40), 158, side);
    }
    float helmet[] = {m.x, 28, m.x - 17, 46, m.x - 12, 78, m.x, 91, m.x + 12, 78, m.x + 17, 46};
    cvPolyGrad(helmet, 6, 0x8E9B90, 0x263740, 1);
    float crown[]={m.x,30,m.x-15,46,m.x-8,61,m.x,68};
    float cheek[]={m.x+1,31,m.x+15,46,m.x+11,77,m.x+1,88,m.x+6,59};
    cvPolyGrad(crown,4,0xBDBFAB,0x5B726F,1);
    cvPolyGrad(cheek,5,0x6B7B75,0x233640,1);
    cvLine(m.x-14,47,m.x-8,59,1,0xCED0AF,.75f);
    cvLine(m.x, 29, m.x, 88, 1.3f, 0xC3BFA6, 1);
    cvLine(m.x - 17, 46, m.x, 28, 2, 0xB6B9A1, 1);
    for (int n = 0; n < 3; n++)
        cvLine(m.x - 7, 53 + n * 7, m.x + 7, 53 + n * 7, 2, 0x88B2B0, 1);
    Link(lamp, 56, lamp, 246, 3);
    cvEllipse(lamp, 66, 14, 19, 0x8B9A8A, 1);
    cvEllipse(lamp, 66, 10, 15, 0xD8BF8A, 1);
    for (int n = -1; n <= 1; n++)
        cvLine(lamp + n * 6, 49, lamp + n * 6, 83, 1.5f, 0x4F615F, 1);
    cvEllipse(lamp, 66, 14, 5, 0xA4AB92, .8f);
}
static void Mimic(int pose) {
    ModelLook m = Look(pose);
    float lid[] = {77, 101, 79, 42, 176, 35, 183, 96};
    cvPolyGrad(lid, 4, 0x777160, 0x2C302E, 1);
    cvLine(79, 42, 176, 35, 4, 0xB9B49B, 1);
    cvLine(81, 46, 82, 96, 3, 0xA4A58C, 1);
    for (int n = 0; n < 6; n++)
        cvLine(84, 49 + n * 7, 173, 42 + n * 7, 1, 0x9A8D70, .6f);
    Armor(m.x, 166, 49, 48, m.seam);
    Tape(m.x - 9, 188, 18, 1);
    cvEllipse(m.x, 132, 46, 30, 0x070F16, 1);
    for (int n = 0; n < 11; n++) {
        float x = 87 + n * 8;
        cvLine(x, 106, x + 1, 121 + (n % 3) * 3, 2.9f, 0xD7C99F, 1);
        cvLine(x, 161, x - 1, 145 - (n % 3) * 2, 2.9f, 0xBDB18E, 1);
    }
    LampEye(104, 103, 3.5f);
    LampEye(152, 100, 3.5f);
    cvEllipse(104, 103, 2.8f, 2.8f, 0xD65A42, 1);
    cvEllipse(152, 100, 2.8f, 2.8f, 0xD65A42, 1);
    for (int side = -1; side <= 1; side += 2)
        for (int n = 0; n < 2; n++) {
            float x = m.x + side * (22 + n * 19);
            Link(x, 212, x + side * 3, 246, 4);
            cvLine(x + side * 4 - 4, 249, x + side * 4 + 5, 249, 3.5f, 0x949B83, 1);
        }
}
/* Pigment, surface recesses and damaged fibers are applied to the existing
 * bake. Rasterize only each affected region. Never set alpha, even over
 * antialiased edges; mip selection, body outline and foot placement survive. */
static void WearPoly(const float *p,int n,unsigned low,unsigned high,int opacity) {
    if(n<3 || n>8)return;
    SpriteBakeCanvasState *c=SpriteBakeCanvas();
    unsigned old=(unsigned)(255-opacity),alpha=(unsigned)opacity;
    float q[16],xlo=256,xhi=0,ylo=256,yhi=0;
    for(int i=0;i<n;i++){
        float x=p[i*2],y=p[i*2+1];
        q[i*2]=x*c->scale;q[i*2+1]=y*c->scale;
        if(x<xlo)xlo=x;
        if(x>xhi)xhi=x;
        if(y<ylo)ylo=y;
        if(y>yhi)yhi=y;
    }
    int left=(int)fmaxf(0,floorf(xlo*c->scale)),right=(int)fminf(RASTER_W,ceilf(xhi*c->scale));
    int top=(int)fmaxf(0,floorf(ylo*c->scale)),bottom=(int)fminf(RASTER_H,ceilf(yhi*c->scale));
    for(int y=top;y<bottom;y++){
        float cuts[8],scan=y+.5f;
        int count=0;
        for(int i=0;i<n;i++){
            int j=(i+1)%n;
            float a=q[2*i+1],b=q[2*j+1];
            if((a<=scan && b>scan)||(b<=scan && a>scan)){
                float v=q[2*i]+(q[2*j]-q[2*i])*(scan-a)/(b-a);
                int k=count++;
                while(k && v<cuts[k-1]){cuts[k]=cuts[k-1];k--;}
                cuts[k]=v;
            }
        }
        unsigned *row=c->pixels+(size_t)y*RASTER_W;
        for(int i=0;i+1<count;i+=2){
            int x0=(int)fmaxf(left,ceilf(cuts[i]-.5f)),x1=(int)fminf(right,ceilf(cuts[i+1]-.5f));
            for(int x=x0;x<x1;x++){
                unsigned dst=row[x];
                if((dst>>24)<224)continue;
                /* Coarse fixed grain survives downsampling; all jitter lives
                 * in the material, not the live renderer. */
                unsigned grain=((unsigned)(x>>3)*1129u)^((unsigned)(y>>3)*1327u);
                grain=(grain^(grain>>11))*31413u;
                unsigned color=((grain>>9)&7u)>5u?high:low;
                unsigned r=((((dst>>16)&255u)*old+((color>>16)&255u)*alpha)+127u)/255u;
                unsigned g=((((dst>>8)&255u)*old+((color>>8)&255u)*alpha)+127u)/255u;
                unsigned b=(((dst&255u)*old+(color&255u)*alpha)+127u)/255u;
                row[x]=(dst&0xff000000u)|(r<<16)|(g<<8)|b;
            }
        }
    }
}
static void WearPatch(float x,float y,float w,float h,unsigned lo,unsigned hi,int a) {
    float p[]={x-w,y-h*.33f,x-w*.66f,y-h,x+w*.14f,y-h*.8f,x+w*.83f,y-h*.55f,
               x+w,y+h*.18f,x+w*.39f,y+h*.84f,x-w*.32f,y+h,x-w*.63f,y+h*.46f};
    WearPoly(p,8,lo,hi,a);
}
static void WearStroke(float x,float y,float xx,float yy,float w,unsigned lo,unsigned hi,int a) {
    /* One axis of an oblique ribbon is enough; choose the dominant axis to
     * keep nearly vertical and nearly horizontal fibers equally legible. */
    float ux=fabsf(xx-x)<fabsf(yy-y)?w:0,uy=ux?0:w;
    float p[]={x-ux,y-uy,x+ux,y+uy,xx+ux,yy+uy,xx-ux,yy-uy};
    WearPoly(p,4,lo,hi,a);
}
static void IronPits(float x,float y,float w,float h,int count) {
    for(int n=0;n<count;n++){
        float dx=w*(((n*11+3)%23)/22.f-.5f),dy=h*((n*7)%19)/18.f;
        float sz=1.3f+(float)(n%5)*.72f;
        WearPatch(x+dx,y+dy,sz+1,sz+1,0x62352B,0x9D583B,210);
        WearPatch(x+dx,y+dy-.6f,sz*.57f,sz*.48f,0x241F24,0x302826,230);
    }
}
static void DecayHunter(int kind,float x,int t) {
    float top=kind==11?136:kind==12?95:83,w=kind==11?36:kind==12?10:27;
    if(kind==11){
        /* Low crawler: salts collect along the shin seam and climb from
         * below, leaving broad horizontal flakes rather than chest drips. */
        WearPatch(x-18,176,12,9,0x8A573C,0xBE8355,212);
        WearStroke(x-21,231,x-16,241,2.4f,0x62392F,0x966748,227);
        IronPits(x-17,171,23,15,6);
        if(t>=2){
            WearPatch(x+7,181,24,8,0x624139,0xB67850,218);
            WearStroke(x-26,172,x+26,168,1.9f,0x956843,0xCC9A62,218);
            IronPits(x+10,170,36,16,11);
        }
        if(t==3){
            WearPatch(x-9,165,21,10,0x3C302C,0x827159,229);
            WearStroke(x-25,162,x+17,157,2.1f,0x665049,0xA88A66,217);
            WearPatch(x+13,238,9,8,0x58362C,0x996B48,209);
        }
        return;
    }
    if(kind==12){
        /* Spire: exposed neck fittings blacken first; then dark oily stains
         * pull down a single long seam. The high blind face is unchanged. */
        WearPatch(x,77,6,10,0x342E2B,0x976B50,228);
        WearStroke(x-2,88,x+4,118,1.65f,0x82523D,0xC08356,222);
        WearPatch(x+3,111,5,7,0x6F4A3C,0xAF7C58,220);
        if(t>=2){
            WearStroke(x+3,112,x-1,146,3.4f,0x3C3030,0x906048,217);
            IronPits(x+3,121,11,23,12);
            WearStroke(x,59,x+1,70,1.65f,0x4C4942,0x8C7962,208);
        }
        if(t==3){
            WearPatch(x-3,127,8,15,0x342B29,0x754F3D,225);
            WearStroke(x-4,122,x-5,145,1.7f,0xA17150,0xC8A47B,228);
            WearStroke(x+4,166,x+11,187,2.1f,0x332B2A,0x775141,224);
        }
        return;
    }
    float left=x-w*.56f;
    /* Iron oxidation starts at the low rivet and follows gravity, not the
     * rig. At IV bare pitted steel appears inside a still readable breastplate. */
    WearPatch(left,top+26,w*.34f+2,12,0x854931,0xC0774F,190);
    WearStroke(left,top+21,left+2,top+43,2.4f,0x85432A,0xB67040,190);
    IronPits(left,top+18,w*.55f,21,t==1?5:9);
    if(t>=2){
        WearPatch(x+w*.24f,top+43,w*.61f,15,0x804531,0xCC8256,218);
        IronPits(x+w*.18f,top+31,w*1.16f,23,13);
        WearStroke(x+w*.63f,top+7,x+w*.43f,top+44,1.3f,0x471E1A,0x974C31,207);
    }
    if(t==3){
        WearPatch(x,top+20,w*.64f,14,0x352325,0x6D4A3F,226);
        WearPatch(x+w*.11f,top+26,w*.41f,7,0x56534F,0x936859,238);
        IronPits(x,top+10,w*1.54f,46,19);
    }
}
static void DecayLight(float x,int t) {
    /* Thermal cycling: crazed white ceramic, then soot ejecting from the
     * same side vents. The two optical sources remain entirely intact. */
    WearPatch(x+5,108,9,12,0xA5B9B7,0xD5D9CD,188);
    for(int n=0;n<t+2;n++){
        float yy=99+n*7.7f,xx=x+(n%2?4:9);
        WearStroke(xx-5,yy,xx+2,yy+4,.82f,0x495D62,0x29373D,222);
        WearStroke(xx+2,yy+4,xx+.4f,yy+10,.72f,0x53636B,0xDBDBCE,225);
    }
    if(t>=2){
        WearPatch(x-3,136,11,17,0x2D3D46,0x587D89,220);
        for(int n=0;n<4;n++)
            WearStroke(x-9+n*5,129,x-7+n*4,156,1.25f,0x25313B,0x6A8390,223);
    }
    if(t==3){
        WearPatch(x-5,106,8,12,0x111D25,0x354D57,214);
        WearStroke(x-11,102,x-7,152,2.9f,0x354855,0xA5B8B3,225);
        WearStroke(x+9,105,x+7,151,1.3f,0xADBFC0,0xE3DFCF,235);
    }
}
static void DecayShell(float x,int t) {
    /* Dry, partly shed carapace: papery pale edges above darker renewal
     * layers. No light, eyes or leg endpoints are touched. */
    for(int n=0;n<t+1;n++){
        float yy=137+n*8.7f,xx=x+(n%2?3:-12);
        WearPatch(xx,yy,9+n*1.9f,4+n*.4f,0xCBD1AE,0xE0D7A9,223);
        WearStroke(xx-8,yy+2,xx+6,yy+5,1.5f,0x333A36,0x7D765E,222);
    }
    if(t>=2){
        WearPatch(x+13,145,8,9,0x4C4940,0x837D64,221);
        WearStroke(x+16,139,x+8,165,1.45f,0xD9D3AC,0xE7DBB2,216);
    }
    if(t==3){
        WearPatch(x-3,161,13,10,0x202D2E,0x6C6753,234);
        WearStroke(x-11,154,x+8,157,1.9f,0xC3C29E,0xE2D4A9,231);
        WearStroke(x+8,157,x+11,163,1.55f,0xA6AA8D,0xE2D4A9,228);
    }
}
static void DecayDish(int t) {
    /* The salvage bowl is copper-bearing, so wear is turquoise under
     * dull brass rather than rust orange. Hold off the rim and lamp. */
    WearPatch(74,114,17,7,0x4D8070,0x82B39A,218);
    WearStroke(58,111,76,121,2,0x437F6B,0xAAD0A7,193);
    if(t>=2){
        WearPatch(98,109,18,9,0x377E74,0x91C7AB,227);
        WearPatch(54,106,10,6,0x86A987,0xC9C59A,198);
        WearStroke(85,113,105,117,2,0x285951,0x709B87,208);
    }
    if(t==3){
        WearPatch(76,125,22,6,0x27635C,0x73A789,240);
        WearPatch(88,114,10,10,0x1E423D,0x7D9A6D,214);
        WearStroke(58,118,87,124,1.15f,0xBEB995,0xC4D4A4,232);
        WearStroke(92,106,114,111,1.55f,0x9BB390,0xC5CB9E,235);
    }
}
static void DecayRag(float x,int t) {
    /* Old soaked strips wick mold upward from the hem; long broken warp
     * threads remain vertical. No additional loose strips are added. */
    for(int n=0;n<t+3;n++){
        float xx=x-22+n*8.3f,yy=227-n*4.7f;
        WearPatch(xx,yy,6,6+n*1.4f,0x4C6346,0x8A895A,193+n*7);
        WearStroke(xx-.9f,yy-10,xx+2,yy+15,.85f,0x798364,0xAA9F73,224);
    }
    if(t>=2){
        WearPatch(x-12,205,11,16,0x373F32,0x727750,228);
        WearPatch(x+12,185,13,21,0x4D5C41,0x9B9364,207);
        WearStroke(x+5,178,x+6,215,1.45f,0x27322A,0x696D4F,237);
    }
    if(t==3){
        WearPatch(x+2,217,24,17,0x262F28,0x696F45,227);
        WearPatch(x-14,180,8,20,0x4A5840,0x9A9664,216);
        for(int n=0;n<5;n++)
            WearStroke(x-19+n*9,184+n*6,x-17+n*9,238,1.45f,0x8C925B,0xB0A372,225);
    }
}
static void DecayUniform(float x,int t) {
    /* Sun-bleached canvas, with small moth-eaten pockets and pale surviving
     * cross-threads. Unlike the Scavenger this advances down the folded coat. */
    for(int n=0;n<t+3;n++){
        float yy=159+n*12,xx=x+(n%2?-1:1)*(8+n*4);
        WearPatch(xx,yy,6+n*1.3f,8+n*.54f,0xB3AA86,0xD1C39B,207);
        WearPatch(xx+.5f,yy+1,3+n*.69f,3+n*.24f,0x393439,0x5C5450,230);
        WearStroke(xx-3,yy+1,xx+3,yy+2,.6f,0xB7AD8B,0xE1CF9A,224);
    }
    if(t>=2){
        WearPatch(x+18,207,10,21,0x968273,0xBBA68E,209);
        WearStroke(x+14,195,x+22,225,1.7f,0xD8C49E,0xECE1B7,229);
    }
    if(t==3){
        WearPatch(x-16,225,17,11,0x95866E,0xC8B697,210);
        for(int n=0;n<4;n++)
            WearStroke(x-26+n*12,215,x-24+n*12,243,1.25f,0x322F34,0x777062,238);
    }
}
static void DecayWood(int t) {
    /* Damp wood delaminates along the grain. The intact lid has the
     * original hinge and tooth silhouette; damage shows faulted layers. */
    for(int n=0;n<t+2;n++){
        float yy=51+n*10.3f;
        float p[]={83,yy+2,99,yy-1,113,yy+1,134+n*8,yy-7,147+n*3,yy-6,
                   135+n*5,yy+.7f,113,yy+5.2f,93,yy+5};
        WearPoly(p,8,0x9F8262,0xC7AD79,225);
        WearStroke(88,yy+6,135+n*3,yy+1,1.2f,0x30262B,0x4E3C34,226);
    }
    if(t>=2){
        WearPatch(149,79,21,12,0x624337,0x957453,226);
        WearStroke(146,55,151,82,2,0x35272B,0x78614C,219);
        WearStroke(151,82,170,87,1.7f,0xC2A577,0xD6B989,229);
        WearPatch(152,195,24,10,0x9D7859,0xC6A37A,215);
    }
    if(t==3){
        WearPatch(115,199,26,9,0x4A3229,0x84624C,221);
        for(int n=0;n<4;n++)
            WearStroke(87+n*7,185+n*6,163+n*2,181+n*6,1.5f,0xD2AF7C,0xE2C78D,235);
        WearStroke(111,183,132,199,1.5f,0x44312E,0x795D49,223);
    }
}

int BakeEvolvedCreature(int kind, int pose) {
    int tier = SpriteBakeEvolutionTier();
    if (tier < 0 || tier > 3)
        return 0;
    switch (kind) {
    case 0:
    case 11:
    case 12:
        Hunter(kind, pose);
        break;
    case 1:
        LightCreature(pose);
        break;
    case 7:
        Collector(pose);
        break;
    case 8:
        Scavenger(pose);
        break;
    case 9:
        Warden(pose);
        break;
    case 13:
        Mimic(pose);
        break;
    case 16:
        Spider(pose);
        break;
    default:
        return 0;
    }
    if (tier) {
        float x=Look(pose).x;
        switch(kind) {
        case 0: case 11: case 12: DecayHunter(kind,x,tier); break;
        case 1: DecayLight(x,tier); break;
        case 7: DecayDish(tier); break;
        case 8: DecayRag(x,tier); break;
        case 9: DecayUniform(x,tier); break;
        case 13: DecayWood(tier); break;
        case 16: DecayShell(x,tier); break;
        }
    }
    return 1;
}
