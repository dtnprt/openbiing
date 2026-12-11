/* Replacement pictures, on synthetic images: no game files. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hires.h"
#include "mods.h"
#include "png.h"
#include "zip_fixture.h"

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
    Image img = {7, 4, 1, 0, 0, IMG_RLE, px, mask, NULL, 0, NULL, 0, 0};
    snprintf(path, sizeof path, "%s/0007.png", dir);
    SDL_RemovePath(path);
    CHECK(mods_apply(&g, argv[1], NULL, &img) == 0); /* no file */

    /* pixel 0 unchanged keeps index 2 (not its twin 1); pixel 1 becomes a near blue; pixel 2 a gap; pixel 3 filled */
    const uint8_t rgba[16] = {200, 0, 0, 255, 10, 5, 190, 255, 0, 0, 0, 0, 0, 0, 0, 255};
    CHECK(!png_write_rgba(path, 4, 1, rgba));
    CHECK(mods_apply(&g, argv[1], NULL, &img) == 1);
    CHECK(px[0] == 2 && px[1] == 4 && px[3] == 0);
    CHECK(mask[0] && mask[1] && !mask[2] && mask[3]); /* colour 0 inside a run-length image is a colour */

    /* colour 0 is transparent in a keyed image: opaque black must take another index, transparency takes 0 */
    uint8_t kp[4] = {3, 3, 3, 3};
    Image keyed = {7, 4, 1, 0, 0, IMG_RAW_40, kp, NULL, NULL, 0, NULL, 0, 0};
    CHECK(mods_apply(&g, argv[1], NULL, &keyed) == 1);
    CHECK(kp[0] == 1 && kp[1] == 4 && kp[2] == 0 && kp[3] != 0);

    /* an opaque image keeps its pixel under transparency */
    uint8_t op[4] = {3, 3, 3, 3};
    Image opaque = {7, 4, 1, 0, 0, IMG_RAW, op, NULL, NULL, 0, NULL, 0, 0};
    CHECK(mods_apply(&g, argv[1], NULL, &opaque) == 1 && op[2] == 3 && op[3] == 0);

    /* a palette picture works the same way */
    const uint8_t ix[4] = {3, 3, 1, 4};
    CHECK(!png_write_indexed(path, 4, 1, ix, g.palette, 1));
    uint8_t ip[4] = {1, 3, 2, 1}, im[4] = {1, 1, 1, 1};
    Image from = {7, 4, 1, 0, 0, IMG_RLE, ip, im, NULL, 0, NULL, 0, 0};
    CHECK(mods_apply(&g, argv[1], NULL, &from) == 1 && ip[0] == 3 && ip[1] == 3 && !im[2] && ip[3] == 4);

    /* twice the size: the larger picture is kept, its blocks' averages go into the buffer's picture */
    static uint8_t large[8 * 2 * 4];
    for (int i = 0; i < 16; i++) memcpy(large + 4 * i, i % 8 < 4 ? (const uint8_t[]){200, 0, 0, 255} : (const uint8_t[]){0, 200, 0, 255}, 4);
    large[0] = 190; /* a detail only the larger picture keeps */
    CHECK(!png_write_rgba(path, 8, 2, large));
    uint8_t lp[4] = {2, 2, 2, 2};
    Image big = {7, 4, 1, 0, 0, IMG_RAW, lp, NULL, NULL, 0, NULL, 0, 0};
    CHECK(mods_apply(&g, argv[1], NULL, &big) == 1 && big.hik == 2 && big.hi);
    CHECK(lp[1] == 2 && lp[2] == 3 && lp[3] == 3 && big.hi[0] == 0xFFBE0000u && big.hi[1] == 0xFFC80000u);

    /* in the window: where the buffer still shows the picture it is replaced, what was drawn over it stays */
    static Surface frame;
    frame.w = 4, frame.h = 1;
    memcpy(frame.px, lp, 4);
    static HiLayer layer;
    hires_note(&layer, &big, 0, 0);
    hires_note(&layer, &big, 0, 0);
    CHECK(layer.n == 1 && hires_scale(&layer, &frame) == 2);
    frame.px[1] = 4; /* something over it */
    CHECK(hires_scale(&layer, &frame) == 2);
    uint32_t out[16], covered[4] = {0, 0, 0xFF000000u, 0};
    for (int i = 0; i < 16; i++) out[i] = 0x12345678u;
    hires_overlay(&layer, &frame, 0, covered, 2, out);
    CHECK(out[0] == 0xFFBE0000u && out[1] == 0xFFC80000u && out[8] == 0xFFC80000u);
    CHECK(out[2] == 0x12345678u && out[4] == 0x12345678u); /* drawn over; under the menu */
    CHECK(out[6] == 0xFF00C800u && out[15] == 0xFF00C800u);
    memset(frame.px, 4, 4); /* another screen */
    CHECK(hires_scale(&layer, &frame) == 0);
    free(big.hi);
    big.hi = NULL;
    memcpy(frame.px, lp, 4);
    CHECK(hires_scale(&layer, &frame) == 0); /* mods switched off */

    /* a full-width background may be wider: the middle stands for the game's picture, the rest is kept beside it */
    static uint8_t row_px[SCREEN_W], full[(SCREEN_W + 4) * 4];
    memset(row_px, 2, sizeof row_px);
    for (int i = 0; i < SCREEN_W + 4; i++) memcpy(full + 4 * i, (const uint8_t[]){0, 200, 0, 255}, 4);
    full[0] = 7, full[4 * (SCREEN_W + 3)] = 9;
    CHECK(!png_write_rgba(path, SCREEN_W + 4, 1, full));
    Image back = {7, SCREEN_W, 1, 0, 0, IMG_RAW, row_px, NULL, NULL, 0, NULL, 0, 0};
    CHECK(mods_apply(&g, argv[1], NULL, &back) == 1 && back.hik == 1 && back.wide_side == 2);
    CHECK(row_px[0] == 3 && back.hi[0] == 0xFF00C800u && back.wide[0] == 0xFF07C800u);
    CHECK(back.wide[SCREEN_W + 3] == 0xFF09C800u && back.hi[SCREEN_W - 1] == 0xFF00C800u);
    static Surface full_frame;
    full_frame.w = SCREEN_W, full_frame.h = 1;
    memcpy(full_frame.px, row_px, SCREEN_W);
    static HiLayer wider;
    hires_note(&wider, &back, 0, 0);
    CHECK(hires_scale(&wider, &full_frame) == 1 && hires_wide(&wider) && hires_wide(&wider)->img == &back);
    free(back.hi), free(back.wide);

    /* memory: the longest unused large picture goes first, never the one being drawn */
    static Image three[3];
    Image *cache[4] = {&three[0], NULL, &three[1], &three[2]};
    const uint32_t used[4] = {5, 0, 2, 9};
    for (int i = 0; i < 3; i++) three[i] = (Image){i, 4, 1, 0, 0, IMG_RAW, NULL, NULL, calloc(16, 4), 2, NULL, 0, 0};
    CHECK(mods_trim(cache, used, 4, NULL, 192) == 0); /* 3 x 64 bytes fit */
    CHECK(mods_trim(cache, used, 4, NULL, 128) == 1 && three[1].hi_dropped && !three[1].hi && three[0].hi);
    CHECK(mods_trim(cache, used, 4, &three[0], 0) == 1 && three[2].hi_dropped && three[0].hi);
    free(three[0].hi);

    /* from a mod file: the same picture inside images/; with a file, the folder is not looked at */
    const uint8_t blue[16] = {0, 0, 200, 255, 0, 0, 200, 255, 0, 200, 0, 255, 0, 200, 0, 255};
    char png_path[1200], pack_path[1200];
    snprintf(png_path, sizeof png_path, "%s/pack.png", argv[1]);
    snprintf(pack_path, sizeof pack_path, "%s/test.biingmod", argv[1]);
    CHECK(!png_write_rgba(png_path, 4, 1, blue));
    size_t png_n = 0;
    uint8_t *png = SDL_LoadFile(png_path, &png_n);
    CHECK(png);
    ZipFixtureEntry entry = {"images/0009.png", png, (uint32_t)png_n, (uint32_t)png_n, zip_fixture_crc(png, png_n), 0};
    CHECK(!zip_fixture_write(pack_path, &entry, 1, ""));
    SDL_free(png);
    ModPack *pack = modpack_open(pack_path);
    CHECK(pack);
    uint8_t pp[4] = {1, 1, 1, 1};
    Image packed = {9, 4, 1, 0, 0, IMG_RAW, pp, NULL, NULL, 0, NULL, 0, 0};
    CHECK(mods_apply(&g, argv[1], pack, &packed) == 1 && pp[0] == 4 && pp[2] == 3);
    uint8_t fp[4] = {1, 1, 1, 1};
    Image folder_only = {7, 4, 1, 0, 0, IMG_RAW, fp, NULL, NULL, 0, NULL, 0, 0};
    CHECK(mods_apply(&g, argv[1], pack, &folder_only) == 0 && fp[0] == 1);
    modpack_close(pack);
    CHECK(SDL_RemovePath(pack_path) && SDL_RemovePath(png_path));

    /* the wrong size is refused and changes nothing */
    CHECK(!png_write_rgba(path, 3, 2, rgba));
    uint8_t before[4];
    memcpy(before, ip, 4);
    CHECK(mods_apply(&g, argv[1], NULL, &from) == -1 && !memcmp(before, ip, 4));
    CHECK(SDL_RemovePath(path));
    return 0;
}
