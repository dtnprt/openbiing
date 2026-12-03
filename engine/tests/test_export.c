/* The asset export on a synthetic game folder made here: no game files. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "export.h"

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

static char root[1024];

static const char *at(const char *rel) {
    static char path[1200];
    snprintf(path, sizeof path, "%s/%s", root, rel);
    return path;
}

static void put(const char *rel, const void *data, size_t n) {
    CHECK(SDL_SaveFile(at(rel), data, n));
}

static int find(const uint8_t *d, size_t n, const void *what, size_t len) {
    for (size_t i = 0; i + len <= n; i++)
        if (!memcmp(d + i, what, len)) return (int)i;
    return -1;
}

static void forget(const char *dir) {
    int n = 0;
    char **list = SDL_GlobDirectory(dir, NULL, 0, &n);
    for (int i = n - 1; list && i >= 0; i--) { /* children come after their folders */
        char path[1500];
        snprintf(path, sizeof path, "%s/%s", dir, list[i]);
        SDL_RemovePath(path);
    }
    SDL_free(list);
    SDL_RemovePath(dir);
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    forget(argv[1]);
    snprintf(root, sizeof root, "%s/game", argv[1]);
    CHECK(SDL_CreateDirectory(at("DATA/0/0")) && SDL_CreateDirectory(at("DATA/L")) && SDL_CreateDirectory(at("DATA/N")));
    static uint8_t pal[768], ixy[16000];
    pal[3] = 10, pal[4] = 20, pal[5] = 30;
    /* image 1: 3 x 2 at (7, 9), raw with colour 0 transparent (IXY: w, h, x, y big-endian) */
    const uint8_t entry[8] = {0, 3, 0, 2, 0, 7, 0, 9};
    memcpy(ixy + 8, entry, 8);
    const uint8_t image[10] = {0x00, 0x40, 0, 0, 1, 0, 1, 0, 1, 0}; /* flag word, two bytes, pixels */
    put("BIPRO.EXE", "x", 1);
    put("DATA/COL", pal, sizeof pal);
    put("DATA/IXY", ixy, sizeof ixy);
    put("DATA/0/0/1", image, sizeof image);
    /* a sprite of 2 x 1 without a palette, colour 0 transparent */
    const uint8_t sprite[14] = {0x80, 0, 0, 1, 0, 2, 0, 1, 0, 4, 0, 5, 3, 0};
    put("DATA/N/100", sprite, sizeof sprite);

    char out[1100];
    snprintf(out, sizeof out, "%s/out", argv[1]);
    ExportCount n;
    CHECK(export_assets(root, out, &n) == 0);
    CHECK(n.images == 1 && n.sprites == 1);
    CHECK(n.failed == 8); /* the fonts this folder does not have */
    CHECK(export_assets(root, out, &n) == -1); /* never over an existing export */
    CHECK(export_assets(root, at("export"), &n) == -1); /* nor into the game */

    char path[1200];
    size_t len;
    snprintf(path, sizeof path, "%s/images/0001.png", out);
    uint8_t *png = SDL_LoadFile(path, &len);
    CHECK(png && len > 800 && !memcmp(png, "\x89PNG\r\n\x1a\n", 8));
    CHECK(png[19] == 3 && png[23] == 2 && png[24] == 8 && png[25] == 3); /* width, height, 8-bit palette */
    int plte = find(png, len, "PLTE", 4);
    CHECK(plte > 0 && png[plte + 7] == 10 && png[plte + 8] == 20 && png[plte + 9] == 30);
    CHECK(find(png, len, "tRNS", 4) > 0);
    const uint8_t rows[8] = {0, 1, 0, 1, 0, 0, 1, 0}; /* filter byte, then the indices */
    CHECK(find(png, len, rows, sizeof rows) > 0);
    /* the CRC of the empty end chunk is a constant of the format */
    CHECK(!memcmp(png + len - 8, "IEND\xae\x42\x60\x82", 8));
    SDL_free(png);
    snprintf(path, sizeof path, "%s/manifest.csv", out);
    char *list = SDL_LoadFile(path, &len);
    CHECK(list && strstr(list, "images/0001.png,DATA/0/0/1,3,2,7,9,0,game\n"));
    CHECK(strstr(list, "sprites/N/100.png,DATA/N/100,2,1,4,5,0,grey (none known)\n"));
    SDL_free(list);
    return 0;
}
