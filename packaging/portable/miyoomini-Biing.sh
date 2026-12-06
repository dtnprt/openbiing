#!/bin/sh
# Biing! (engine) for OnionOS on the Miyoo Mini / Mini Plus: copy "Biing.sh" and the folder "Biing" into Roms/PORTS on
# the card (Games > Ports; if it is not listed there, put Biing.sh into Roms/PORTS/Shortcuts), put your game folder into Biing/game. Buttons: D-pad selects, A = left click,
# Y or Select = right click, B = left click, Menu = leave.
HERE="$(cd "$(dirname "$0")" && pwd)"
# the folder Biing: next to this file, one level up (this file in Roms/PORTS/Shortcuts), or in the usual places
for d in "$HERE/Biing" "$HERE/../Biing" "/mnt/SDCARD/Roms/PORTS/Biing" "/mnt/SDCARD/Roms/PORTS/Games/Biing"; do
    if [ -x "$d/biing" ] || [ -f "$d/biing" ]; then cd "$d" && break; fi
done
[ -f ./biing ] || exit 1
# the firmware's SDL2 (patched for the screen) first
export LD_LIBRARY_PATH=/mnt/SDCARD/miyoo/lib:/config/lib:/customer/lib:$LD_LIBRARY_PATH
export SDL_VIDEODRIVER=mmiyoo SDL_AUDIODRIVER=mmiyoo
{
    echo "== Biing! on $(date)"
    uname -a
    ls /mnt/SDCARD/miyoo/lib 2>&1 | head -20
    free -m 2>&1 | head -3
} > log.txt 2>&1
chmod +x ./biing 2>/dev/null
./biing game >> log.txt 2>&1
