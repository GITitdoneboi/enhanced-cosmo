#!/bin/sh
set -eu
repo=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
build=${1:-"$repo/../cosmo-psp-build"}
: "${PSPDEV:?Set PSPDEV to the installed PSPDEV SDK root}"
export PATH="$PSPDEV/bin:$PATH"
cmake -S "$repo" -B "$build" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$PSPDEV/psp/share/pspdev.cmake" \
    -DCOSMO_PSP_APP=ON -DCOSMO_PSP_PROFILE=OFF -DCOSMO_BUILD_TESTS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" -j 8
package="$build/CosmoEnhanced"
mkdir -p "$package/Mods" "$package/gamedata"
cp "$build/EBOOT.PBP" "$package/EBOOT.PBP"
for mod in level-results smooth-gameplay widescreen; do
    mkdir -p "$package/Mods/$mod"
    cp "$repo/Mods/$mod/mod.json" "$package/Mods/$mod/mod.json"
done
# Copy the existing optional audio assets, not commercial game archives.
for mod in mp3-music soft-sound-effects; do
    mkdir -p "$package/Mods/$mod"
    cp -R "$repo/Mods/$mod/." "$package/Mods/$mod/"
done
cp "$repo/psp/README.md" "$package/README.md"
printf "PSP package: %s\n" "$package"
