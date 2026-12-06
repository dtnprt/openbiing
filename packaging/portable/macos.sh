#!/bin/bash
# Run on a Mac (or by .github/workflows/portable.yml): a universal Biing.app with SDL linked in statically,
# ad-hoc signed. Needs the Xcode command line tools, CMake and Ninja.
set -euo pipefail
cd "$(dirname "$0")/../.."
ROOT=$PWD
W=$ROOT/extracted/portable
SDL_VERSION=3.4.22
SDL_SHA=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
VERSION=${BIING_VERSION:-portable-$(git rev-parse --short HEAD 2>/dev/null || echo dev)}
mkdir -p "$W/dl" "$W/out"
T=$W/dl/SDL3-$SDL_VERSION.tar.gz
[ -f "$T" ] || curl -sSfL -o "$T" "https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION/SDL3-$SDL_VERSION.tar.gz"
echo "$SDL_SHA  $T" | shasum -a 256 --check --quiet
B=$(mktemp -d)
tar -xzf "$T" -C "$B"
ARCH="-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DCMAKE_BUILD_TYPE=Release"
cmake -S "$B/SDL3-$SDL_VERSION" -B "$B/sdlb" -G Ninja $ARCH -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF \
    -DCMAKE_INSTALL_PREFIX="$B/sdlroot" >/dev/null
cmake --build "$B/sdlb" >/dev/null && cmake --install "$B/sdlb" >/dev/null
cmake -S engine -B "$B/biing" -G Ninja $ARCH -DCMAKE_PREFIX_PATH="$B/sdlroot" -DBIING_TESTS=OFF
cmake --build "$B/biing" --target biing
D=$W/stage/Biing-macos
rm -rf "${D:?}"
APP=$D/Biing.app/Contents
mkdir -p "$APP/MacOS" "$APP/Resources" "$D/game"
cp "$B/biing/biing" "$APP/MacOS/Biing"
cp packaging/portable/macos-Info.plist "$APP/Info.plist"
cp LICENSE COPYING.txt packaging/portable/PLAYING.txt "$D/"
cp "$B/SDL3-$SDL_VERSION/LICENSE.txt" "$D/SDL-LICENSE.txt"
cp engine/third_party/tinysoundfont/LICENSE "$D/TINYSOUNDFONT-LICENSE.txt"
codesign --force --sign - "$D/Biing.app"
ditto -c -k --keepParent "$D" "$W/out/Biing-$VERSION-macos-universal.zip"
ls -l "$W/out"
