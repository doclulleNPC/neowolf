/*
 * neowolf — guard actors: simple AI (chase + attack), 8-directional sprites,
 * walk animation, and death. Rendered as billboards via bb_draw_at().
 */
#include "neowolf.h"
#include "gen/wolfgen.h"

#define EN_MAX_ACTORS 32
#define EN_STAND 0
#define EN_CHASE 1
#define EN_DIE   2
#define EN_DEAD  3

#define CHASE_RANGE  FIX(8.0)
#define ATTACK_RANGE FIX(1.4)
#define EN_SPEED     FIX(0.035)
#define EN_HEALTH    25

/* facing offset so the displayed rotation roughly matches the guard's spawn
 * direction; tune if the views look mirrored/rotated. */
#ifndef EN_ROT_OFFSET
#define EN_ROT_OFFSET 0
#endif

typedef struct {
    fix x, y;
    u8  facing;     /* 0..3 spawn dir */
    s8  health;
    u8  state;
    u8  moving;
    u16 timer;
} enemy_t;

static enemy_t en[EN_MAX_ACTORS];
static int nen;

void enemy_init(void) {
#if WG_NTHING > 0
    nen = 0;
    for (int i = 0; i < WG_NTHING && nen < EN_MAX_ACTORS; i++) {
        if (wg_thing_kind[i] != 2) continue;
        en[nen].x = (FIX(0.5) + ((fix)wg_thing_x[i] << FBITS));
        en[nen].y = (FIX(0.5) + ((fix)wg_thing_y[i] << FBITS));
        en[nen].facing = wg_thing_val[i] & 3;
        en[nen].health = EN_HEALTH;
        en[nen].state  = EN_STAND;
        en[nen].moving = 0;
        en[nen].timer  = 0;
        nen++;
    }
#endif
}

static fix iabs(fix v) { return v < 0 ? -v : v; }

/* coarse line-of-sight: march from enemy to player, fail if a wall is crossed */
static int has_los(fix ex, fix ey) {
    fix dx = rc.posX - ex, dy = rc.posY - ey;
    int steps = 16;
    fix sx = dx / steps, sy = dy / steps;
    fix cx = ex, cy = ey;
    for (int i = 0; i < steps; i++) {
        cx += sx; cy += sy;
        if (cell_blocks(cx >> FBITS, cy >> FBITS)) return 0;
    }
    return 1;
}

/* 8-way octant of vector (dx,dy): 0=E, going clockwise on screen (+Y down) */
static int octant(fix dx, fix dy) {
    int o = 0;
    fix adx = iabs(dx), ady = iabs(dy);
    if (dx >= 0) { if (dy >= 0) o = (adx > ady) ? 0 : 1; else o = (adx > ady) ? 7 : 6; }
    else         { if (dy >= 0) o = (adx > ady) ? 4 : 3; else o = (adx > ady) ? 5 : 6; }
    /* refine to true 8-way using the 22.5deg split would need tan; this
       4+diagonal approximation is good enough for picking a guard view */
    return o & 7;
}

void enemy_update(void) {
    for (int i = 0; i < nen; i++) {
        enemy_t *e = &en[i];
        if (e->state == EN_DEAD) continue;
        if (e->state == EN_DIE) {
            if (++e->timer > 12) e->state = EN_DEAD;
            continue;
        }
        fix dx = rc.posX - e->x, dy = rc.posY - e->y;
        fix dist = iabs(dx) + iabs(dy);              /* cheap manhattan-ish */
        e->moving = 0;
        if (dist < CHASE_RANGE && has_los(e->x, e->y)) {
            if (e->state != EN_CHASE) snd_play(SND_ALERT);   /* "Achtung!" on sight */
            e->state = EN_CHASE;
            if (dist > ATTACK_RANGE) {
                /* step toward the player (axis-separated, wall-aware) */
                fix nx = e->x + ((dx > 0) ? EN_SPEED : (dx < 0) ? -EN_SPEED : 0);
                fix ny = e->y + ((dy > 0) ? EN_SPEED : (dy < 0) ? -EN_SPEED : 0);
                if (!cell_blocks(nx >> FBITS, e->y >> FBITS)) { e->x = nx; e->moving = 1; }
                if (!cell_blocks(e->x >> FBITS, ny >> FBITS)) { e->y = ny; e->moving = 1; }
            } else {
                /* in range: attack ~ once a second */
                if (++e->timer > 60) { e->timer = 0; gs.health -= 5; if (gs.health < 0) gs.health = 0; }
            }
        } else {
            e->state = EN_STAND;
        }
    }
}

/* player fired: damage the nearest alive guard that's roughly centered, in
 * range, and in line of sight */
void enemy_player_fire(void) {
    int best = -1; fix bestd = FIX(20.0);
    for (int i = 0; i < nen; i++) {
        enemy_t *e = &en[i];
        if (e->state == EN_DIE || e->state == EN_DEAD) continue;
        fix dx = e->x - rc.posX, dy = e->y - rc.posY;
        /* must be in front: dot with view dir > 0 and well-aligned */
        fix along = fmul(dx, rc.dirX) + fmul(dy, rc.dirY);
        if (along <= 0) continue;
        fix side  = fmul(dx, rc.planeX) + fmul(dy, rc.planeY);
        if (iabs(side) > fmul(along, FIX(0.4))) continue;   /* within a narrow cone */
        if (!has_los(e->x, e->y)) continue;
        if (along < bestd) { bestd = along; best = i; }
    }
    if (best >= 0) {
        en[best].health -= 10;
        if (en[best].health <= 0) {
            en[best].state = EN_DIE; en[best].timer = 0;
            snd_play((best & 1) ? SND_DEATH2 : SND_DEATH1);
        }
    }
}

void enemy_render(void) {
    /* pick the nearest ENEMY_MAX actors to draw (sprite-budget) */
    int idx[ENEMY_MAX]; fix dst[ENEMY_MAX];
    int cnt = 0;
    for (int i = 0; i < nen; i++) {
        if (en[i].state == EN_DEAD) continue;
        fix d = iabs(rc.posX - en[i].x) + iabs(rc.posY - en[i].y);
        if (cnt < ENEMY_MAX) { idx[cnt] = i; dst[cnt] = d; cnt++; }
        else {
            int mx = 0; for (int k = 1; k < ENEMY_MAX; k++) if (dst[k] > dst[mx]) mx = k;
            if (d < dst[mx]) { dst[mx] = d; idx[mx] = i; }
        }
    }
    /* sort kept actors far->near so the nearest gets the highest (frontmost)
     * slot — higher NG sprite index is drawn on top */
    for (int a = 1; a < cnt; a++) {
        int ki = idx[a]; fix kd = dst[a]; int b = a - 1;
        while (b >= 0 && dst[b] < kd) { dst[b+1] = dst[b]; idx[b+1] = idx[b]; b--; }
        dst[b+1] = kd; idx[b+1] = ki;
    }
    for (int slot = 0; slot < ENEMY_MAX; slot++) {
        u16 base = ENEMY_SPR_BASE + slot*SPR_STRIPS;
        if (slot >= cnt) { bb_park(base); continue; }
        enemy_t *e = &en[idx[slot]];
        int frame;
        if (e->state == EN_DIE)        frame = WG_GUARD_DIE;
        else {
            int rot = (octant(rc.posX - e->x, rc.posY - e->y) - e->facing*2 + EN_ROT_OFFSET) & 7;
            frame = (e->moving ? WG_GUARD_WALK : WG_GUARD_STAND) + rot;
        }
        bb_draw_at(base, e->x, e->y, wg_guard_tilebase[frame], wg_guard_pal[frame]);
    }
}
