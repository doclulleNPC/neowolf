# neowolf

A port of **Wolfenstein 3D** to the **SNK Neo Geo** (MVS/AES) hardware.

The original game logic is reused, but the renderer is reimplemented from
scratch on the Neo Geo's sprite hardware: walls and things are drawn as
hardware sprites, distance-scaled using the sprite-shrinking registers,
instead of the PC's software framebuffer.

## What's in this repo

| Path | Description |
|------|-------------|
| `main.c`, `game.c` | Entry point and main loop |
| `raycast.c` | DDA raycaster → hardware-sprite wall columns |
| `things.c`, `enemy.c` | Depth-sorted billboard sprites, enemy AI |
| `weapon.c` | Player weapon / HUD |
| `map.c` *(generated)* | Level geometry |
| `sound.c`, `user_commands.s` | Z80 / ADPCM-A sound driver glue |
| `neowolf.h` | Shared declarations |
| `convert/` | Python tools that convert Wolf3D data into Neo Geo assets |
| `assets/`, `setup/` | Sprite sheets, fonts, ROM scaffolding |
| `*.mk`, `Makefile` | ngdevkit build system |

## ⚠️ Original Wolf3D data files are NOT included

The raw id Software shareware/registered data files (`*.WL1` / `*.WL6`,
e.g. `VSWAP`, `GAMEMAPS`, `MAPHEAD`) are **not** committed — they are
copyright id Software. Supply your own legally-obtained copy if you want
to regenerate the converted assets.

The converted Neo Geo assets (`map.c`, `gen/wolfgen.h`,
`assets/tex*.gif`, `assets/things*.gif`, `assets/sfx/*.wav`,
`convert/wolfpal.bin`) are checked in so the ROM builds out of the box.
To regenerate them from your own Wolf3D data:

```sh
python3 convert/gen.py      # → map.c, gen/wolfgen.h, assets/tex*.gif, things*.gif
python3 convert/sound.py    # → assets/sfx/*.wav
```

## Building

Requires the [ngdevkit](https://github.com/dciabrin/ngdevkit) toolchain.
This project lives in the `ngdevkit-examples` tree; with the toolchain
environment sourced:

```sh
make            # build the ROM
make gngeo      # build and run in the emulator
```

## Licensing

- Engine code in this repo (the `*.c` / `*.h` / `*.s` files written for
  neowolf) is original work.
- Build files (`*.mk`, `Makefile`) and `setup/ngdevkit-assets/` derive
  from ngdevkit and are covered by its license (LGPL / see ngdevkit).
- **Wolfenstein 3D and its data are © id Software.** This project is an
  unofficial, non-commercial fan port and is not affiliated with or
  endorsed by id Software / ZeniMax / Microsoft.
