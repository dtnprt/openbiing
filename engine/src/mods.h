/* Replacement pictures from the player's own folder game/mods: images/NNNN.png in place of the numbered game image,
 * as biing-export writes them, or the same paths inside one mod file game/mods/NAME.biingmod (modpack.h). A picture of the original size is shown in the game's 256 colours; one of two, three
 * or four times the size is kept in true colour for the window (hires.h), and its average stands in the game's buffer. A
 * picture 640 wide may also be wider than that factor: what exceeds it, half on each side, fills the window's borders.
 * In the buffer a pixel whose colour is unchanged keeps its index, any other gets the nearest colour. Only the window
 * build loads them; the game's files, headless pictures and saved games are not touched. */
#ifndef BIING_MODS_H
#define BIING_MODS_H

#include "assets.h"
#include "modpack.h"

#define MODS_DIR "mods"

/* Replaces img's pixels (and sets hi) if images/NNNN.png exists in pack, or without a pack in the folder dir. 1 replaced, 0 no file, -1 a file that cannot be used (logged);
 * img is unchanged unless 1. Alpha below one half is a gap of a run-length image and colour 0 of a transparent one;
 * in an opaque image it leaves the original pixel. */
int mods_apply(const Game *g, const char *dir, ModPack *pack, Image *img);

/* The memory the larger pictures of a cache may take. */
#define MODS_BUDGET ((size_t)192 << 20)

/* Frees larger pictures, those with the smallest used[] first and never keep's, until the cache's take at most limit
 * bytes; they are marked hi_dropped. Returns how many were freed. */
int mods_trim(Image *const *cache, const uint32_t *used, int n, const Image *keep, size_t limit);

#endif
