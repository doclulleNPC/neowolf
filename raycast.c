/*
 * neowolf — raycaster engine.
 *
 * Lode-Vandevenne-style DDA grid raycast producing one vertical wall slice
 * per screen column, blitted as a hardware-shrunk Neo Geo sprite.
 */
#include "neowolf.h"
#include "gen/wolfgen.h"

rc_state rc;

/* Neo Geo sprite vertical-position reference (value before <<7).
 * Screen scanline `top` maps to SCB3 y-field = Y_TOP_REF - top.
 * Calibrate on hardware/emulator if the horizon looks off. */
#ifndef Y_TOP_REF
#define Y_TOP_REF 496
#endif

/* turn/move speeds */
#define ROT_C    FIX(0.99863)   /* cos(~3deg) */
#define ROT_S    FIX(0.05234)   /* sin(~3deg) */
#define MOVE_SPD FIX(0.06)

void rc_init(void) {
    rc.posX = FIX(WG_START_X) + FIX(0.5);
    rc.posY = FIX(WG_START_Y) + FIX(0.5);
    /* direction + camera plane (FOV ~60deg) from the level's start tile */
    switch (WG_START_DIR) {
    case 'N': rc.dirX=FIX(0);  rc.dirY=FIX(-1); rc.planeX=FIX(0.66);  rc.planeY=FIX(0);     break;
    case 'S': rc.dirX=FIX(0);  rc.dirY=FIX(1);  rc.planeX=FIX(-0.66); rc.planeY=FIX(0);     break;
    case 'W': rc.dirX=FIX(-1); rc.dirY=FIX(0);  rc.planeX=FIX(0);     rc.planeY=FIX(-0.66); break;
    default:  rc.dirX=FIX(1);  rc.dirY=FIX(0);  rc.planeX=FIX(0);     rc.planeY=FIX(0.66);  break; /* E */
    }
    for (u16 c = 0; c < NUM_COLS; c++) {
        rc.wallPrevH[c] = 0xff; rc.wallPrevPal[c] = 0xff;
    }
}

/* rotate vector (x,y) by +/- the fixed turn step; s>0 = left */
static void rotate(fix *x, fix *y, int left) {
    fix s = left ? ROT_S : -ROT_S;
    fix ox = *x, oy = *y;
    *x = fmul(ox, ROT_C) - fmul(oy, s);
    *y = fmul(ox, s)     + fmul(oy, ROT_C);
}

static void try_move(fix nx, fix ny) {
    int cx = nx >> FBITS, cy = ny >> FBITS;
    if (!cell_blocks(cx, rc.posY >> FBITS)) rc.posX = nx;   /* slide on X */
    if (!cell_blocks(rc.posX >> FBITS, cy)) rc.posY = ny;   /* slide on Y */
}

/* Movement on the D-pad (arrows); the A button is reserved for firing.
 * Turn with Left/Right, walk with Up/Down. Hold C (turn-strafe) optional. */
void rc_input(u8 joy) {
    int fwd  = (joy & CNT_UP) ? 1 : (joy & CNT_DOWN) ? -1 : 0;
    int turnL = (joy & CNT_LEFT)  != 0;
    int turnR = (joy & CNT_RIGHT) != 0;

    if (fwd) {
        fix dx = fmul(rc.dirX, MOVE_SPD) * fwd;
        fix dy = fmul(rc.dirY, MOVE_SPD) * fwd;
        try_move(rc.posX + dx, rc.posY + dy);
    }
    /* map has +Y downward, so "turn left" is a clockwise rotation here */
    if (turnL) { rotate(&rc.dirX, &rc.dirY, 0); rotate(&rc.planeX, &rc.planeY, 0); }
    if (turnR) { rotate(&rc.dirX, &rc.dirY, 1); rotate(&rc.planeX, &rc.planeY, 1); }
}

