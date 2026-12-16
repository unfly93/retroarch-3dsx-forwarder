#!/usr/bin/env bash
set -euo pipefail
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITARM="${DEVKITARM:-$DEVKITPRO/devkitARM}"
export CTRULIB="${CTRULIB:-$DEVKITPRO/libctru}"
export PATH="$DEVKITPRO/tools/bin:$DEVKITARM/bin:/usr/local/bin:$PATH"
DIR="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$DIR/build"
arm-none-eabi-gcc -Os -ffunction-sections -fdata-sections -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft   -I"$CTRULIB/include" -DFALLBACK_3DSX_PATH="\"${1:-sdmc:/RetroArch/retroarch_3ds.3dsx}\""   "$DIR/source/main.c" -specs=3dsx.specs -Wl,--gc-sections -L"$CTRULIB/lib" -lctru -o "$DIR/build/forwarder.elf"
bannertool makebanner -i "$DIR/resources/libretro_banner.png" -a "$DIR/resources/silent.wav" -o "$DIR/build/forwarder.bnr"
bannertool makesmdh -s "${2:-RetroArch 3DS}" -l "${3:-RetroArch 3DS}" -p "Team Libretro"   -i "$DIR/resources/default.png" -o "$DIR/build/forwarder.icn"
makerom -f cia -o "$DIR/retroarch_3dsx_forwarder.cia" -rsf "$DIR/resources/template.rsf" -exefslogo   -elf "$DIR/build/forwarder.elf" -icon "$DIR/build/forwarder.icn" -banner "$DIR/build/forwarder.bnr"   -DAPP_TITLE="RA3DSX" -DAPP_PRODUCT_CODE="RARCH-3DSX" -DAPP_UNIQUE_ID="${4:-0xBAC99}"   -DAPP_SYSTEM_MODE=64MB -DAPP_SYSTEM_MODE_EXT=124MB -major 1 -minor 0 -micro 0 -DAPP_ENCRYPTED=false
ls -lh "$DIR/retroarch_3dsx_forwarder.cia"
