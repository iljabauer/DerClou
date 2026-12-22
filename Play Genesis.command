#!/bin/sh
set -eu
cd "$(dirname "$0")"

mode=${1:-}
case "$#:$mode" in
    0:|1:--build-only|1:--check) ;;
    *) echo "Usage: $0 [--build-only | --check]" >&2; exit 2 ;;
esac
if [ "$(uname -sm)" != 'Darwin arm64' ]; then
    echo 'This launcher requires Apple Silicon macOS. Open build/genesis/DerClou.bin in a Genesis emulator.' >&2
    exit 1
fi

app='build/genesis/Der Clou.app'
contents="$app/Contents"
player="$contents/MacOS/DerClou"
rom=build/genesis/DerClou.bin
src=tools/genesis/macos
core=genesis_plus_gx_libretro.dylib
bundled="$contents/Frameworks/$core"
digest=e219ae134e5e1dd266b6ac93fd84c537eaf5e58d3a7f63831f3f433552764de6
if [ ! -s "$rom" ]; then
    if [ "$mode" = --check ]; then
        echo 'Run ./build-genesis.sh before checking the launcher.' >&2
        exit 1
    fi
    ./build-genesis.sh
fi

verified_core() {
    [ -s "$1" ] && echo "$digest  $1" | shasum -a 256 -c - >/dev/null
}

verify_app() {
    cmp -s "$rom" "$contents/Resources/DerClou.bin" &&
    cmp -s PublicLicenceContract.txt "$contents/Resources/PublicLicenceContract.txt" &&
    cmp -s "$src/Info.plist" "$contents/Info.plist" &&
    verified_core "$bundled" &&
    codesign --verify --deep --strict "$app"
}

compile() {
    clang -O2 -Wall -fobjc-arc -framework Cocoa -framework AudioToolbox "$1" "$bundled" \
        -Wl,-headerpad_max_install_names -o "$2"
    install_name_tool -change "$core" "$3" "$2"
    otool -L "$2" | grep -Fq "$3 (compatibility version" || {
        echo "Missing GX dependency: $3" >&2
        exit 1
    }
}

if [ "$mode" = --check ] || [ ! -x "$player" ] || [ "$src/player.m" -nt "$player" ] ||
   [ "$0" -nt "$player" ] || ! verify_app; then
    cache=build/genesis/test
    mkdir -p "$cache"
    work=$(mktemp -d build/genesis/launcher-XXXXXX)
    trap 'rm -rf "$work"' EXIT
    if [ ! -s "$cache/$core" ]; then
        if verified_core "$bundled"; then
            cp "$bundled" "$cache/$core"
        else
            echo 'Downloading Genesis Plus GX from Libretro…'
            curl -fsSL "https://buildbot.libretro.com/nightly/apple/osx/arm64/latest/$core.zip" -o "$work/core.zip"
            unzip -p "$work/core.zip" "$core" > "$work/$core"
            verified_core "$work/$core" || {
                echo "Libretro nightly differs from the tested build. Supply SHA-256 $digest at $cache/$core." >&2
                exit 1
            }
            mv "$work/$core" "$cache/$core"
        fi
    fi
    verified_core "$cache/$core" || {
        echo "Unexpected GX core at $cache/$core. Expected SHA-256 $digest." >&2
        exit 1
    }
    mkdir -p "$contents/MacOS" "$contents/Frameworks" "$contents/Resources"
    cp "$src/Info.plist" "$contents/"
    cp "$rom" PublicLicenceContract.txt "$contents/Resources/"
    cp "$cache/$core" "$contents/Frameworks/"
    compile "$src/player.m" "$player" "@executable_path/../Frameworks/$core"
    codesign --force --sign - "$app"
    verify_app
fi

if [ "$mode" = --check ]; then
    shasum -a 256 "$contents/Resources/DerClou.bin" "$bundled"
    "$player" --check-bundle
    compile genesis/tests/launcher.m "$work/check" "@executable_path/../Der Clou.app/Contents/Frameworks/$core"
    codesign --force --sign - "$work/check"
    mkdir "$work/game"
    cp "$contents/Resources/DerClou.bin" "$work/game/"
    "$work/check" "$work/game"
elif [ -z "$mode" ]; then
    open "$app"
fi
