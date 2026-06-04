/*
 * neowolf — things (enemies + items) as depth-sorted billboard sprites.
 *
 * Each thing is drawn as STRIPS hardware sprites side by side (one per 16px
 * source column-band), hardware-shrunk to the distance-projected size and
 * positioned by the camera transform. Things are sorted far->near, the
 * nearest THING_MAX are drawn, and a thing is hidden if the wall column at
 * its screen center is nearer than the thing (coarse per-thing occlusion).
 */
#include "neowolf.h"
#include "gen/wolfgen.h"

/* THING_SPR_BASE, THING_MAX, SPR_STRIPS, NG_SPRITES come from neowolf.h */
#define STRIPS        SPR_STRIPS
#define THING_MAX_PX  128     /* cap on-screen size (128px source)           */

#ifndef Y_TOP_REF
#define Y_TOP_REF 496
#endif

static int  order[WG_NTHING ? WG_NTHING : 1];
static fix  depth[WG_NTHING ? WG_NTHING : 1];
int g_things_drawn = 0;     /* for HUD */

/* park a sprite: zero size + off-screen bottom (scanline 248) + X off-screen */
static void park(u16 spr) {
    *REG_VRAMMOD = 0x200;
    *REG_VRAMADDR = ADDR_SCB2 + spr;
    *REG_VRAMRW = 0x0000;                                 /* SCB2: zero shrink */
    /* height field 1 (NOT 0 — 0 means 32 tiles, which wraps back on-screen),
     * positioned in the bottom border (yfield 260 -> off the visible 224) */
    *REG_VRAMRW = ((260 & 0x1ff) << 7) | 1;               /* SCB3 */
    *REG_VRAMADDR = ADDR_SCB4 + spr;
    *REG_VRAMRW = (480 << 7);                             /* SCB4: X off-screen too */
}

/* one-time: hide every sprite (call before rc_setup_sprites, which then
 * re-initialises the wall column sprites). */
void things_init(void) {
    for (u16 s = 0; s < NG_SPRITES; s++) park(s);
}

