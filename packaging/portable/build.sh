#!/bin/bash
# Portable builds of the engine: one self-contained program per platform that looks for the player's game folder
# next to itself (engine/src/portable.h). No game files go into any package.
#
#   packaging/portable/build.sh linux|windows|installer|android|switch|miyoo|miyoomini|all
#
# Linux, Windows and Switch build inside containers (podman or docker); Android uses a local SDK and NDK
# (ANDROID_HOME, ANDROID_NDK_HOME). macOS is built on a Mac: packaging/portable/macos.sh.
# Downloads are cached in extracted/portable/dl, results land in extracted/portable/out.
set -euo pipefail
cd "$(dirname "$0")/../.."
ROOT=$PWD
WORK=$ROOT/extracted/portable
DL=$WORK/dl
OUT=$WORK/out
SDL_VERSION=3.4.22
SDL_URL=https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION
SDL_SWITCH_COMMIT=c329016c0e338ab4397ad930f83330c9fe058348 # devkitPro/SDL, branch switch-sdl-3.4
VERSION=${BIING_VERSION:-portable-$(git rev-parse --short HEAD 2>/dev/null || echo dev)}
ENGINE=${CONTAINER_ENGINE:-$(command -v podman || command -v docker || true)}
mkdir -p "$DL" "$OUT"

fetch() { # file sha256
    if [ ! -f "$DL/$1" ]; then curl -sSfL -o "$DL/$1.part" "$SDL_URL/$1" && mv "$DL/$1.part" "$DL/$1"; fi
    echo "$2  $DL/$1" | sha256sum --check --quiet
}

in_container() { # image script
    [ -n "$ENGINE" ] || { echo "needs podman or docker" >&2; exit 1; }
    "$ENGINE" run --rm -v "$ROOT:/src" -w /src -e VERSION="$VERSION" "$1" bash -euo pipefail "/src/packaging/portable/$2"
}

notes() { # folder
    cp LICENSE COPYING.txt packaging/portable/PLAYING.txt "$1/"
    cp "$DL/SDL-LICENSE.txt" "$1/SDL-LICENSE.txt"
    cp engine/third_party/tinysoundfont/LICENSE "$1/TINYSOUNDFONT-LICENSE.txt"
}

soundfont() { # folder of the package; only where the system has no synthesizer. Not Windows/macOS (a bundled one would
    # replace theirs, midi_host.c), not Android (no soundfont/ next to the program), not the Mini (speed untested)
    DL=$DL bash packaging/portable/soundfont.sh "$1/soundfont"
}

fetch_url() { # file url sha256
    if [ ! -f "$DL/$1" ]; then curl -sSfL -o "$DL/$1.part" "$2" && mv "$DL/$1.part" "$DL/$1"; fi
    echo "$3  $DL/$1" | sha256sum --check --quiet
}

sdl_source() {
    fetch SDL3-$SDL_VERSION.tar.gz 60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
    tar -xzf "$DL/SDL3-$SDL_VERSION.tar.gz" -O SDL3-$SDL_VERSION/LICENSE.txt > "$DL/SDL-LICENSE.txt"
}

linux() {
    sdl_source
    in_container docker.io/library/ubuntu:22.04 in-linux.sh
    local d=$WORK/stage/Biing-linux-x86_64
    rm -rf "$d" && mkdir -p "$d/game"
    cp "$WORK/linux/biing" "$WORK/linux/biing-export" "$d/"
    notes "$d"
    soundfont "$d"
    tar -C "$WORK/stage" -czf "$OUT/Biing-$VERSION-linux-x86_64.tar.gz" Biing-linux-x86_64
}

windows() {
    sdl_source
    fetch SDL3-devel-$SDL_VERSION-mingw.tar.gz ae41d22d9ce52214e9d691415caaa1205d9e3eedd0a903a87b0202dba73975c0
    rm -rf "$WORK/windows-sdl" && mkdir -p "$WORK/windows-sdl"
    tar -xzf "$DL/SDL3-devel-$SDL_VERSION-mingw.tar.gz" -C "$WORK/windows-sdl"
    in_container docker.io/library/ubuntu:24.04 in-windows.sh
    local d=$WORK/stage/Biing-windows-x86_64
    rm -rf "$d" && mkdir -p "$d/game"
    cp "$WORK/windows/biing.exe" "$d/Biing.exe"
    cp "$WORK/windows/biing-export.exe" "$d/"
    cp "$WORK/windows-sdl/SDL3-$SDL_VERSION/x86_64-w64-mingw32/bin/SDL3.dll" "$d/"
    notes "$d"
    rm -f "$OUT/Biing-$VERSION-windows-x86_64.zip"
    (cd "$WORK/stage" && python3 -m zipfile -c "$OUT/Biing-$VERSION-windows-x86_64.zip" Biing-windows-x86_64)
}

