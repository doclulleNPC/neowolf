# Building neowolf

## Requirements

### Toolchain — [ngdevkit](https://github.com/dciabrin/ngdevkit)
neowolf is built as an ngdevkit example, so it needs a working ngdevkit
install on your `PATH`. ngdevkit provides:

- `m68k-neogeo-ihx-*` / GCC cross-compiler — the 68000 main program
- SDCC (Z80) — the sound driver
- `nullbios` / BIOS glue, linker scripts
- asset packers: `sromcrom`, `vromtool`, `furtool` (CROM/VROM/sound)
- `ngdevkit-gngeo` — the bundled emulator for `make gngeo`

Build and install ngdevkit per its README, then source its env so the
tools are visible, e.g.:

```sh
source /path/to/ngdevkit/ngdevkit-env.sh
```

### Host tools
- **GNU make**, a POSIX shell, **Python 3**
- **Pillow** (PIL) — used by the asset converters:
  ```sh
  pip install Pillow
  ```

### To run the ROM
- A **Neo Geo BIOS** (`neogeo.zip`) placed where the emulator can find
  it (see `build/rom/` and `build.sh` / `emu.mk`).

### Optional — regenerating assets from original Wolf3D data
The converted assets are already committed, so this is only needed if you
want to rebuild them from scratch. Place your own legally-obtained Wolf3D
data files (`VSWAP.WL1`, `GAMEMAPS.WL1`, `MAPHEAD.WL1`, …) in a `data/`
directory, then:

```sh
python3 convert/gen.py      # map.c, gen/wolfgen.h, assets/tex*/things*.gif
python3 convert/sound.py    # assets/sfx/*.wav
```

## Build

```sh
make            # compile + pack the ROM into build/rom/
make gngeo      # build, then launch in the ngdevkit gngeo emulator
make clean      # remove build artifacts
```

## Layout of the build system
- `config.mk` — ngdevkit paths / OS-specific config
- `rom.mk` — ROM layout (P/C/S/V regions)
- `build.mk` — compile + asset-conversion rules
- `emu.mk` — emulator run targets
- `Makefile` — ties the above together
