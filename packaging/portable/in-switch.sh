# runs inside devkitpro/devkita64: SDL3 from devkitPro's Switch branch (not yet a packaged portlib), then the engine
# as a homebrew .nro.
dkp-pacman -Sy --noconfirm >/dev/null
dkp-pacman -S --needed --noconfirm switch-mesa switch-libdrm_nouveau switch-glad ninja >/dev/null 2>&1 ||
    dkp-pacman -S --needed --noconfirm switch-mesa switch-libdrm_nouveau switch-glad
export PATH=$DEVKITPRO/tools/bin:$DEVKITPRO/portlibs/switch/bin:$PATH
W=/src/extracted/portable
command -v ninja >/dev/null && G=Ninja || G="Unix Makefiles"
cmake -S $W/dl/SDL-switch -B /tmp/sdlb -G "$G" -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake \
    -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF \
    -DCMAKE_INSTALL_PREFIX=/tmp/sdlroot >/tmp/sdl-configure.log || { cat /tmp/sdl-configure.log; exit 1; }
cmake --build /tmp/sdlb --parallel 8 >/tmp/sdl-build.log || { tail -40 /tmp/sdl-build.log; exit 1; }
cmake --install /tmp/sdlb >/dev/null
cmake -S /src/engine -B /tmp/biing -G "$G" -DCMAKE_TOOLCHAIN_FILE=$DEVKITPRO/cmake/Switch.cmake \
    -DCMAKE_BUILD_TYPE=Release -DBIING_TESTS=OFF -DSDL3_DIR=/tmp/sdlroot/lib/cmake/SDL3
cmake --build /tmp/biing --target biing --parallel 8
mkdir -p $W/switch
nacptool --create "Biing! (engine)" "biing-engine" "$(cd /src && git rev-parse --short HEAD 2>/dev/null || echo portable)" $W/switch/biing.nacp
elf2nro /tmp/biing/biing* $W/switch/biing.nro --nacp=$W/switch/biing.nacp --icon=$DEVKITPRO/libnx/default_icon.jpg