# Windows installer: the windows package plus what imports the player's GOG copy (embeddable Python, innoextract)
installer() {
    [ -f "$OUT/Biing-$VERSION-windows-x86_64.zip" ] || windows
    local t=$WORK/installer
    rm -rf "$t" && mkdir -p "$t/import"
    fetch_url python-3.13.1-embed-amd64.zip https://www.python.org/ftp/python/3.13.1/python-3.13.1-embed-amd64.zip \
        7b7923ff0183a8b8fca90f6047184b419b108cb437f75fc1c002f9d2f8bcec16
    fetch_url innoextract-1.9-windows.zip https://constexpr.org/innoextract/files/innoextract-1.9-windows.zip \
        6989342c9b026a00a72a38f23b62a8e6a22cc5de69805cf47d68ac2fec993065
    python3 -m zipfile -e "$DL/python-3.13.1-embed-amd64.zip" "$t/import"
    python3 -m zipfile -e "$DL/innoextract-1.9-windows.zip" "$t/innoextract"
    cp "$t/innoextract/innoextract.exe" "$t/import/"
    cp -r "$t/innoextract/license" "$t/import/innoextract-license"
    cp tools/setup_game.py tools/biing_cdrom.py packaging/portable/windows-installer/import_game.py "$t/import/"
    in_container docker.io/library/ubuntu:24.04 in-installer.sh
    cp "$t/setup.exe" "$OUT/Biing-$VERSION-windows-setup.exe"
}

switch() {
    sdl_source
    [ -d "$DL/SDL-switch" ] || git clone -q --branch switch-sdl-3.4 https://github.com/devkitPro/SDL.git "$DL/SDL-switch"
    git -C "$DL/SDL-switch" checkout -q $SDL_SWITCH_COMMIT
    in_container docker.io/devkitpro/devkita64:latest in-switch.sh
    local d=$WORK/stage/switch-card
    rm -rf "$d" && mkdir -p "$d/switch/biing/game"
    cp "$WORK/switch/biing.nro" "$d/switch/biing/biing.nro"
    notes "$d/switch/biing"
    soundfont "$d/switch/biing"
    rm -f "$OUT/Biing-$VERSION-switch.zip"
    (cd "$d" && python3 -m zipfile -c "$OUT/Biing-$VERSION-switch.zip" switch)
}

miyoo() { # Miyoo Flip with Knulli: aarch64 Linux, started from the Ports list
    sdl_source
    in_container docker.io/library/ubuntu:22.04 in-miyoo.sh
    local d=$WORK/stage/Biing-miyoo-flip-knulli
    rm -rf "$d" && mkdir -p "$d/ports/Biing/game"
    cp "$WORK/miyoo/biing" "$WORK/miyoo/biing-export" "$d/ports/Biing/"
    cp packaging/portable/miyoo-Biing.sh "$d/ports/Biing.sh"
    notes "$d/ports/Biing"
    soundfont "$d/ports/Biing"
    rm -f "$OUT/Biing-$VERSION-miyoo-flip-knulli.zip"
    (cd "$d" && python3 -m zipfile -c "$OUT/Biing-$VERSION-miyoo-flip-knulli.zip" ports)
}

miyoomini() { # Miyoo Mini / Mini Plus with Onion: 32-bit ARM on the firmware's SDL2 (engine/compat/sdl2)
    in_container docker.io/library/ubuntu:18.04 in-miyoomini.sh
    local d=$WORK/stage/Biing-miyoo-mini-onion
    local g=$d/Roms/PORTS/Games/Biing
    rm -rf "$d" && mkdir -p "$g/game" "$g/lib" "$d/Roms/PORTS/Shortcuts"
    cp "$WORK/miyoomini/biing" "$WORK/miyoomini/biing-export" "$g/"
    # Onion puts its patched SDL2 on the library path only for ports that have a lib folder
    echo "Onion puts its patched SDL2 (.tmp_update/lib/parasyte) on the library path only for ports that have a lib folder; keep it." > "$g/lib/README.txt"
    cp packaging/portable/miyoomini-Biing.port "$d/Roms/PORTS/Shortcuts/Biing.port"
    notes "$g"
    rm -f "$OUT/Biing-$VERSION-miyoo-mini-onion.zip"
    (cd "$d" && python3 -m zipfile -c "$OUT/Biing-$VERSION-miyoo-mini-onion.zip" Roms)
}

android() {
    sdl_source
    fetch SDL3-devel-$SDL_VERSION-android.zip 803fe14168ce74c638b16a1188d845e893cc52f934795af4cd934861907c3907
    DL=$DL WORK=$WORK OUT=$OUT VERSION=$VERSION SDL_VERSION=$SDL_VERSION bash packaging/portable/android.sh
}

case "${1:-}" in
    linux|windows|installer|switch|android|miyoo|miyoomini) "$1" ;;
    all) linux; windows; installer; android; switch; miyoo; miyoomini ;;
    *) echo "usage: $0 linux|windows|installer|android|switch|miyoo|miyoomini|all" >&2; exit 2 ;;
esac
ls -l "$OUT"