void rc_render(void) {
    for (u16 c = 0; c < NUM_COLS; c++) {
        /* camera x in [-1, +1] across the screen */
        fix camX = (fix)(((s32)c << (FBITS + 1)) / NUM_COLS) - FONE;
        fix rayX = rc.dirX + fmul(rc.planeX, camX);
        fix rayY = rc.dirY + fmul(rc.planeY, camX);

        int mapX = rc.posX >> FBITS;
        int mapY = rc.posY >> FBITS;

        /* distance the ray travels to cross one full cell in X / Y */
        /* 0x3fffffff ~= 16384.0 in 16.16: huge but safely in s32 range */
        fix dDistX = rayX ? (rayX < 0 ? -frecip(rayX) : frecip(rayX)) : (fix)0x3fffffff;
        fix dDistY = rayY ? (rayY < 0 ? -frecip(rayY) : frecip(rayY)) : (fix)0x3fffffff;

        int stepX, stepY;
        fix sideX, sideY;       /* distance to next x / y grid line */
        if (rayX < 0) { stepX = -1; sideX = fmul(rc.posX - (mapX << FBITS), dDistX); }
        else          { stepX =  1; sideX = fmul(((mapX + 1) << FBITS) - rc.posX, dDistX); }
        if (rayY < 0) { stepY = -1; sideY = fmul(rc.posY - (mapY << FBITS), dDistY); }
        else          { stepY =  1; sideY = fmul(((mapY + 1) << FBITS) - rc.posY, dDistY); }

        int side = 0;
        u8  hit  = 1;
        for (int guard = 0; guard < 128; guard++) {
            if (sideX < sideY) { sideX += dDistX; mapX += stepX; side = 0; }
            else               { sideY += dDistY; mapY += stepY; side = 1; }
            u8 v = map_at(mapX, mapY);
            /* walls and closed doors block the ray; open doors pass through */
            if (v && !(is_door(v) && g_door_open[mapY * g_mapW + mapX])) { hit = v; break; }
        }

        /* perpendicular distance (no fisheye) */
        fix perp = (side == 0) ? (sideX - dDistX) : (sideY - dDistY);
        if (perp < FIX(0.02)) perp = FIX(0.02);

        /* wall slice height in pixels: h = WALLH / perp.
         * Kept in 32-bit (WALLH<<FBITS = 11.8M fits) — 64-bit div is broken
         * on this target for large dividends. */
        s32 h = (WALLH << FBITS) / perp;
        if (h < 1)      h = 1;
        if (h > MAX_H)  h = MAX_H;

        /* exact texture-x where the ray hit the wall (Lode-style) */
        fix wallX = (side == 0) ? (rc.posY + fmul(perp, rayY))
                                : (rc.posX + fmul(perp, rayX));
        wallX &= (FONE - 1);
        int texX = (int)(((s32)wallX * 64) >> FBITS);   /* 0..63 */
        if (texX > 63) texX = 63; if (texX < 0) texX = 0;
        if (side == 0 && rayX > 0) texX = 63 - texX;    /* mirror to match facing */
        if (side == 1 && rayY < 0) texX = 63 - texX;

        rc.wallH[c]    = (u8)(h > 255 ? 255 : h);
        rc.wallSide[c] = (u8)side;
        rc.wallVal[c]  = hit;       /* map tile value -> wall texture */
        rc.wallTexX[c] = (u8)texX;
        rc.wallDist[c] = perp;      /* for sprite occlusion */
    }
}

void rc_blit(void) {
    for (u16 c = 0; c < NUM_COLS; c++) {
        u8 h    = rc.wallH[c];
        u8 side = rc.wallSide[c];

        /* real texture: pick this column's texture strip + light/dark palette */
        u8  ti    = wg_wall_tex[rc.wallVal[c]];
        u16 strip = (rc.wallTexX[c] * WG_TEX_NSTRIP) >> 6;   /* texX(0-63)->strip */
        u16 tbase = wg_tex_tilebase[ti] + strip * WG_TEX_TALL;
        u16 attr  = ((side ? wg_tex_pal_dark[ti] : wg_tex_pal_light[ti]) << 8);

        /* SCB1: the 16 vertical tiles of the texture column (rewritten each
         * frame because texX changes as the player moves) */
        *REG_VRAMMOD  = 1;
        *REG_VRAMADDR = ADDR_SCB1 + (WALL_BASE + c) * 64;
        for (u8 t = 0; t < WALL_WIN; t++) { *REG_VRAMRW = tbase + t; *REG_VRAMRW = attr; }

        /* SCB2 (hshrink|vshrink) + SCB3 (Y|height) */
        int top = (SCRH - h) >> 1;
        u16 yfield = (u16)((Y_TOP_REF - top) & 0x1ff);
        *REG_VRAMMOD = 0x200;
        *REG_VRAMADDR = ADDR_SCB2 + WALL_BASE + c;
        *REG_VRAMRW   = (HSHRINK << 8) | (h - 1);       /* SCB2 */
        *REG_VRAMRW   = (yfield << 7) | WALL_WIN;       /* SCB3 */
    }
}

void rc_setup_sprites(void) {
    /* SCB1: each column = WALL_WIN stacked brick tiles, palette PAL_WALL */
    for (u16 c = 0; c < NUM_COLS; c++) {
        *REG_VRAMMOD = 1;
        *REG_VRAMADDR = ADDR_SCB1 + (WALL_BASE + c) * 64;
        for (u8 t = 0; t < WALL_WIN; t++) {
            *REG_VRAMRW = WALL_TILE;          /* tile number  */
            *REG_VRAMRW = (PAL_WALL << 8);    /* palette/attr */
        }
    }
    /* SCB4: fixed X per column; SCB2/SCB3 get sensible defaults */
    for (u16 c = 0; c < NUM_COLS; c++) {
        *REG_VRAMMOD = 1;
        *REG_VRAMADDR = ADDR_SCB4 + WALL_BASE + c;
        *REG_VRAMRW = ((c * COLW) << 7);                 /* SCB4: X */
        *REG_VRAMADDR = ADDR_SCB2 + WALL_BASE + c;
        *REG_VRAMRW = (HSHRINK << 8) | 0xff;             /* SCB2 */
        *REG_VRAMADDR = ADDR_SCB3 + WALL_BASE + c;
        *REG_VRAMRW = ((Y_TOP_REF) << 7) | WALL_WIN;     /* SCB3 */
    }
}
