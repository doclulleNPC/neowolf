/*
 * neowolf — a Wolfenstein 3D-style raycaster for the Neo Geo.
 *
 * Rendering technique (hardware sprite raycaster):
 *   Each screen column is one hardware sprite — a vertical strip of a wall
 *   texture. The LSPC vertical-shrink (SCB2) scales the strip to the cast
 *   wall height, and SCB3 positions it vertically. The CPU only writes a few
 *   control words per column per frame; the video chip does the scaling.
 *   This is the approach proven by lantus' NGRayEx; the code here is original
 *   and adapted to use Wolfenstein-style grid maps and shading.
 *
 * License note: the Wolf3D game *logic* this project will grow into is under
 * id Software's educational-use source license. This renderer is original.
 */
#ifndef NEOWOLF_H
#define NEOWOLF_H

#include <ngdevkit/neogeo.h>

/* ---- fixed point: 16.16 ------------------------------------------------- */
typedef s32 fix;
#define FBITS 16
#define FONE  (1 << FBITS)
#define FIX(n)        ((fix)((n) * (double)FONE))
#define fmul(a, b)    ((fix)(((s64)(a) * (b)) >> FBITS))
#define fdiv(a, b)    ((fix)(((s64)(a) << FBITS) / (b)))
/* 16.16 reciprocal: result = 2^32 / x.
 * NOTE: on this m68k target, 64-bit division with a nonzero high longword
 * (e.g. a 2^32 dividend) returns 0 (broken __divdi3 / emulator). 32-bit
 * UNSIGNED division works, so compute 0xFFFFFFFF/|x| in u32 (off by ~1ulp,
 * negligible) and reapply the sign. */
static inline fix frecip(fix x) {
    u32 ax = (x < 0) ? (u32)(-x) : (u32)x;
    if (ax == 0) ax = 1;
    u32 r = 0xFFFFFFFFu / ax;
    return (x < 0) ? -(fix)r : (fix)r;
}

/* ---- screen / projection ------------------------------------------------ */
#define SCRW       320
#define SCRH       224          /* visible scanlines (NTSC)                  */
#define NUM_COLS    80          /* one wall sprite per column                */
#define COLW         4          /* SCRW / NUM_COLS, pixels per column        */
#define HSHRINK    (COLW - 1)   /* SCB2 horizontal shrink nibble: width-1    */
#define WALL_WIN    16          /* sprite window height in tiles (=256px)    */
#define MAX_H      256          /* max wall slice in px (= WALL_WIN*16)      */
#define WALLH      (180)        /* projection constant: h = WALLH/perp       */

/* ---- depth shading ------------------------------------------------------ */
#define DEPTH_BANDS  8
/* palette layout: light-side bands [PAL_WALL .. +7], dark-side [+8 .. +15] */
#define PAL_WALL    16

/* ---- sprite index allocation ------------------------------------------- */
/* Two facts about the Neo Geo LSPC drive this:
 *   (a) HIGHER index = drawn IN FRONT (sprites processed 0->380, later on top).
 *   (b) the 96-sprites-per-scanline limit drops the HIGHEST indices first.
 * The HUD weapon + BJ face MUST never vanish, so they take the LOWEST indices
 * (processed first => never dropped); they live in screen regions the world
 * rarely overlaps (gun in the bottom-center viewport, face in the status-bar
 * strip below it), so being technically "behind" the world is invisible in
 * practice.  World sprites follow in back->front order: walls, then things,
 * then enemies highest (so an enemy occludes a vase standing behind it). */
#define WPN_SPR_BASE    0                          /* 0..7    weapon (always visible) */
#define WALL_BASE      16                          /* 16..95  wall columns            */
#define SPR_STRIPS      8
#define THING_SPR_BASE (WALL_BASE + NUM_COLS)      /* 96..175  (10*8)        */
#define THING_MAX      10
#define ENEMY_SPR_BASE (THING_SPR_BASE + THING_MAX*SPR_STRIPS)  /* 176..207 (4*8) */
#define ENEMY_MAX       4
/* solid status-bar panel (20 sprites across the bottom) then the BJ face on
 * top of it.  These sit in the bottom strip where the 3D world is sparse, so
 * the per-scanline limit rarely touches them. */
#define PANEL_SPR_BASE (ENEMY_SPR_BASE + ENEMY_MAX*SPR_STRIPS)  /* 208..227 (20) */
#define PANEL_COLS     20                          /* 320/16                 */
#define FACE_SPR_BASE  (PANEL_SPR_BASE + PANEL_COLS)            /* 228..235 face */
#define NG_SPRITES     381

/* status bar occupies the bottom strip; the 3D gun is anchored to its top so
 * the gun and the BJ face never overlap */