void things_render(void) {
#if WG_NTHING > 0
    fix det = fmul(rc.planeX, rc.dirY) - fmul(rc.dirX, rc.planeY);
    if (det == 0) det = 1;
    fix invDet = frecip(det);

    /* depth of every thing; keep those in front of the camera */
    int n = 0;
    for (int i = 0; i < WG_NTHING; i++) {
        if (thing_taken[i]) continue;                  /* collected -> gone */
        fix rx = (FIX(0.5) + ((fix)wg_thing_x[i] << FBITS)) - rc.posX;
        fix ry = (FIX(0.5) + ((fix)wg_thing_y[i] << FBITS)) - rc.posY;
        fix ty = fmul(invDet, fmul(rc.planeX, ry) - fmul(rc.planeY, rx));
        if (ty <= FIX(0.3)) continue;
        depth[n] = ty; order[n] = i; n++;
    }
    /* insertion sort: far (large depth) first */
    for (int a = 1; a < n; a++) {
        int ki = order[a]; fix kd = depth[a]; int b = a - 1;
        while (b >= 0 && depth[b] < kd) { depth[b+1] = depth[b]; order[b+1] = order[b]; b--; }
        depth[b+1] = kd; order[b+1] = ki;
    }

    int start = (n > THING_MAX) ? n - THING_MAX : 0;   /* nearest THING_MAX kept */
    int slot = 0;
    /* draw FARTHEST first so the NEAREST thing gets the highest (frontmost)
     * NG sprite index — higher index = drawn on top on the Neo Geo */
    for (int o = start; o < n; o++) {
        int i  = order[o];
        fix tY = depth[o];
        fix rx = (FIX(0.5) + ((fix)wg_thing_x[i] << FBITS)) - rc.posX;
        fix ry = (FIX(0.5) + ((fix)wg_thing_y[i] << FBITS)) - rc.posY;
        fix tX = fmul(invDet, fmul(rc.dirY, rx) - fmul(rc.dirX, ry));

        fix invY = frecip(tY);
        int screenX = 160 + (int)((fmul(tX, invY) * 160) >> FBITS);

        int sz = (WALLH << FBITS) / tY;          /* projected size (px), 32-bit */
        if (sz < 4) sz = 4;
        /* cull (vanish) once we'd exceed the source size, instead of freezing
         * at the cap as the player keeps approaching */
        if (sz > THING_MAX_PX) continue;

        /* occlusion: hide if the wall at the thing's center column is nearer */
        int ccol = screenX / COLW;
        if (ccol >= 0 && ccol < NUM_COLS && rc.wallDist[ccol] < tY) continue;
        if (screenX < -128 || screenX > SCRW + 128) continue;

        u16 spr   = wg_thing_spr[i];
        u16 tbase = wg_spr_tilebase[spr];
        u16 attr  = (u16)(wg_spr_pal[spr] << 8);

        /* CRITICAL: the on-screen window is (size-field * 16) scanlines, FIXED.
         * So match the tile count to the displayed size and set vshrink so all
         * 8 source tiles compress to exactly fill it — no "repeat bottom line"
         * region below (which showed as a black block under distant things). */
        int my = (sz + 8) >> 4; if (my < 1) my = 1; if (my > SPR_STRIPS) my = SPR_STRIPS;
        int onh = my * 16;                       /* quantized on-screen size  */
        int stripW = my * 2;                     /* onh / SPR_STRIPS          */
        int left = screenX - onh/2;
        int top  = (SCRH - onh) >> 1;
        u16 yfield = (u16)((Y_TOP_REF - top) & 0x1ff);
        int vs = 32*my - 1; if (vs > 255) vs = 255;
        u8  vshrink = (u8)vs;
        u8  hshrink = (u8)(stripW - 1);

        for (int j = 0; j < SPR_STRIPS; j++) {
            u16 s = THING_SPR_BASE + slot*SPR_STRIPS + j;
            int sx = left + j*stripW;
            /* skip strips that fall off either edge — drawing them with a
             * wrapped 9-bit X is what made things "jump to the side". */
            if (sx < 0 || sx >= SCRW) { park(s); continue; }
            /* SCB1: all SPR_STRIPS vertical tiles (zoomy maps the window across them) */
            *REG_VRAMMOD = 1;
            *REG_VRAMADDR = ADDR_SCB1 + s*64;
            for (int t = 0; t < SPR_STRIPS; t++) { *REG_VRAMRW = tbase + j*SPR_STRIPS + t; *REG_VRAMRW = attr; }
            /* SCB2/3/4 */
            *REG_VRAMMOD = 0x200;
            *REG_VRAMADDR = ADDR_SCB2 + s;
            *REG_VRAMRW = (hshrink << 8) | vshrink;       /* SCB2 */
            *REG_VRAMRW = (yfield << 7) | my;             /* SCB3: my tiles tall (= window) */
            *REG_VRAMRW = (sx << 7);                      /* SCB4 (sx is 0..SCRW-1) */
        }
        slot++;
    }
    g_things_drawn = slot;
    /* park unused thing-sprite slots */
    for (; slot < THING_MAX; slot++)
        for (int j = 0; j < STRIPS; j++)
            park(THING_SPR_BASE + slot*STRIPS + j);
#endif
}

/* shared billboard: draw world (wx,wy) into sprites [base..base+SPR_STRIPS).
 * size-capped at 128px (no cull). returns 1 if visible/drawn. */
