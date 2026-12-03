/* Replacement pictures, on synthetic images: no game files. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mods.h"
#include "png.h"

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

int main(int argc, char **argv) {
    CHECK(argc == 2);
    char dir[1100], path[1200];
    snprintf(dir, sizeof dir, "%s/images", argv[1]);
    CHECK(SDL_CreateDirectory(dir));
    static Game g;
    /* 1 and 2 show the same colour; 3 and 4 differ */
    const uint8_t colours[5][3] = {{0, 0, 0}, {200, 0, 0}, {200, 0, 0}, {0, 200, 0}, {0, 0, 200}};
    memset(g.palette, 99, sizeof g.palette);
    memcpy(g.palette, colours, sizeof colours);

    uint8_t px[4] = {2, 3, 3, 4}, mask[4] = {1, 1, 1, 0};
    Image img = {7, 4, 1, 0, 0, IMG_RLE, px, mask};
    snprintf(path, sizeof path, "%s/0007.png", dir);
    SDL_RemovePath(path);
    CHECK(mods_apply(&g, argv[1], &img) == 0); /* no file */

    /* pixel 0 unchanged keeps index 2 (not its twin 1); pixel 1 becomes a near blue; pixel 2 a gap; pixel 3 filled */
    const uint8_t rgba[16] = {200, 0, 0, 255, 10, 5, 190, 255, 0, 0, 0, 0, 0, 0, 0, 255};
    CHECK(!png_write_rgba(path, 4, 1, rgba));
    CHECK(mods_apply(&g, argv[1], &img) == 1);
    CHECK(px[0] == 2 && px[1] == 4 && px[3] == 0);
    CHECK(mask[0] && mask[1] && !mask[2] && mask[3]); /* colour 0 inside a run-length image is a colour */

    /* colour 0 is transparent in a keyed image: opaque black must take another index, transparency takes 0 */
    uint8_t kp[4] = {3, 3, 3, 3};
    Image keyed = {7, 4, 1, 0, 0, IMG_RAW_40, kp, NULL};
    CHECK(mods_apply(&g, argv[1], &keyed) == 1);
    CHECK(kp[0] == 1 && kp[1] == 4 && kp[2] == 0 && kp[3] != 0);

    /* an opaque image keeps its pixel under transparency */
    uint8_t op[4] = {3, 3, 3, 3};
    Image opaque = {7, 4, 1, 0, 0, IMG_RAW, op, NULL};
    CHECK(mods_apply(&g, argv[1], &opaque) == 1 && op[2] == 3 && op[3] == 0);

    /* a palette picture works the same way */
    const uint8_t ix[4] = {3, 3, 1, 4};
    CHECK(!png_write_indexed(path, 4, 1, ix, g.palette, 1));
    uint8_t ip[4] = {1, 3, 2, 1}, im[4] = {1, 1, 1, 1};
    Image from = {7, 4, 1, 0, 0, IMG_RLE, ip, im};
    CHECK(mods_apply(&g, argv[1], &from) == 1 && ip[0] == 3 && ip[1] == 3 && !im[2] && ip[3] == 4);

    /* the wrong size is refused and changes nothing */
    CHECK(!png_write_rgba(path, 2, 2, rgba));
    uint8_t before[4];
    memcpy(before, ip, 4);
    CHECK(mods_apply(&g, argv[1], &from) == -1 && !memcmp(before, ip, 4));
    CHECK(SDL_RemovePath(path));
    return 0;
}
