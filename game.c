/*
 * neowolf — game state and item pickups.
 */
#include "neowolf.h"
#include "gen/wolfgen.h"

game_state gs;
u8 thing_taken[WG_NTHING ? WG_NTHING : 1];
u8 g_door_open[64 * 64];        /* map is 64x64 */

/* open/close the door directly in front of the player */
void door_use(void) {
    int fx = (rc.posX + fmul(rc.dirX, FIX(0.6))) >> FBITS;
    int fy = (rc.posY + fmul(rc.dirY, FIX(0.6))) >> FBITS;
    if (is_door(map_at(fx, fy))) {
        g_door_open[fy * g_mapW + fx] ^= 1;
        snd_play(SND_DOOR);
    }
}

void game_init(void) {
    gs.health = 100;
    gs.ammo   = 8;
    gs.score  = 0;
    gs.lives  = 3;
    gs.keys   = 0;
    gs.weapon = 1;                 /* pistol */
    for (int i = 0; i < WG_NTHING; i++) thing_taken[i] = 0;
    for (int i = 0; i < 64*64; i++) g_door_open[i] = 0;   /* all doors closed */
}

/* pickup value encoding (from convert/gen.py): val = kind*1000 + amount */
void game_pickup_check(void) {
#if WG_NTHING > 0
    int px = rc.posX >> FBITS, py = rc.posY >> FBITS;
    for (int i = 0; i < WG_NTHING; i++) {
        if (thing_taken[i] || wg_thing_kind[i] != 1) continue;     /* pickups only */
        if (wg_thing_x[i] != px || wg_thing_y[i] != py) continue;
        u16 v = wg_thing_val[i];
        int kind = v / 1000, amt = v % 1000;
        switch (kind) {
        case 1: gs.ammo += amt;   if (gs.ammo > 99) gs.ammo = 99; break;        /* clip   */
        case 2: gs.health += 10;  if (gs.health > 100) gs.health = 100; break;  /* food   */
        case 3: gs.health += 25;  if (gs.health > 100) gs.health = 100; break;  /* aid    */
        case 4: gs.health += 4;   if (gs.health > 100) gs.health = 100; break;  /* alpo   */
        case 5: gs.keys |= (amt == 1) ? 1 : 2; break;                            /* key    */
        case 6: gs.weapon = 2; gs.ammo += 6; if (gs.ammo > 99) gs.ammo = 99; break; /* MG  */
        case 7: gs.weapon = 3; gs.ammo += 6; if (gs.ammo > 99) gs.ammo = 99; break; /* CG  */
        case 8: case 9: case 10: case 11: gs.score += amt; break;                /* treasure */
        case 12: gs.lives++; gs.health = 100; gs.ammo = 99; break;               /* 1up    */
        default: break;
        }
        thing_taken[i] = 1;        /* consumed -> stops rendering too */
        snd_play(SND_PICKUP);
    }
#endif
}
