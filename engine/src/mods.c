#include "mods.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>

#include "hires.h"

/* the opaque pixel's index: the one it had if that still shows its colour, else the nearest from first up */
static uint8_t index_of(const uint8_t pal[768], const uint8_t *rgb, uint8_t was, int first) {
    if (was >= first && !SDL_memcmp(pal + 3 * was, rgb, 3)) return was;
    int best = first;
    long far = -1;
    for (int i = first; i < 256; i++) {
        long r = pal[3 * i] - rgb[0], g = pal[3 * i + 1] - rgb[1], b = pal[3 * i + 2] - rgb[2];
        long d = 3 * r * r + 4 * g * g + 2 * b * b; /* the eye's weighting, roughly */
        if (far < 0 || d < far) far = d, best = i;
        if (!d) break;
    }
    return (uint8_t)best;
}

/* the m x m block at (left, top), the colours weighted by their opacity */
static void average(const SDL_Surface *s, int left, int top, int m, uint8_t out[4]) {
    unsigned sum[3] = {0}, alpha = 0;
    for (int j = 0; j < m; j++) {
        const uint8_t *p = (const uint8_t *)s->pixels + (size_t)(top + j) * (size_t)s->pitch + (size_t)left * 4;
        for (int i = 0; i < m; i++, p += 4) {
            for (int c = 0; c < 3; c++) sum[c] += (unsigned)p[c] * p[3];
            alpha += p[3];
        }
    }
    for (int c = 0; c < 3; c++) out[c] = (uint8_t)(alpha ? (sum[c] + alpha / 2) / alpha : 0);
    out[3] = (uint8_t)(alpha / (unsigned)(m * m));
}

/* the picture as RGBA, NULL when there is none (*bad 0) or it cannot be used (*bad 1, logged) */
static SDL_Surface *load(const char *dir, ModPack *pack, int index, char *path, size_t path_n, int *bad) {
    SDL_Surface *file = NULL;
    *bad = 0;
    if (pack) {
        snprintf(path, path_n, "images/%04d.png", index);
        if (!modpack_has(pack, path)) return NULL;
        size_t n = 0;
        uint8_t *data = modpack_read(pack, path, &n);
        if (data) file = SDL_LoadPNG_IO(SDL_IOFromConstMem(data, n), true);
        free(data);
    } else {
        snprintf(path, path_n, "%s/images/%04d.png", dir, index);
        if (!SDL_GetPathInfo(path, NULL)) return NULL;
        file = SDL_LoadPNG(path);
    }
    SDL_Surface *s = file ? SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32) : NULL;
    SDL_DestroySurface(file);
    if (!s) {
        SDL_Log("mod %s: %s", path, SDL_GetError());
        *bad = 1;
    }
    return s;
}

int mods_apply(const Game *g, const char *dir, ModPack *pack, Image *img) {
    char path[1400];
    int bad;
    SDL_Surface *s = load(dir, pack, img->index, path, sizeof path, &bad);
    if (!s) return bad ? -1 : 0;
    int m = img->h > 0 ? s->h / img->h : 0;
    int extra = s->w - m * img->w; /* a full-width background may be wider: the rest shows beside the game */
    int fits = m >= 1 && m <= HIRES_MAX && s->h == m * img->h &&
               (!extra || (img->w == SCREEN_W && extra > 0 && !(extra & 1) && extra <= m * SCREEN_W));
    if (!fits) {
        SDL_Log("mod %s: %dx%d, the game's image is %dx%d: only 1 to %d times that size (full-width pictures may be "
                "wider, up to twice, by an even number of columns)",
                path, s->w, s->h, img->w, img->h, HIRES_MAX);
        SDL_DestroySurface(s);
        return -1;
    }
    int side = extra / 2, mw = m * img->w;
    uint32_t *hi = m > 1 || side ? malloc((size_t)mw * (size_t)s->h * sizeof *hi) : NULL;
    uint32_t *wide = side ? malloc((size_t)s->w * (size_t)s->h * sizeof *wide) : NULL;
    if (((m > 1 || side) && !hi) || (side && !wide)) {
        SDL_Log("mod %s: out of memory", path);
        free(hi), free(wide);
        SDL_DestroySurface(s);
        return -1;
    }
    for (int y = 0; hi && y < s->h; y++) {
        const uint8_t *p = (const uint8_t *)s->pixels + (size_t)y * (size_t)s->pitch;
        for (int x = 0; x < s->w; x++, p += 4) {
            uint32_t c = (uint32_t)p[3] << 24 | (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
            if (wide) wide[(size_t)y * (size_t)s->w + (size_t)x] = c;
            if (x >= side && x < side + mw) hi[(size_t)y * (size_t)mw + (size_t)(x - side)] = c;
        }
    }
    int keyed = img->flags == IMG_RAW_40; /* colour 0 transparent */
    for (int y = 0; y < img->h; y++)
        for (int x = 0; x < img->w; x++) {
            size_t k = (size_t)y * (size_t)img->w + (size_t)x;
            uint8_t rgba[4];
            average(s, side + x * m, y * m, m, rgba);
            int opaque = rgba[3] >= 128;
            if (img->mask) img->mask[k] = (uint8_t)opaque;
            if (opaque) img->px[k] = index_of(g->palette, rgba, img->px[k], keyed);
            else if (keyed) img->px[k] = 0;
        }
    free(img->hi), free(img->wide);
    img->hi = hi, img->hik = hi ? m : 0;
    img->wide = wide, img->wide_side = side;
    SDL_DestroySurface(s);
    return 1;
}

static size_t large_bytes(const Image *img) {
    if (!img || !img->hi) return 0;
    size_t m = (size_t)img->hik, h = m * (size_t)img->h, w = m * (size_t)img->w;
    return 4 * h * (w + (img->wide ? w + 2 * (size_t)img->wide_side : 0));
}

int mods_trim(Image *const *cache, const uint32_t *used, int n, const Image *keep, size_t limit) {
    size_t total = 0;
    for (int i = 0; i < n; i++) total += large_bytes(cache[i]);
    int freed = 0;
    while (total > limit) {
        int oldest = -1;
        for (int i = 0; i < n; i++)
            if (large_bytes(cache[i]) && cache[i] != keep && (oldest < 0 || used[i] < used[oldest])) oldest = i;
        if (oldest < 0) break;
        Image *img = cache[oldest];
        total -= large_bytes(img);
        free(img->hi), free(img->wide);
        img->hi = img->wide = NULL;
        img->hik = img->wide_side = 0;
        img->hi_dropped = 1;
        freed++;
    }
    return freed;
}
