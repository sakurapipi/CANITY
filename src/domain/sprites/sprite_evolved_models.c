/* Four stages of the SAME reference-built creature, not four unrelated rigs.
 * Stage I establishes proportions and identity; later stages progressively
 * expose the cage, break the plates and loosen cables. No reference pixels. */
#include "common.h"
#include "sprite_bake.h"

typedef struct {
    int tier, side, walk;
    float x;
    unsigned seam;
} ModelLook;
static ModelLook Look(int pose) {
    int tier = SpriteBakeEvolutionTier();
    return (ModelLook){tier, pose >= 2, pose == 1 || pose == 3,
                       128 + (pose == 1 || pose == 3 ? 2 : 0),
                       tier == 3   ? 0xA85143
                       : tier == 2 ? 0xB59B65
                                   : 0x889C9C};
}
/* Joint displacement is measured in nominal 256-unit bake coordinates. No
 * changes to screen projection, contact height, world scale, collision or AI.
 * Milestones deliberately do not interpolate linearly: a slipped joint,
 * a broken weight-bearing axis, then a body held up in the wrong direction. */
static float Bend(ModelLook m) {
    static const float bend[] = {0, .23f, .57f, 1};
    return bend[m.tier] * (m.side ? .80f : 1);
}
/* A folded strip with a lit ridge and a dark return. Both endpoints are
 * attached, but the middle can fold out as the original brace buckles.
 * The empty triangular space between this strip and the body must stay open. */
