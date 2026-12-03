# runs inside ubuntu:24.04: a cross build with MinGW-w64 against SDL's own MinGW release (SDL3.dll).
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends gcc-mingw-w64-x86-64 cmake ninja-build >/dev/null
W=/src/extracted/portable
cmake -S /src/engine -B /tmp/biing -G Ninja -DCMAKE_BUILD_TYPE=Release -DBIING_TESTS=OFF \
    -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc \
    -DSDL3_DIR=$W/windows-sdl/SDL3-3.4.22/x86_64-w64-mingw32/lib/cmake/SDL3 \
    -DCMAKE_EXE_LINKER_FLAGS="-static -mwindows -Wl,--stack,16777216" -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/biing --target biing biing-export
mkdir -p $W/windows && x86_64-w64-mingw32-strip -o $W/windows/biing.exe /tmp/biing/biing.exe
x86_64-w64-mingw32-strip -o $W/windows/biing-export.exe /tmp/biing/biing-export.exe
x86_64-w64-mingw32-objdump -p $W/windows/biing-export.exe | grep -E '^Subsystem|DLL Name'
x86_64-w64-mingw32-objdump -p $W/windows/biing.exe | grep 'DLL Name'
