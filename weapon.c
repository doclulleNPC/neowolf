/*
 * neowolf — player weapon overlay (pistol) drawn at the bottom-center,
 * with a simple fire animation. Uses the VSWAP weapon sprites.
 */
#include "neowolf.h"
#include "gen/wolfgen.h"

#ifndef Y_TOP_REF
#define Y_TOP_REF 496
#endif

#define WPN_PX   128            /* on-screen size (full 128px source)        */

static int wpn_frame = 0;       /* 0 = ready, 1..4 = attack frames           */
static int wpn_timer = 0;

void weapon_init(void) { wpn_frame = 0; wpn_timer = 0; }

void weapon_fire(void) {
    if (wpn_frame == 0 && gs.ammo > 0) {   /* only from "ready" */
        wpn_frame = 1; wpn_timer = 0;
        gs.ammo--;
        snd_play(gs.weapon >= 2 ? SND_MACHINEGUN : SND_GUNSHOT);
        enemy_player_fire();               /* hitscan a guard in front */
    }
}

void weapon_update(void) {
    if (wpn_frame > 0) {
        if (++wpn_timer >= 4) {            /* ~4 vblanks per frame */
            wpn_timer = 0;
            if (++wpn_frame > 4) wpn_frame = 0;   /* back to ready */
        }
    }
}

void weapon_render(void) {
    int f = wpn_frame;                     /* 0..4 -> pistol ready/attack */
    if (f >= WG_NWEAPON) f = 0;
    u16 tbase = wg_weapon_tilebase[f];
    u16 attr  = (u16)(wg_weapon_pal[f] << 8);

    int w = WPN_PX, h = WPN_PX;
    int stripW = w / SPR_STRIPS;           /* 16 px each at full size */
    int left = (SCRW - w) / 2;             /* centered horizontally */
    int top  = STATUSBAR_TOP - h;          /* sit on top of the status bar */
    u16 yfield = (u16)((Y_TOP_REF - top) & 0x1ff);
    u8  vshrink = (u8)(2*h - 1);           /* 8-tile window: on-screen = (v+1)/2 */
    u8  hshrink = (u8)(stripW - 1);

    for (int j = 0; j < SPR_STRIPS; j++) {
        u16 s  = WPN_SPR_BASE + j;
        int sx = left + j*stripW;
        *REG_VRAMMOD = 1;
        *REG_VRAMADDR = ADDR_SCB1 + s*64;
        for (int t = 0; t < SPR_STRIPS; t++) { *REG_VRAMRW = tbase + j*SPR_STRIPS + t; *REG_VRAMRW = attr; }
        *REG_VRAMMOD = 0x200;
        *REG_VRAMADDR = ADDR_SCB2 + s;
        *REG_VRAMRW = (hshrink << 8) | vshrink;
        *REG_VRAMRW = (yfield << 7) | SPR_STRIPS;
        *REG_VRAMRW = (sx << 7);
    }
}
