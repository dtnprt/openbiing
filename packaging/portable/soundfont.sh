#!/bin/bash
# Puts the free General MIDI SoundFont TimGM6mb (GPL-2, packaging/soundfont) into a package folder:
#   packaging/portable/soundfont.sh <folder>   ->   <folder>/default.sf2 and its license files
# The engine looks for it as soundfont/default.sf2 next to the program (engine/src/midi_sf2.c), after the player's own.
set -euo pipefail
cd "$(dirname "$0")/../.."
SHA=c5378b62028c920cb11e4803327983fee2f2cdff5dc89c708e39da417e51c854
URL=https://raw.githubusercontent.com/musescore/musescore-old/90c33ef9d87b3f5ff92efd3b07d89eb455fb1fef/mscore/share/sound/TimGM6mb.sf2
DL=${DL:-$PWD/extracted/portable/dl}
F=$DL/TimGM6mb.sf2
mkdir -p "$DL" "$1"
if [ ! -f "$F" ]; then curl -sSfL -o "$F.part" "$URL" && mv "$F.part" "$F"; fi
if command -v sha256sum >/dev/null; then echo "$SHA  $F" | sha256sum --check --quiet; else echo "$SHA  $F" | shasum -a 256 --check --quiet; fi
cp "$F" "$1/default.sf2"
cp packaging/soundfont/README.txt packaging/soundfont/TimGM6mb-copyright.txt packaging/soundfont/GPL-2.0.txt "$1/"
