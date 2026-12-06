# runs inside ubuntu:22.04 on x86-64 and cross-builds for aarch64 Linux handhelds (Miyoo Flip with Knulli): SDL3 is
# linked in statically; its KMS/DRM, Wayland, ALSA, PulseAudio and PipeWire backends load the device's own libraries at
# run time, so one program starts under whichever display and sound system the firmware has. Needs glibc 2.35 or newer
# on the device (the program prints the version it needs at the end of this build).
export DEBIAN_FRONTEND=noninteractive
dpkg --add-architecture arm64
sed -i 's/^deb http/deb [arch=amd64] http/' /etc/apt/sources.list
cat > /etc/apt/sources.list.d/arm64.list <<LIST
deb [arch=arm64] http://ports.ubuntu.com/ubuntu-ports jammy main universe
deb [arch=arm64] http://ports.ubuntu.com/ubuntu-ports jammy-updates main universe
deb [arch=arm64] http://ports.ubuntu.com/ubuntu-ports jammy-security main universe
LIST
apt-get update -qq
apt-get install -y -qq --no-install-recommends build-essential ninja-build pkg-config ca-certificates python3-pip \
    gcc-aarch64-linux-gnu g++-aarch64-linux-gnu libwayland-bin wayland-protocols >/dev/null
apt-get install -y -qq --no-install-recommends libasound2-dev:arm64 libpulse-dev:arm64 libpipewire-0.3-dev:arm64 \
    libwayland-dev:arm64 libxkbcommon-dev:arm64 libegl1-mesa-dev:arm64 libgles2-mesa-dev:arm64 libdrm-dev:arm64 \
    libgbm-dev:arm64 libdbus-1-dev:arm64 libudev-dev:arm64 >/dev/null
pip3 install -q 'cmake>=3.24,<4'
export PATH=/usr/local/bin:$PATH
export PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/lib/pkgconfig:/usr/share/pkgconfig
cat > /tmp/aarch64.cmake <<TC
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)
set(CMAKE_LIBRARY_ARCHITECTURE aarch64-linux-gnu)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
TC
W=/src/extracted/portable
rm -rf /tmp/sdl && mkdir -p /tmp/sdl && tar -xzf $W/dl/SDL3-3.4.22.tar.gz -C /tmp/sdl
cmake -S /tmp/sdl/SDL3-3.4.22 -B /tmp/sdlb -G Ninja -DCMAKE_TOOLCHAIN_FILE=/tmp/aarch64.cmake -DCMAKE_BUILD_TYPE=Release \
    -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_X11=OFF -DSDL_VULKAN=OFF -DSDL_OPENGL=OFF \
    -DCMAKE_INSTALL_PREFIX=/tmp/sdlroot >/tmp/sdl-configure.log || { cat /tmp/sdl-configure.log; exit 1; }
grep -E "KMSDRM|Wayland|ALSA|PulseAudio|PipeWire" /tmp/sdl-configure.log | head -12
cmake --build /tmp/sdlb >/tmp/sdl-build.log || { tail -40 /tmp/sdl-build.log; exit 1; }
cmake --install /tmp/sdlb >/dev/null
cmake -S /src/engine -B /tmp/biing -G Ninja -DCMAKE_TOOLCHAIN_FILE=/tmp/aarch64.cmake -DCMAKE_BUILD_TYPE=Release \
    -DBIING_TESTS=OFF -DCMAKE_PREFIX_PATH=/tmp/sdlroot -DCMAKE_C_FLAGS=-DBIING_HANDHELD=1
cmake --build /tmp/biing --target biing biing-export
mkdir -p $W/miyoo && aarch64-linux-gnu-strip -o $W/miyoo/biing /tmp/biing/biing
aarch64-linux-gnu-strip -o $W/miyoo/biing-export /tmp/biing/biing-export
aarch64-linux-gnu-readelf -h $W/miyoo/biing | grep -E "Class|Machine"
echo "needs glibc: $(aarch64-linux-gnu-objdump -T $W/miyoo/biing | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)"
aarch64-linux-gnu-readelf -d $W/miyoo/biing | grep NEEDED
