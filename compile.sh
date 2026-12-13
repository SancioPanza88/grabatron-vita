#!/bin/bash
set -eu
cd "$(dirname "$0")"
mkdir -p build
export flags="-O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections"
printf '%s\n' gen/*.cpp | xargs -P 6 -I{} bash -c 'o=build/$(basename "$1" .cpp).o; if [ "$1" -nt "$o" ]; then arm-vita-eabi-g++ -std=gnu++17 $flags -c "$1" -o "$o"; fi' worker {}
