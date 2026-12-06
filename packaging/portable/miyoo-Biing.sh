#!/bin/bash
# Biing! (engine) for Knulli on the Miyoo Flip: copy this file and the folder "Biing" next to it into
# /userdata/roms/ports (the Ports list), put your game folder into Biing/game, restart or reload the list.
HERE="$(cd "$(dirname "$0")" && pwd)"
DIR="$HERE/Biing"
cd "$DIR" || exit 1
# the controller layouts: PortMaster's, or any gamecontrollerdb.txt the system has
for f in "$DIR/gamecontrollerdb.txt" "$HERE/PortMaster/gamecontrollerdb.txt" /roms/ports/PortMaster/gamecontrollerdb.txt \
         /opt/system/Tools/PortMaster/gamecontrollerdb.txt /usr/share/sdl2-gamecontrollerdb/gamecontrollerdb.txt \
         /usr/share/gamecontrollerdb.txt; do
    if [ -f "$f" ]; then export SDL_GAMECONTROLLERCONFIG_FILE="$f"; break; fi
done
{
    echo "== Biing! on $(date)"
    uname -a
    ldd --version 2>&1 | head -1
    echo "WAYLAND_DISPLAY=$WAYLAND_DISPLAY XDG_RUNTIME_DIR=$XDG_RUNTIME_DIR SDL_VIDEODRIVER=$SDL_VIDEODRIVER"
    echo "controller db: ${SDL_GAMECONTROLLERCONFIG_FILE:-none}"
    ls /dev/dri 2>&1 | head -3
} > log.txt 2>&1
chmod +x ./biing 2>/dev/null
if [ -x ./biing ]; then ./biing game >> log.txt 2>&1
else /lib/ld-linux-aarch64.so.1 ./biing game >> log.txt 2>&1; fi # a card whose file system keeps no execute bit