int bb_draw_at(u16 base, fix wx, fix wy, u16 tilebase, u16 pal) {
    fix det = fmul(rc.planeX, rc.dirY) - fmul(rc.dirX, rc.planeY);
    if (det == 0) det = 1;
    fix invDet = frecip(det);
    fix rx = wx - rc.posX, ry = wy - rc.posY;
    fix tY = fmul(invDet, fmul(rc.planeX, ry) - fmul(rc.planeY, rx));
    if (tY <= FIX(0.3)) { for (int j = 0; j < SPR_STRIPS; j++) park(base+j); return 0; }
    fix tX = fmul(invDet, fmul(rc.dirY, rx) - fmul(rc.dirX, ry));
    fix invY = frecip(tY);
    int screenX = 160 + (int)((fmul(tX, invY) * 160) >> FBITS);
    int ccol = screenX / COLW;
    if (ccol >= 0 && ccol < NUM_COLS && rc.wallDist[ccol] < tY) {
        for (int j = 0; j < SPR_STRIPS; j++) park(base+j); return 0;
    }
    int sz = (WALLH << FBITS) / tY; if (sz < 4) sz = 4; if (sz > THING_MAX_PX) sz = THING_MAX_PX;
    int my = (sz + 8) >> 4; if (my < 1) my = 1; if (my > SPR_STRIPS) my = SPR_STRIPS;
    int onh = my * 16, stripW = my * 2;
    int left = screenX - onh/2, top = (SCRH - onh) >> 1;
    u16 yfield = (u16)((Y_TOP_REF - top) & 0x1ff);
    int vs = 32*my - 1; if (vs > 255) vs = 255;
    u8 vshrink = (u8)vs, hshrink = (u8)(stripW - 1);
    for (int j = 0; j < SPR_STRIPS; j++) {
        u16 s = base + j; int sx = left + j*stripW;
        if (sx < 0 || sx >= SCRW) { park(s); continue; }
        *REG_VRAMMOD = 1; *REG_VRAMADDR = ADDR_SCB1 + s*64;
        for (int t = 0; t < SPR_STRIPS; t++) { *REG_VRAMRW = tilebase + j*SPR_STRIPS + t; *REG_VRAMRW = (pal << 8); }
        *REG_VRAMMOD = 0x200; *REG_VRAMADDR = ADDR_SCB2 + s;
        *REG_VRAMRW = (hshrink << 8) | vshrink;
        *REG_VRAMRW = (yfield << 7) | my;
        *REG_VRAMRW = (sx << 7);
    }
    return 1;
}

/* park a block of SPR_STRIPS sprites (for enemy.c) */
void bb_park(u16 base) { for (int j = 0; j < SPR_STRIPS; j++) park(base+j); }

/* fixed-position HUD billboard (no world transform): draw a 128-format sprite
 * at screen (left,top) sized `size` px. Used for the BJ face. */
void hud_draw(u16 base, int left, int top, int size, u16 tilebase, u16 pal) {
    int my = (size + 8) >> 4; if (my < 1) my = 1; if (my > SPR_STRIPS) my = SPR_STRIPS;
    int stripW = my * 2;
    u16 yfield = (u16)((Y_TOP_REF - top) & 0x1ff);
    int vs = 32*my - 1; if (vs > 255) vs = 255;
    u8 vshrink = (u8)vs, hshrink = (u8)(stripW - 1);
    for (int j = 0; j < SPR_STRIPS; j++) {
        u16 s = base + j; int sx = left + j*stripW;
        if (sx < 0 || sx >= SCRW) { park(s); continue; }
        *REG_VRAMMOD = 1; *REG_VRAMADDR = ADDR_SCB1 + s*64;
        for (int t = 0; t < SPR_STRIPS; t++) { *REG_VRAMRW = tilebase + j*SPR_STRIPS + t; *REG_VRAMRW = (pal << 8); }
        *REG_VRAMMOD = 0x200; *REG_VRAMADDR = ADDR_SCB2 + s;
        *REG_VRAMRW = (hshrink << 8) | vshrink;
        *REG_VRAMRW = (yfield << 7) | my;
        *REG_VRAMRW = (sx << 7);
    }
}
