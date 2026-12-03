#include "mods.h"

#include <SDL3/SDL.h>
#include <stdio.h>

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

int mods_apply(const Game *g, const char *dir, Image *img) {
    char path[1400];
    snprintf(path, sizeof path, "%s/images/%04d.png", dir, img->index);
    if (!SDL_GetPathInfo(path, NULL)) return 0;
    SDL_Surface *file = SDL_LoadPNG(path);
    SDL_Surface *s = file ? SDL_ConvertSurface(file, SDL_PIXELFORMAT_RGBA32) : NULL;
    SDL_DestroySurface(file);
    if (!s) {
        SDL_Log("mod %s: %s", path, SDL_GetError());
        return -1;
    }
    if (s->w != img->w || s->h != img->h) {
        SDL_Log("mod %s: %dx%d, the game's image is %dx%d (other sizes are not supported yet)", path, s->w, s->h,
                img->w, img->h);
        SDL_DestroySurface(s);
        return -1;
    }
    int keyed = img->flags == IMG_RAW_40; /* colour 0 transparent */
    for (int y = 0; y < img->h; y++) {
        const uint8_t *p = (const uint8_t *)s->pixels + (size_t)y * (size_t)s->pitch;
        for (int x = 0; x < img->w; x++, p += 4) {
            size_t k = (size_t)y * (size_t)img->w + (size_t)x;
            int opaque = p[3] >= 128;
            if (img->mask) img->mask[k] = (uint8_t)opaque;
            if (opaque) img->px[k] = index_of(g->palette, p, img->px[k], keyed);
            else if (keyed) img->px[k] = 0;
        }
    }
    SDL_DestroySurface(s);
    return 1;
}
