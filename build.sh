#!/bin/bash
set -eu
cd "$(dirname "$0")"
: "${VITASDK:?Set VITASDK}"
export PATH=$VITASDK/bin:$PATH
mkdir -p build
bash compile.sh
cd build
flags="-O3 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections"
if [ ! -f ogg.o ]; then arm-vita-eabi-gcc $flags -c -DSTB_VORBIS_NO_STDIO ../stb_vorbis.c -o ogg.o; fi
arm-vita-eabi-g++ -DFAST -std=gnu++17 $flags -g0 -Wl,--gc-sections -Wl,-q,-T,../vita.ld -o port.elf ../main.cpp unit*.o ogg.o -lz $(arm-vita-eabi-pkg-config --libs sdl2)
vita-elf-create port.elf port.velf
vita-make-fself -s -c port.velf eboot.bin
vita-mksfoex -s TITLE_ID=GRABV0001 -s APP_VER=00.14 -s VERSION=01.00 -s CONTENT_ID=HB0001-GRABV0001_00-0000000000000000 -d ATTRIBUTE2=12 -d SAVEDATA_MAX_SIZE=1048576 'Grabatron Vita' param.sfo
vita-pack-vpk -s param.sfo -b eboot.bin -a ../ready=game -a ../assets/icon0.png=sce_sys/icon0.png -a ../assets/livearea=sce_sys/livearea ../Grabatron-Vita-0.2.vpk
