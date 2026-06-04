/*
 * neowolf — 68k side of sound: trigger ADPCM-A SFX in the Z80 nullsound
 * driver by writing a command byte to the sound port.  See user_commands.s
 * for the command -> sample mapping.
 */
#include <ngdevkit/neogeo.h>
#include "neowolf.h"

/* the 68k talks to the Z80 sound CPU through this single byte port */
#define REG_SOUND ((volatile u8*)0x320000)

void snd_init(void) {
    *REG_SOUND = 3;             /* command 3 = reset driver */
}

void snd_play(u8 cmd) {
    *REG_SOUND = cmd;
}
