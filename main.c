/*
 * neowolf — Wolfenstein 3D raycaster for the Neo Geo (milestone 2).
 *
 * M2: real Wolf3D E1M1 map (decoded from WL1 GAMEMAPS via Carmack+RLEW) and
 * per-wall-type colors derived from the actual VSWAP wall textures.
 * Next: distinct floor/ceiling (raster split), full texture detail, enemies.
 */
#include <ngdevkit/neogeo.h>
#include <ngdevkit/bios-calls.h>
#include <ngdevkit/ng-fix.h>
#include <stdio.h>
#include "neowolf.h"
#include "gen/wolfgen.h"

#define DEBUG_HUD 1

#ifndef Y_TOP_REF
#define Y_TOP_REF 496           /* SCB3 y-field = Y_TOP_REF - top (see raycast.c) */
#endif

extern u8 bios_p1current;

static void init_palettes(void) {
    /* palette 0: fix-layer text */
    MMAP_PALBANK1[0] = 0x8000;
    MMAP_PALBANK1[1] = 0x0fff;
    MMAP_PALBANK1[2] = 0x0888;

    /* generated wall palettes (texture-derived light/dark per wall type) */
    for (u16 i = 0; i < WG_NPAL; i++) {
        u16 base = wg_pal_idx[i] * 16;
        for (u16 c = 0; c < 16; c++)
            MMAP_PALBANK1[base + c] = wg_pal_dat[i][c];
    }

    /* backdrop (shown where no wall sprite): floor/ceiling for now.
     * TODO M2.1: raster timer split for distinct ceiling (WG_CEIL) above
     * the horizon and floor (WG_FLOOR) below. */
    MMAP_PALBANK1[4095] = WG_FLOOR;

    /* status-bar panel palette: the panel tile is all colour index 1 */
    MMAP_PALBANK1[PANEL_PAL * 16 + 0] = 0x8000;     /* (unused, transparent) */
    MMAP_PALBANK1[PANEL_PAL * 16 + 1] = 0x0227;     /* steel-blue panel fill */
}

/* ---- status-bar panel (solid sprite strip across the bottom) ------------ */
/* 20 sprites side by side, each a column of the panel tile, covering the
 * STATUSBAR_H strip.  Drawn once (static) — sprites persist until rewritten. */
static void draw_panel(void) {
    int rows = (STATUSBAR_H + 15) >> 4;             /* tile rows to cover bar */
    if (rows < 1) rows = 1; if (rows > SPR_STRIPS) rows = SPR_STRIPS;
    u16 yfield = (u16)((Y_TOP_REF - STATUSBAR_TOP) & 0x1ff);
    for (int c = 0; c < PANEL_COLS; c++) {
        u16 s = PANEL_SPR_BASE + c;
        *REG_VRAMMOD = 1;
        *REG_VRAMADDR = ADDR_SCB1 + s * 64;
        for (int t = 0; t < rows; t++) {            /* same solid tile stacked */
            *REG_VRAMRW = PANEL_TILE;
            *REG_VRAMRW = (PANEL_PAL << 8);
        }
        *REG_VRAMMOD = 0x200;
        *REG_VRAMADDR = ADDR_SCB2 + s;
        *REG_VRAMRW = (0x0f << 8) | 0x00;           /* full width, no v-shrink */
        *REG_VRAMRW = (yfield << 7) | rows;
        *REG_VRAMRW = ((c * 16) << 7);
    }
}

/* ---- vblank ------------------------------------------------------------- */
static volatile u8 vblank = 0;
void rom_callback_VBlank(void) {
    *REG_WATCHDOGW = 0;
    vblank = 1;
}
void ng_wait_vblank(void) { while (!vblank); vblank = 0; }

/* ---- status bar (text, live values) ------------------------------------- */
static const char *weapon_name(u8 w) {
    switch (w) { case 0: return "KNIFE "; case 2: return "MCHGUN";
                 case 3: return "CHAING"; default: return "PISTOL"; }
}
/* Panel labels laid out like the Wolf3D status bar (LEVEL SCORE LIVES |
 * face | HEALTH AMMO).  White fix text sits on top of the blue panel sprite;
 * its transparent background lets the panel colour show through.  The bar
 * spans fix rows 24..27 (y192..224); labels on 24, values on 25. */
static void draw_statusbar(void) {
    char s[20];
    ng_text( 1, 24, 0, "LEVEL"); snprintf(s, sizeof(s), "%-3d", 1);            ng_text( 1, 25, 0, s);
    ng_text( 6, 24, 0, "SCORE"); snprintf(s, sizeof(s), "%06d", gs.score);     ng_text( 6, 25, 0, s);
    ng_text(13, 24, 0, "LIVES"); snprintf(s, sizeof(s), "%-3d", gs.lives);     ng_text(14, 25, 0, s);
    ng_text(28, 24, 0, "HEALTH");snprintf(s, sizeof(s), "%3d%%", gs.health);   ng_text(28, 25, 0, s);
    ng_text(34, 24, 0, "AMMO");  snprintf(s, sizeof(s), "%3d", gs.ammo);       ng_text(34, 25, 0, s);
}

/* BJ face: pick health level (0=full .. 6=near death) and an idle look */
static void draw_face(u16 counter) {
    int hp = gs.health; if (hp < 0) hp = 0; if (hp > 100) hp = 100;
    int level = (100 - hp) * 6 / 100; if (level > 6) level = 6;
    int look = (counter >> 5) % 3;          /* slow left/forward/right glance */
    int idx = level * 3 + look;
    if (idx >= WG_NFACE) idx = WG_NFACE - 1;
    /* centered in the status-bar strip, on top of the panel */
    hud_draw(FACE_SPR_BASE, 148, STATUSBAR_TOP + 2, 36, wg_face_tilebase[idx], wg_face_pal[idx]);
}

/* ---- main --------------------------------------------------------------- */
int main(void) {
    bios_fix_clear();
    init_palettes();
    rc_init();
    things_init();          /* hide ALL sprites first ... */
    rc_setup_sprites();     /* ... then set up the wall columns */
    draw_panel();           /* static solid status-bar panel (sprites) */
    game_init();
    weapon_init();
    enemy_init();
    snd_init();             /* reset the Z80 sound driver */

    u8 prev_joy = 0;
    u16 counter = 0;
    for (;;) {
        counter++;
        /* controller: active-low at the register, invert to active-high */
        u8 joy = (u8)(~(*REG_P1CNT));

        if (gs.health <= 0) {
            /* ---- game over: wait for fire to restart ---- */
            ng_center_text(13, 0, "GAME OVER");
            ng_center_text(15, 0, "PRESS FIRE TO RESTART");
            if ((joy & 0x10) && !(prev_joy & 0x10)) {
                bios_fix_clear();
                rc_init(); game_init(); weapon_init(); enemy_init();
            }
            prev_joy = joy;
            ng_wait_vblank();
            continue;
        }

        rc_input(joy);
        /* fire on A (edge), open/close door on B (edge) */
        if ((joy & 0x10) && !(prev_joy & 0x10)) weapon_fire();
        if ((joy & 0x20) && !(prev_joy & 0x20)) door_use();
        prev_joy = joy;
        weapon_update();
        game_pickup_check();
        enemy_update();

        rc_render();
        ng_wait_vblank();
        rc_blit();
        things_render();
        enemy_render();
        weapon_render();
        draw_face(counter);
        draw_statusbar();
    }
    return 0;
}
