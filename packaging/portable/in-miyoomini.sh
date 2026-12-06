# runs inside ubuntu:18.04 on x86-64 and cross-builds for the Miyoo Mini / Mini Plus (32-bit ARM, Onion): the engine is
# built on SDL2 through engine/compat/sdl2 and linked dynamically: at run time the firmware's own (display-patched) SDL2
# is used, found through the launcher's LD_LIBRARY_PATH. Ubuntu 18.04 (glibc 2.27) keeps the glibc needed low.
export DEBIAN_FRONTEND=noninteractive
dpkg --add-architecture armhf
sed -i 's/^deb http/deb [arch=amd64] http/' /etc/apt/sources.list
cat > /etc/apt/sources.list.d/armhf.list <<LIST
deb [arch=armhf] http://ports.ubuntu.com/ubuntu-ports bionic main universe
deb [arch=armhf] http://ports.ubuntu.com/ubuntu-ports bionic-updates main universe
LIST
apt-get update -qq
apt-get install -y -qq --no-install-recommends build-essential ninja-build pkg-config ca-certificates python3-pip \
    gcc-arm-linux-gnueabihf g++-arm-linux-gnueabihf binutils-arm-linux-gnueabihf libsdl2-dev:armhf >/dev/null
pip3 install -q -U pip && pip3 install -q 'cmake>=3.16,<3.30'
export PATH=/usr/local/bin:$PATH
export PKG_CONFIG_LIBDIR=/usr/lib/arm-linux-gnueabihf/pkgconfig:/usr/lib/pkgconfig:/usr/share/pkgconfig
cat > /tmp/armhf.cmake <<TC
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR arm)
set(CMAKE_C_COMPILER arm-linux-gnueabihf-gcc)
set(CMAKE_CXX_COMPILER arm-linux-gnueabihf-g++)
set(CMAKE_LIBRARY_ARCHITECTURE arm-linux-gnueabihf)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
TC
W=/src/extracted/portable
# the Cortex-A7 of the Mini; BIING_HANDHELD: full screen, buttons as a mouse
cmake -S /src/engine -B /tmp/biing -G Ninja -DCMAKE_TOOLCHAIN_FILE=/tmp/armhf.cmake -DCMAKE_BUILD_TYPE=Release \
    -DBIING_TESTS=OFF -DBIING_SDL2=ON -DCMAKE_C_FLAGS="-DBIING_HANDHELD=1 -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard" \
    || exit 1
cmake --build /tmp/biing --target biing biing-export || exit 1
mkdir -p $W/miyoomini && arm-linux-gnueabihf-strip -o $W/miyoomini/biing /tmp/biing/biing
arm-linux-gnueabihf-strip -o $W/miyoomini/biing-export /tmp/biing/biing-export
arm-linux-gnueabihf-readelf -h $W/miyoomini/biing | grep -E "Class|Machine"
echo "needs glibc: $(arm-linux-gnueabihf-objdump -T $W/miyoomini/biing | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -1)"
arm-linux-gnueabihf-readelf -d $W/miyoomini/biing | grep NEEDED
