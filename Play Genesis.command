#!/bin/sh
set -eu
cd "$(dirname "$0")"

app='build/genesis/Der Clou.app'
rom=build/genesis/DerClou.bin
src=tools/genesis/macos
core=genesis_plus_gx_libretro.dylib
if [ ! -s "$rom" ]; then
    ./build-genesis.sh
fi

if [ ! -x "$app/Contents/MacOS/DerClou" ] || [ "$rom" -nt "$app/Contents/Resources/DerClou.bin" ] ||
   [ "$src/player.m" -nt "$app/Contents/MacOS/DerClou" ] || [ "$src/Info.plist" -nt "$app/Contents/Info.plist" ]; then
    if [ "$(uname -m)" != arm64 ]; then
        echo 'This launcher requires Apple Silicon. Open build/genesis/DerClou.bin in a Genesis emulator.' >&2
        exit 1
    fi
    cache=build/genesis/test
    mkdir -p "$cache"
    if [ ! -s "$cache/$core" ]; then
        echo 'Downloading Genesis Plus GX from Libretro…'
        curl -fsSL "https://buildbot.libretro.com/nightly/apple/osx/arm64/latest/$core.zip" -o "$cache/core.zip"
        unzip -p "$cache/core.zip" "$core" > "$cache/$core"
    fi
    echo "e219ae134e5e1dd266b6ac93fd84c537eaf5e58d3a7f63831f3f433552764de6  $cache/$core" | shasum -a 256 -c - || {
        echo 'The emulator differs from the tested build. Check the core version before updating the checksum.' >&2
        exit 1
    }
    contents="$app/Contents"
    mkdir -p "$contents/MacOS" "$contents/Frameworks" "$contents/Resources"
    cp "$src/Info.plist" "$contents/"
    cp "$rom" PublicLicenceContract.txt "$contents/Resources/"
    cp "$cache/$core" "$contents/Frameworks/"
    clang -O2 -Wall -fobjc-arc -framework Cocoa -framework AudioToolbox "$src/player.m" "$contents/Frameworks/$core" \
        -Wl,-headerpad_max_install_names -o "$contents/MacOS/DerClou"
    install_name_tool -change "$core" "@executable_path/../Frameworks/$core" "$contents/MacOS/DerClou"
    codesign --force --sign - "$app"
fi

if [ "${1:-}" != --build-only ]; then
    open "$app"
fi