#define STATUSBAR_TOP  184
#define STATUSBAR_H    (SCRH - STATUSBAR_TOP)      /* 40px bar              */

/* solid panel tile in C-ROM (packed last, after tex3) and its palette */
#define PANEL_TILE     15553
#define PANEL_PAL      5
/* C-ROM tile used for walls (calibrated after first build)                  */
#ifndef WALL_TILE
#define WALL_TILE  256
#endif

/* ---- engine state & API ------------------------------------------------- */
typedef struct {
    fix posX, posY;             /* player position, in map cells (16.16)     */
    fix dirX, dirY;             /* view direction unit vector                */
    fix planeX, planeY;         /* camera plane (FOV)                        */
    u8  wallH[NUM_COLS];        /* last cast slice height per column         */
    u8  wallSide[NUM_COLS];     /* 0 = N/S face, 1 = E/W face                */
    u8  wallVal[NUM_COLS];      /* map tile value hit (selects wall texture)  */
    u8  wallTexX[NUM_COLS];     /* texture column hit (0..63)                 */
    fix wallDist[NUM_COLS];     /* perpendicular wall distance (for sprite occlusion) */
    u8  wallPrevH[NUM_COLS];    /* previous frame, to skip redundant writes  */
    u8  wallPrevPal[NUM_COLS];  /* previous palette, to skip SCB1 rewrites   */
} rc_state;

extern rc_state rc;

void rc_init(void);             /* set start pose                            */
void rc_input(u8 joy);          /* move / rotate from joystick bits          */
void rc_render(void);           /* DDA: fill wallH[]/wallSide[]              */
void rc_blit(void);             /* push columns to VRAM (call near vblank)   */
void rc_setup_sprites(void);    /* one-time SCB1/SCB4 init                   */

/* ---- game state -------------------------------------------------------- */
typedef struct {
    int health, ammo, score, lives;
    u8  keys;        /* bit0 = gold, bit1 = silver */
    u8  weapon;      /* 0 knife, 1 pistol, 2 MG, 3 chaingun */
} game_state;
extern game_state gs;
extern u8 thing_taken[];        /* per-thing pickup flag */

void game_init(void);
void game_pickup_check(void);   /* collect pickups the player stands on */

/* weapon.c — player weapon overlay */
void weapon_init(void);
void weapon_fire(void);         /* trigger pulled */
void weapon_update(void);       /* advance fire animation (per frame) */
void weapon_render(void);       /* draw weapon at bottom center */

/* things.c — billboard sprites (items + decorations) */
void things_init(void);         /* one-time: hide all non-wall sprites */
void things_render(void);       /* transform/sort/draw things; call after rc_blit */
/* draw one billboard at world (wx,wy) into sprites [base..base+SPR_STRIPS);
 * size-capped (no cull). returns 1 if visible. shared by enemy.c */
int  bb_draw_at(u16 base, fix wx, fix wy, u16 tilebase, u16 pal);
void bb_park(u16 base);         /* hide a block of SPR_STRIPS sprites */
void hud_draw(u16 base, int left, int top, int size, u16 tilebase, u16 pal);

/* enemy.c — guard actors (AI + animation) */
void enemy_init(void);
void enemy_update(void);        /* AI: chase / attack */
void enemy_render(void);        /* draw nearest ENEMY_MAX guards */
void enemy_player_fire(void);   /* player shot — damage a guard in front */

/* map.c */
extern const u8  g_map[];
extern const int g_mapW, g_mapH;
static inline u8 map_at(int x, int y) {
    if (x < 0 || y < 0 || x >= g_mapW || y >= g_mapH) return 1;
    return g_map[y * g_mapW + x];
}

/* doors (map tile values 90..101); g_door_open[] is the runtime state */
extern u8 g_door_open[];        /* [g_mapW*g_mapH], 1 = open */
static inline int is_door(u8 v) { return v >= 90 && v <= 101; }
static inline int cell_blocks(int x, int y) {
    u8 v = map_at(x, y);
    if (!v) return 0;
    if (is_door(v)) return !g_door_open[y * g_mapW + x];
    return 1;
}
void door_use(void);            /* open/close the door the player faces */

/* ---- sound (Z80 nullsound driver commands; see user_commands.s) -------- */
#define SND_GUNSHOT     4
#define SND_MACHINEGUN  5
#define SND_ALERT       6       /* guard "Achtung/Halt!" */
#define SND_DOGBARK     7
#define SND_DEATH1      8       /* guard death scream */
#define SND_DEATH2      9
#define SND_DOOR       10
#define SND_PICKUP     11
void snd_init(void);            /* reset the Z80 sound driver */
void snd_play(u8 cmd);          /* trigger a sound command */

#endif /* NEOWOLF_H */