static void Fold(float x,float y,float kx,float ky,float tx,float ty,float w) {
    float dx=tx-x,dy=ty-y;
    float inv=1.0f/fmaxf(1.0f,sqrtf(dx*dx+dy*dy));
    float nx=-dy*w*inv,ny=dx*w*inv;
    float light[]={x,y,kx+nx,ky+ny,tx,ty,kx,ky};
    float shade[]={x,y,kx,ky,tx,ty,kx-nx*.70f,ky-ny*.70f};
    cvPolyGrad(light,4,0xA7AA94,0x4F635F,1);
    cvPolyGrad(shade,4,0x53645F,0x25363C,1);
    cvLine(x,y,kx,ky,1.2f,0xB6B69C,1);
    cvLine(kx,ky,tx,ty,1,0x7F9186,1);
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
static void Cable(float x, float y, float rx, float ry, unsigned color) {
    for (int n = 0; n < 26; n++) {
        float a = n * 6.2831853f / 26, b = (n + 1) * 6.2831853f / 26;
        cvLine(x + cosf(a) * rx, y + sinf(a) * ry, x + cosf(b) * rx, y + sinf(b) * ry, 2.4f,
               0x151E25, 1);
        cvLine(x + cosf(a) * rx - 1, y + sinf(a) * ry, x + cosf(b) * rx - 1, y + sinf(b) * ry, .9f,
               color, .9f);
    }
}
static void Crack(float x, float y, int tier, int left) {
    float d = left ? -1 : 1;
    cvLine(x, y, x + d * 4, y + 7, 1.5f, 0x111920, 1);
    cvLine(x + d * 4, y + 7, x - d * 2, y + 12, 1.5f, 0x111920, 1);
    if (tier == 3)
        cvLine(x - d * 2, y + 12, x + d * 7, y + 19, 1.2f, 0x9C5141, .9f);
}
static void Tape(float x, float y, float w, int red) {
    float p[] = {x - w, y + 1, x + w, y - 2, x + w - 1, y + 10, x - w + 2, y + 13};
    cvPolyGrad(p, 4, red ? 0x77504A : 0x6F9390, red ? 0x473834 : 0x374F53, 1);
    cvLine(x - w + 3, y + 3, x + w - 3, y + 1, .8f, 0xC6BA9B, .45f);
}
static void ChestCage(float x, float top, float bottom, float width, ModelLook m) {
    float twist=m.tier<2?0:Bend(m)*width*.81f;
    if(!twist)Link(x,top,x,bottom,3.5f);
    else {
        /* Load now travels along an S rather than a vertical rod. One
         * shoulder collapses down, the ribs on the high side fan upwards. */
        Link(x,top,x-twist*.68f,top+(bottom-top)*.43f,3.5f);
        Link(x-twist*.68f,top+(bottom-top)*.43f,x+twist*.42f,bottom-10,3.5f);
        Link(x+twist*.42f,bottom-10,x,bottom,3.5f);
    }
    for (int n = 0; n < 6; n++) {
        static const float shift[]={-.22f,-.58f,-.68f,-.32f,.12f,.42f};
        float y=top+5+n*(bottom-top-13)/6,ww=width*(1-n*.055f);
        float cx=x+shift[n]*twist, rake=twist*(1.13f-n*.11f);
        float lx=cx-ww,rx=cx+ww+twist*.25f;
        cvLine(lx,y+4+rake,cx,y,3.6f,0x6B7469,1);
        cvLine(cx,y,rx,fmaxf(top+1,y+4-rake),3.6f,0x6B7469,1);
        cvLine(lx,y+2+rake,cx,y-1,.8f,0xC6BE9B,.85f);
    }
    if (m.tier < 2) {
        Armor(x, top, width + 2, (bottom - top) * .93f, m.seam);
        for (int n = 0; n < 4; n++)
            cvLine(x - width + 4, top + 9 + n * 10, x + width - 4, top + 6 + n * 10, 1, 0x9A9D88,
                   .8f);
        Tape(x - width * .5f, top + 18, 7, 0);
        Tape(x + width * .45f, bottom - 14, 8, 1);
    } else {
        float broken[] = {x - width - 2, top,        x - width + 10, top + 3,
                          x - width + 3, bottom - 6, x - width - 5,  bottom + 2};
        cvPolyGrad(broken, 4, 0x8B8870, 0x27343B, 1);
        Armor(x + width - 4, top + 8, 7, 18, m.seam);
        Tape(x + width * .3f, bottom - 13, 7, 1);
        if (m.tier == 3) {
            cvLine(x + 4, top + 8, x + 1, bottom + 10, 2, 0x945746, 1);
            Tear(x - width + 1, bottom - 9, 6, 31, 0);
            Cable(x + width + 5, (top + bottom) * .5f, 10, (bottom - top) * .43f, 0x8D8873);
        }
    }
}
static void BlindHead(float x, float y, float r, ModelLook m, int tall) {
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
    if (m.tier >= 1) {
        for (int s = -1; s <= 1; s += 2) {
            Cable(x + s * (r + 4), y - 1, m.tier == 1 ? 3.5f : 6, 9, 0xA2A68E);
            if (m.tier >= 2) {
                cvLine(x + s * r, y + 2, x + s * (r + 12), y + 5, 2, 0x7E8070, 1);
                for (int n = 0; n < 3; n++)
                    cvLine(x + s * (r + 8), y - 5 + n * 5, x + s * (r + 13), y - 5 + n * 5, 1,
                           m.seam, .8f);
            }
        }
    }
    if (m.tier == 3) {
        Crack(x + r * .3f, y - r, 3, 1);
        cvLine(x - r * .7f, y + r * 1.2f, x - r * .4f, y + r * 2.1f, 1.5f, 0x7E5146, 1);
        if (tall)
            Link(x, y - r * 1.35f, x, y - r * 1.35f - 8, 2);
    }
}
static void Hands(float x, float y, int side, int tier) {
    Armor(x, y, 3.5f, 8, 0x73877E);
    for (int finger = 0; finger < 3; finger++) {
        float xx = x - 3 + finger * 3;
        cvLine(xx, y + 7, xx + side * 2, y + 15 + tier * 1.3f, 1.5f, 0x9A9F88, 1);
        if (tier >= 2)
            cvLine(xx + side * 2, y + 15 + tier * 1.3f, xx + side * 4, y + 17 + tier * 1.3f, 1,
                   0xBBB49A, 1);
    }
}
static void Hunter(int kind, int pose) {
    ModelLook m = Look(pose);
    int squat = kind == 11, tall = kind == 12;
    float head = squat ? 112 : tall ? 24 : 51, neck = squat ? 136 : tall ? 95 : 83;
    float hip = squat ? 203 : tall ? 158 : 177, width = squat ? 36 : tall ? 10 : 27;
    if (m.tier == 3)
        Cable(m.x + width + 8, neck + 9, 16, 30, 0x777D6B);
    float bend=Bend(m), handed=squat?-1.0f:1.0f;
    if(m.tier>=2) {
        /* Scapula has come out of the frame. Short, stocky and spire forms
         * fold from different shoulder heights; the face stays the tell. */
        float x=m.x+handed*(width-3);
        Fold(x,neck+6,x+handed*(9+29*bend),neck-3-26*bend,
             x+handed*(8+16*bend),neck+43,4+3*bend);
        if(m.tier==3)
            Fold(x,neck+25,x+handed*44,neck+9,x+handed*12,neck+55,4);
    }
    BlindHead(m.x + (m.side ? 3 : 0), head, squat ? 19 : tall ? 10 : 15, m, tall);
    Link(m.x, head + 20, m.x, neck, 4);
    if (tall)
        for (int n = 0; n < 4; n++)
            cvLine(m.x - 5, head + 24 + n * 7, m.x + 5, head + 24 + n * 7, 1, 0xA6A58D, 1);
    ChestCage(m.x, neck, hip - 9, width, m);
    Armor(m.x, hip - 6, squat ? 23 : tall ? 8 : 15, 11, m.seam);
    for (int side = -1; side <= 1; side += 2) {
        float d = m.walk ? side * 4 : 0, sx = m.x + side * (m.side ? width * .7f : width);
        float elbow = squat ? neck + 34 : neck + 39, hand = squat ? 223 : hip + 12;
        float strong=side==handed?1.0f:-.38f;
        float shoulderY=neck+8-19*bend*strong;
        float ex=sx+side*(8+bend*(side==handed?31:11));
        elbow-=bend*strong*(squat?20:35);
        float hx=sx+side*(7+bend*(side==handed?16:-8));
        hand+=bend*(side==handed?(squat?1:22):-17);
        Link(sx, shoulderY, ex, elbow, squat ? 6 : 4.5f);
        Link(ex, elbow, hx, hand - 6, 4);
        Armor(sx + side * 2, shoulderY - 11, squat ? 11 : 8, 17, m.seam);
        if (m.tier >= 2) {
            Crack(sx, shoulderY - 7, m.tier, side < 0);
            Tear(ex-side*8, elbow - 9, 5, 24 + 5 * m.tier, side);
        }
        Hands(hx, hand - 7, side, m.tier);
        float leg = m.x + side * (squat ? 19 : tall ? 6 : 11), knee = squat ? 224 : tall ? 205 : 214;
        float kneex=leg+d+side*bend*(side==handed?18:5);
        knee-=bend*(side==handed?11:0);
        Link(leg, hip + 5, kneex, knee, squat ? 7 : 5);
        Link(kneex, knee, leg - d * .4f, 244, 4.5f);
        Armor(kneex, knee + 3, squat ? 7 : 5, 19, m.seam);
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
    float b=Bend(m);
    if(m.tier) {
        /* Optical rig opens like a jammed aperture on one side, not a crown
         * of additional glowing eyes. The paired light source is untouched. */
        for(int i=0;i<m.tier;i++) {
            float yy=76+i*13;
            Fold(m.x+12,yy,m.x+21+b*(34+i*5),yy-b*(31-i*4),
                 m.x+16,yy+38,2+b*4);
        }
    }
    if (m.tier >= 1)
        for (int s = -1; s <= 1; s += 2)
            Cable(m.x + s * 21, 99, 13, 24, 0x8A8F78);
    for (int s = -1; s <= 1; s += 2) {
        float leg = m.x + s * 10, d = m.walk ? s * 4 : 0;
        float kx=leg+d+s*b*(s<0?7:18), ky=207-b*(s<0?3:11);
        Link(leg, 163, kx, ky, 4);
        Link(kx, ky, leg - d * .5f, 246, 3);
        Armor(kx, ky+3, 4.5f, 30, m.seam);
        cvLine(leg - 4, 249, leg + 4, 249, 3, 0xA3A68D, 1);
        float ex=m.x+s*(28+b*(s<0?28:10)), ey=134+b*(s<0?-47:10);
        float hx=m.x+s*(23+b*(s<0?10:9)), hy=183+b*(s<0?-24:24);
        Link(m.x + s * 17, 88, ex, ey, 4);
        Link(ex, ey, hx, hy, 3);
        Hands(hx, hy-2, s, m.tier);
        Armor(m.x + s * 18, 85, 7, 21, m.seam);
        if (m.tier >= 2) {
            Tear(m.x + s * 23, 99, 7, 75 + s * 5, 0);
            Tear(m.x + s * 16, 136, 4, 43, 1);
        }
    }
    ChestCage(m.x, 91, 158, 15, m);
    Link(m.x, 65, m.x, 88, 3);
    cvEllipse(m.x, 47, 14, 21, 0x29383F, 1);
    cvEllipse(m.x - 1, 44, 12, 18, 0x84918A, 1);
    LampEye(m.x - 6, 44, 4);
    LampEye(m.x + 6, 44, 4);
    Link(m.x, 54, m.x, 73, 2);
    if (m.tier >= 2)
        LampEye(m.x, 33, 3);
    if (m.tier == 3) {
        LampEye(m.x, 55, 3.4f);
        Crack(m.x + 7, 29, 3, 0);
        cvLine(m.x, 101, m.x, 143, 2, 0xD1AB78, 1);
    }
}
static void Spider(int pose) {
    ModelLook m = Look(pose);
    float b=Bend(m);
    /* Only the left bank of knees starts to overturn. Later the opposite
     * rear pair buckles in the other direction. Feet never slide. */
    if(m.tier>=2)
        for(int n=0;n<m.tier;n++)
            Fold(m.x-22+n*14,143,m.x-42+n*13,139-b*(32+n*4),
                 m.x-7+n*12,146,4+n);
    if (m.tier == 3) {
        for (int n = 0; n < 4; n++) {
            cvLine(40 + n * 5, 236, 128, 113 + n * 9, 1, 0xC1C6B6, .4f);
            cvLine(216 - n * 5, 236, 128, 113 + n * 9, 1, 0xC1C6B6, .4f);
        }
    }
    for (int side = -1; side <= 1; side += 2)
        for (int n = 0; n < 4; n++) {
            float x = m.x + side * (19 + n * 3), y = 150 + n * 10;
            float knee = m.x + side * (47 + n * 12), ky = 128 + n * 17;
            ky-=b*(side<0?55-n*4:n<2?7:41);
            knee+=side*b*(side<0?11:3-n*4);
            Link(x, y, knee, ky, 4.5f);
            Link(knee, ky, m.x + side * (86 - n * 7), 231 + n * 4, 3.2f);
            Armor(knee, ky - 4, 4.5f, 12, m.seam);
            if (m.tier >= 2)
                cvLine(knee, ky, knee + side * 8, ky + 13, 2, 0x8C8D76, 1);
        }
    float shell=b*(m.tier<2?1:15);
    cvEllipse(m.x-shell*.6f,156-shell*.4f,35,28+shell*.4f,0x27353C,1);
    cvEllipse(m.x-2-shell*.6f,150-shell*.6f,32,24+shell*.4f,0x7B8276,1);
    /* Convex, overlapping chitin scutes: wide at the belly, taper at the
     * ends. The existing contact points, five eyes and leg count do not move. */
    static const float shellW[] = {13,25,28,21};
    for (int n=0;n<4;n++) {
        float yy=131+n*10.5f-shell*(1-n*.22f),w=shellW[n],x=m.x-2-shell*(1-n*.20f);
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
    if (m.tier >= 1)
        Cable(m.x, 141, 40, 17, 0x8A927C);
    if (m.tier >= 2) {
        Crack(m.x + 14, 139, m.tier, 0);
        Armor(m.x, 133, 10, 20, m.seam);
    }
}
static void Collector(int pose) {
    ModelLook m = Look(pose);
    float x = m.x + 19, b=Bend(m);
    /* Salvage load frame collapses opposite the dish. The cup does not
     * change shape: its lip is the Collector's readable landmark. */
    for(int n=0;n<m.tier;n++) {
        float y=100+n*13;
        Fold(x+13,y,x+24+b*(30+n*3),y-b*(31-n*6),x+17,y+44,3+b*3);
    }
    if (m.tier >= 2) {
        Cable(x + 16, 106, 22, 26, 0x8A8B74);
        Tear(x + 28, 133, 5, 43, 0);
    }
    for (int side = -1; side <= 1; side += 2) {
        float d = m.walk ? side * 4 : 0;
        float kx=x+side*15+d+side*b*(side<0?17:7);
        float ky=215-b*(side<0?14:2);
        Link(x + side * 11, 177, kx, ky, 5.5f);
        Link(kx, ky, x + side * 16, 245, 4);
        Armor(kx, ky+3, 6, 22, m.seam);
        cvLine(x + side * 16 - 5, 248, x + side * 16 + 6, 248, 4, 0x8A8E7A, 1);
    }
    ChestCage(x, 104, 169, 22, m);
    cvEllipse(x + 1, 83, 13, 16, 0x737F7B, 1);
    LampEye(x, 83, 5);
    float ex=x+36+21*b, ey=151+11*b, hx=x+29-9*b, hy=187+24*b;
    Link(x + 22, 112, ex, ey, 4);
    Link(ex, ey, hx, hy, 4);
    Hands(hx, hy-1, 1, m.tier);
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
    if (m.tier >= 1)
        cvLine(x + 1, 68, x + 1, 60, 2, 0xB2B39A, 1);
    if (m.tier == 3) {
        for (int n = 0; n < 4; n++) {
            cvLine(55 + n * 18, 139, 53 + n * 18, 153 + (n % 2) * 6, 1, 0xACA78D, 1);
            Tape(53 + n * 18, 154 + (n % 2) * 6, 3, n % 2);
        }
        Crack(65, 105, 3, 1);
        Crack(97, 109, 3, 0);
    }
}
static void Scavenger(int pose) {
    ModelLook m = Look(pose);
    if (m.tier >= 1)
        Cable(m.x + 17, 89, 19, 36, 0x7C8876);
    float b=Bend(m);
    /* A split procession cloak: one half still hangs, the other half
     * concertinas up into an elbow. Interrupt the hem, not the facemask. */
    if(m.tier) {
        for(int i=0;i<m.tier+1;i++) {
            float x=m.x-12-i*4,y=115+i*16;
            Fold(x,y,x-b*(14+i*11),y-b*(23+i*5),
                 x-4,195+i*10,3+b*4);
        }
    }
    /* Fixed long-robed base, then progressively loose and asymmetric strips. */
    for (int n = 0; n < 9; n++) {
        float x = 103 + n * 6;
        float end = m.tier == 0 ? 247 : 247 - (n * 7) % 13;
        if(n<4)end-=b*(4-n)*9;
        Tear(x, 112 + (n % 3) * 6, 4 + (m.tier >= 2 ? 2 : 0), end - 116, n);
    }
    ChestCage(m.x, 81, 147, 13, m);
    for (int side = -1; side <= 1; side += 2) {
        float ex=m.x+side*(27+b*(side<0?31:15)),ey=141-b*(side<0?46:5);
        float hx=m.x+side*(29+b*(side<0?1:14)),hy=194+b*(side<0?-36:20);
        Link(m.x + side * 17, 87, ex, ey, 3.5f);
        Link(ex, ey, hx, hy, 3);
        Hands(hx, hy-2, side, m.tier);
        Armor(m.x + side * 16, 81, 6, 37, m.seam);
        if (m.tier >= 2)
            Tear(m.x + side * 19, 101, 6, 113 + side * 9, side);
    }
    cvEllipse(m.x, 52, 12, 18, 0x7B887F, 1);
    cvEllipse(m.x, 54, 9, 13, 0x24323B, 1);
    for (int n = 0; n < 3; n++)
        cvLine(m.x - 8, 47 + n * 6, m.x + 8, 47 + n * 6, 2, 0xB1B29C, 1);
    if (m.tier >= 2) {
        cvEllipse(m.x, 54, 12, 15, 0x111C24, .8f);
        cvLine(m.x, 47, m.x, 121, 2, 0x9A5D4C, 1);
        for (int n = 0; n < 6; n++)
            cvLine(m.x - 4, 61 + n * 7, m.x + 4, 58 + n * 7, 1.6f, 0xB7A287, 1);
    }
    if (m.tier == 3)
        for (int n = 0; n < 5; n++)
            Tear(96 + n * 15, 132 + (n % 2) * 12, 3, 80 + (n % 3) * 9, n);
}
static void Warden(int pose) {
    ModelLook m = Look(pose);
    float lamp = m.x + 65, b=Bend(m);
    /* A bell-like mantle hangs off one raised, progressively inverted
     * shoulder. Keep the helmet, lamp, staff and hem/ground anchors fixed. */
    for(int n=0;n<m.tier;n++) {
        float y=89+n*14;
        Fold(m.x-21,y,m.x-42-b*(21+n*4),y-b*(28+n*3),
             m.x-37,y+36,4+b*4);
    }
    float robe[]={104-16*b,143-6*b,152,143,169,190,183,248,
                  73,248,87-20*b,190-13*b};
    cvPolyGrad(robe, 6, 0x717D76, 0x273740, 1);
    /* Broad fabric pleats belong behind the metal cage, not on its rim.
     * Each pair converges at the waist, then opens with the robe's hem. */
    for (int n=0;n<5;n++) {
        float root=106+n*10.5f-b*(4-n)*3.8f, hem=84+n*21.0f;
        float fold[]={root,151, root+4,158, hem+9,246, hem-3,246};
        float shade[]={root+4,158,root+6,163,hem+14,246,hem+9,246};
        cvPolyGrad(fold,4,0x829085,0x536460,1);
        cvPolyGrad(shade,4,0x51635D,0x213139,1);
    }
    if (m.tier >= 2)
        for (int n = 0; n < 5; n++)
            Tear(89 + n * 20, 165 + n % 2 * 9, 6, 75 - (n * 5) % 19, n);
    ChestCage(m.x, 91, 149, 28, m);
    for (int side = -1; side <= 1; side += 2) {
        float lift=side<0?b:0;
        float ex=m.x+side*(44+26*lift),ey=134-26*lift;
        float hx=m.x+side*(side==1?61:40+15*lift),hy=161+27*lift;
        Armor(m.x + side * 37, 88-18*lift, 18, 14, m.seam);
        Link(m.x + side * 41, 99-18*lift, ex, ey, 5);
        Link(ex, ey, hx, hy, 4);
        Hands(hx, hy-3, side, m.tier);
        if (m.tier >= 2) {
            Crack(m.x + side * 37, 90-18*lift, m.tier, side < 0);
            Tear(m.x + side * 34, 102, 5, 55, side);
        }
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
        cvLine(m.x - 7, 53 + n * 7, m.x + 7, 53 + n * 7, 2, m.tier >= 1 ? 0xE2ECE0 : 0x88B2B0, 1);
    Link(lamp, 56, lamp, 246, 3);
    cvEllipse(lamp, 66, 14, 19, 0x8B9A8A, 1);
    cvEllipse(lamp, 66, 10, 15, 0xD8BF8A, 1);
    for (int n = -1; n <= 1; n++)
        cvLine(lamp + n * 6, 49, lamp + n * 6, 83, 1.5f, 0x4F615F, 1);
    cvEllipse(lamp, 66, 14, 5, 0xA4AB92, .8f);
    if (m.tier >= 1)
        Cable(lamp, 66, 18, 22, 0x858F79);
    if (m.tier == 3) {
        Tape(m.x + 8, 111, 9, 1);
        Crack(m.x - 7, 44, 3, 0);
        for (int n = 0; n < 5; n++)
            cvEllipse(m.x - 17 + (n % 2) * 4, 163 + n * 9, 4, 5, 0x9D9F86, .85f);
    }
}
static void Mimic(int pose) {
    ModelLook m = Look(pose);
    float b=Bend(m);
    /* The lid racks about its original hinges instead of merely acquiring
     * scratches. In IV the two hard panels no longer share a top edge. */
    if(m.tier) {
        float kx=79-b*22,ky=128-b*14;
        Fold(81,98,kx,ky,79,166,3+b*3);
        if(m.tier>=2)
            Fold(179,94,181+b*27,135+b*13,178,166,3+b*4);
    }
    float lid[] = {77,101,79-16*b,42+15*b,176+7*b,35,183,96};
    cvPolyGrad(lid, 4, 0x777160, 0x2C302E, 1);
    cvLine(79-16*b,42+15*b,176+7*b,35,4,0xB9B49B,1);
    cvLine(81-15*b,46+15*b,82,96,3,0xA4A58C,1);
    for (int n=0;n<6;n++)
        cvLine(84-b*(13-n),49+n*7+b*(13-n),173+5*b,42+n*7,1,0x9A8D70,.6f);
    if(m.tier>=2) {
        float panel[]={139,89,145+4*b,44,176+29*b,39+17*b,173+17*b,92};
        cvPolyGrad(panel,4,0x9D9580,0x4B504A,1);
        cvLine(panel[2],panel[3],panel[4],panel[5],2.5f,0xCBC4A5,1);
        cvLine(139,89,panel[2],panel[3],2,0x262F31,1);
    }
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
            if(m.tier) {
                float kneeX=x+side*b*(n?31:12),kneeY=230-b*(n?17:5);
                Link(x,212,kneeX,kneeY,4);
                Link(kneeX,kneeY,x+side*4,246,3);
            } else Link(x,212,x+side*3,246,4);
            cvLine(x + side * 4 - 4, 249, x + side * 4 + 5, 249, 3.5f, 0x949B83, 1);
        }
    if (m.tier >= 1) {
        Armor(82, 163, 5, 44, m.seam);
        Armor(175, 163, 5, 44, m.seam);
        Crack(94, 174, m.tier, 0);
    }
    if (m.tier >= 2)
        for (int side = -1; side <= 1; side += 2) {
            Cable(m.x + side * 47, 141, 11, 22, 0x91584C);
            cvLine(m.x + side * 37, 111, m.x + side * 50, 132, 2, 0x96584B, 1);
        }
    if (m.tier == 3) {
        cvLine(m.x, 133, m.x + 17, 165, 7, 0x7A3C37, 1);
        cvLine(m.x + 17, 165, m.x + 43, 172, 5, 0xB4755F, 1);
        cvLine(m.x - 38, 177, m.x + 35, 201, 2, 0x918D76, 1);
        for (int n = 0; n < 5; n++)
            Pin(m.x - 35 + n * 16, 177 + n * 6, 2);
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
    return 1;
}
