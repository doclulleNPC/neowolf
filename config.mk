# Auto-generated config file for ngdevkit-examples
# This file only holds configuration for all the build rules
# It expects ngdevkit binary to be in your PATH
# Re-generate with ./configure

# ngdevkit dependencies
PKGCONFIG=/usr/bin/pkg-config
PYTHON=/usr/bin/python3
ZIP=/usr/bin/zip

# ngdevkit toolchain
M68KAR=/home/dulli/Source/neowolf/ngdevkit/local/bin/m68k-neogeo-elf-ar
M68KAS=/home/dulli/Source/neowolf/ngdevkit/local/bin/m68k-neogeo-elf-as
M68KGCC=/home/dulli/Source/neowolf/ngdevkit/local/bin/m68k-neogeo-elf-gcc
M68KGXX=/home/dulli/Source/neowolf/ngdevkit/local/bin/m68k-neogeo-elf-g++
M68KLD=/home/dulli/Source/neowolf/ngdevkit/local/bin/m68k-neogeo-elf-ld
M68KOBJCOPY=/home/dulli/Source/neowolf/ngdevkit/local/bin/m68k-neogeo-elf-objcopy
M68KRANLIB=/home/dulli/Source/neowolf/ngdevkit/local/bin/m68k-neogeo-elf-ranlib
Z80SDAR=/home/dulli/Source/neowolf/ngdevkit/local/bin/z80-neogeo-ihx-sdar
Z80SDAS=/home/dulli/Source/neowolf/ngdevkit/local/bin/z80-neogeo-ihx-sdasz80
Z80SDCC=/home/dulli/Source/neowolf/ngdevkit/local/bin/z80-neogeo-ihx-sdcc
Z80SDLD=/home/dulli/Source/neowolf/ngdevkit/local/bin/z80-neogeo-ihx-sdldz80
Z80SDOBJCOPY=/home/dulli/Source/neowolf/ngdevkit/local/bin/z80-neogeo-ihx-sdobjcopy
Z80SDRANLIB=/home/dulli/Source/neowolf/ngdevkit/local/bin/z80-neogeo-ihx-sdranlib

# ngdevkit tools
PALTOOL=/home/dulli/Source/neowolf/ngdevkit/local/bin/paltool.py
TILETOOL=/home/dulli/Source/neowolf/ngdevkit/local/bin/tiletool.py
ADPCMTOOL=/home/dulli/Source/neowolf/ngdevkit/local/bin/adpcmtool.py
VROMTOOL=/home/dulli/Source/neowolf/ngdevkit/local/bin/vromtool.py
FURTOOL=/home/dulli/Source/neowolf/ngdevkit/local/bin/furtool.py
NSSTOOL=/home/dulli/Source/neowolf/ngdevkit/local/bin/nsstool.py
SOUNDTOOL=/home/dulli/Source/neowolf/ngdevkit/local/bin/soundtool.py

# ngdevkit build flags
NGCFLAGS=`$(PKGCONFIG) --cflags ngdevkit`
NGLDFLAGS=`$(PKGCONFIG) --libs ngdevkit`
NGLIBDIR=`$(PKGCONFIG) --variable=libdir ngdevkit`
NGZ80INCLUDEDIR=`$(PKGCONFIG) --variable=z80includedir ngdevkit`
NGZ80LIBDIR=`$(PKGCONFIG) --variable=z80libdir ngdevkit`
# this variable must be resolved here as it is used as a base
# directory for dependencies (nullsound, nullbios)
NGSHAREDIR=$(shell $(PKGCONFIG) --variable=sharedir ngdevkit)

# additional dependencies
CONVERT=/usr/bin/magick

# any additional config or dependencies can be added below
SOX=/usr/bin/sox
RSYNC=/tmp/shim/rsync
GNGEO=/home/dulli/Source/neowolf/ngdevkit/local/bin/ngdevkit-gngeo

# GnGeo config
GNGEO_GLSL=yes
GNGEO_SHADER_PATH=/home/dulli/Source/neowolf/ngdevkit/local/share/ngdevkit-gngeo
GLSL_SHADER_PATH=/home/dulli/Source/neowolf/ngdevkit/examples/shaders
SHADER_PATH=/home/dulli/Source/neowolf/ngdevkit/examples/shaders
SHADER=qcrt-flat.glslp

# OS-specific
ENABLE_MSYS2=no
ENABLE_MINGW=no
GNGEO_INSTALL_PATH=
