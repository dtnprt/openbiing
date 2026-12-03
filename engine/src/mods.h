/* Replacement pictures from the player's own folder game/mods: images/NNNN.png in place of the numbered game image,
 * as biing-export writes them. This stage takes pictures of the original size and shows them in the game's 256
 * colours: a pixel whose colour is unchanged keeps its index, any other gets the nearest colour. Only the window
 * build loads them; the game's files, headless pictures and saved games are not touched. */
#ifndef BIING_MODS_H
#define BIING_MODS_H

#include "assets.h"

#define MODS_DIR "mods"

/* Replaces img's pixels if dir/images/NNNN.png exists. 1 replaced, 0 no file, -1 a file that cannot be used (logged);
 * img is unchanged unless 1. Alpha below one half is a gap of a run-length image and colour 0 of a transparent one;
 * in an opaque image it leaves the original pixel. */
int mods_apply(const Game *g, const char *dir, Image *img);

#endif
