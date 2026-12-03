# runs inside ubuntu:22.04: SDL linked in statically, so the program needs only glibc 2.35 or newer and the
# system's own display and sound libraries, which SDL loads at run time.
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends build-essential cmake ninja-build pkg-config ca-certificates \
    libasound2-dev libpulse-dev libpipewire-0.3-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev \
    libxfixes-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev \
    libegl1-mesa-dev libgl1-mesa-dev libgles2-mesa-dev libdrm-dev libgbm-dev libdbus-1-dev libudev-dev >/dev/null
# CMake 3.24 is required; 22.04 ships 3.22.
apt-get install -y -qq --no-install-recommends python3-pip >/dev/null
pip3 install -q 'cmake>=3.24,<4'
export PATH=/usr/local/bin:$PATH
W=/src/extracted/portable
rm -rf /tmp/sdl && mkdir -p /tmp/sdl && tar -xzf $W/dl/SDL3-3.4.22.tar.gz -C /tmp/sdl
cmake -S /tmp/sdl/SDL3-3.4.22 -B /tmp/sdlb -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON \
    -DSDL_TEST_LIBRARY=OFF -DCMAKE_INSTALL_PREFIX=/tmp/sdlroot >/dev/null
cmake --build /tmp/sdlb >/dev/null && cmake --install /tmp/sdlb >/dev/null
cmake -S /src/engine -B /tmp/biing -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/tmp/sdlroot
cmake --build /tmp/biing
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy BIING_MIDI_OUT=none BIING_FIXES=off ctest --test-dir /tmp/biing -j4 --output-on-failure > /src/extracted/portable/linux-tests.log || { grep -B40 -E '\*\*\*(Failed|Exception)' /src/extracted/portable/linux-tests.log; exit 8; }
tail -8 /src/extracted/portable/linux-tests.log
mkdir -p $W/linux && strip -o $W/linux/biing /tmp/biing/biing
strip -o $W/linux/biing-export /tmp/biing/biing-export
