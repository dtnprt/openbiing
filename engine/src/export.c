#include "export.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets.h"
#include "intro.h"
#include "intro_bint.h"
#include "png.h"

typedef struct {
    Game game;
    const char *out;
    FILE *manifest;
    ExportCount *n;
} Export;

static void failed(Export *e, const char *what, const char *why) {
    fprintf(stderr, "[FAIL] %s: %s\n", what, why);
    e->n->failed++;
}

static int folder(const Export *e, const char *rel) {
    char path[1200];
    snprintf(path, sizeof path, "%s/%s", e->out, rel);
    if (SDL_CreateDirectory(path)) return 0;
    fprintf(stderr, "[FAIL] %s: %s\n", path, SDL_GetError());
    return -1;
}

static void row(Export *e, const char *file, const char *source, int w, int h, int x, int y, int transparent,
                const char *palette) {
    fprintf(e->manifest, "%s,%s,%d,%d,%d,%d,%d,%s\n", file, source, w, h, x, y, transparent, palette);
}

static int indexed(Export *e, const char *file, int w, int h, const uint8_t *px, const uint8_t *pal, int transparent) {
    char path[1200];
    snprintf(path, sizeof path, "%s/%s", e->out, file);
    if (!png_write_indexed(path, w, h, px, pal, transparent)) return 0;
    failed(e, file, "cannot write");
    return -1;
}

/* ---- the numbered images (DATA/<a>/<b>/<c>, places and sizes from DATA/IXY) -------------------------------- */

/* An RLE image has gaps beside its colours: they become a palette index no span uses, so that every index stays; 
 * an image that uses all 256 is written as RGBA. */
static void image(Export *e, int i) {
    Image img;
    char file[64], source[32];
    snprintf(file, sizeof file, "images/%04d.png", i);
    if (image_load(&e->game, i, &img)) {
        failed(e, file, asset_error());
        return;
    }
    image_rel_path(i, source, sizeof source);
    size_t n = (size_t)img.w * (size_t)img.h;
    int transparent = img.flags == IMG_RAW_40 ? 0 : -1, rgba = 0;
    if (img.flags == IMG_RLE && img.mask) {
        int used[256] = {0}, gaps = 0;
        for (size_t k = 0; k < n; k++)
            if (img.mask[k]) used[img.px[k]] = 1;
            else gaps = 1;
        if (gaps) {
            for (transparent = 0; transparent < 256 && used[transparent]; transparent++) {}
            if (transparent == 256) rgba = 1, transparent = -1;
            else
                for (size_t k = 0; k < n; k++)
                    if (!img.mask[k]) img.px[k] = (uint8_t)transparent;
        }
    }
    int rc;
    if (rgba) {
        uint8_t *q = malloc(4 * n);
        char path[1200];
        snprintf(path, sizeof path, "%s/%s", e->out, file);
        for (size_t k = 0; q && k < n; k++) {
            memcpy(q + 4 * k, e->game.palette + 3 * img.px[k], 3);
            q[4 * k + 3] = img.mask[k] ? 255 : 0;
        }
        rc = q ? png_write_rgba(path, img.w, img.h, q) : -1;
        if (rc) failed(e, file, "cannot write");
        free(q);
    } else rc = indexed(e, file, img.w, img.h, img.px, e->game.palette, transparent);
    if (!rc) {
        row(e, file, source, img.w, img.h, img.x, img.y, transparent, rgba ? "rgba" : "game");
        e->n->images++;
    }
    image_free(&img);
}

/* ---- the start programs' sprites with header (DATA/L, DATA/N) --------------------------------------------- */

static void grey(uint8_t pal[768]) {
    for (int i = 0; i < 768; i++) pal[i] = (uint8_t)(i / 3);
}

/* a sprite without a palette of its own is shown with its group's first picture's (DATA/N/<c>00, DATA/L/I00) */
static const char *borrowed(Export *e, const char *dir, const char *name, uint8_t pal[768]) {
    static char source[32];
    char first[16], path[1200];
    if (!strcmp(dir, "L")) snprintf(first, sizeof first, "I00");
    else snprintf(first, sizeof first, "%c00", name[0]);
    snprintf(path, sizeof path, "%s/DATA/%s/%s", e->game.root, dir, first);
    HSprite s;
    if (strcmp(first, name) && !hsprite_load(&s, path)) {
        int n = s.pal_n;
        if (n) {
            memset(pal, 0, 768);
            memcpy(pal, s.pal, (size_t)n * 3);
        }
        hsprite_free(&s);
        if (n) {
            snprintf(source, sizeof source, "of DATA/%s/%s", dir, first);
            return source;
        }
    }
    grey(pal);
    return "grey (none known)";
}

static void sprite(Export *e, const char *dir, const char *name, const Blob *b) {
    char file[300], source[300];
    snprintf(file, sizeof file, "sprites/%s/%s.png", dir, name);
    snprintf(source, sizeof source, "DATA/%s/%s", dir, name);
    HSprite s;
    if (hsprite_parse(&s, b->data, b->size)) {
        failed(e, source, asset_error());
        return;
    }
    uint8_t pal[768] = {0};
    const char *from = "own";
    if (s.pal_n) memcpy(pal, s.pal, (size_t)s.pal_n * 3);
    else from = borrowed(e, dir, name, pal);
    int plane_order = !strcmp(dir, "L") && s.pal_n != 256; /* plane 0 in bit 7, 32 colours (intro_relo.c) */
    if (plane_order)
        for (size_t k = 0; k < (size_t)s.w * (size_t)s.h; k++) s.px[k] = intro_bitrev(s.px[k]) & 0x1F;
    int transparent = plane_order || s.flags & 0x8000 ? 0 : -1;
    if (s.w && s.h && !indexed(e, file, s.w, s.h, s.px, pal, transparent)) {
        row(e, file, source, s.w, s.h, s.x, s.y, transparent, from);
        e->n->sprites++;
    }
    hsprite_free(&s);
}

/* DATA/N/001 and 002 are IFF pictures of 640 x 400; 011 and 012 the animations drawn over them, frame on frame */
static void animation(Export *e, const char *picture, const char *anim, int wide) {
    char path[1200], file[300], source[64];
    Blob b = {0}, a = {0};
    static uint8_t buf[640 * 440];
    uint8_t pal[768] = {0};
    snprintf(path, sizeof path, "%s/DATA/N/%s", e->game.root, picture);
    memset(buf, 0, sizeof buf);
    if (blob_read(path, &b)) return; /* an edition without it */
    snprintf(source, sizeof source, "DATA/N/%s", picture);
    if (bint_pbm_decode(b.data, b.size, buf + 20 * 640, pal)) {
        failed(e, source, asset_error());
        blob_free(&b);
        return;
    }
    snprintf(file, sizeof file, "pictures/N%s.png", picture);
    if (!indexed(e, file, 640, 400, buf + 20 * 640, pal, -1)) {
        row(e, file, source, 640, 400, 0, 20, -1, "own");
        e->n->pictures++;
    }
    blob_free(&b);
    snprintf(path, sizeof path, "%s/DATA/N/%s", e->game.root, anim);
    if (blob_read(path, &a)) return;
    BintPhas p;
    snprintf(source, sizeof source, "DATA/N/%s", anim);
    snprintf(file, sizeof file, "animations/N%s", anim);
    if (bint_phas_parse(&p, a.data, a.size, wide)) failed(e, source, asset_error());
    else if (!folder(e, file))
        for (int k = 0; k < p.count; k++) {
            bint_phas_draw(&p, k, buf, 20, 440);
            snprintf(file, sizeof file, "animations/N%s/%04d.png", anim, k);
            if (!indexed(e, file, 640, 400, buf + 20 * 640, pal, -1)) {
                row(e, file, source, 640, 400, 0, 20, -1, picture);
                e->n->frames++;
            }
        }
    blob_free(&a);
}

static int by_name(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static void sprites(Export *e, const char *dir) {
    char path[1200], rel[32];
    snprintf(path, sizeof path, "%s/DATA/%s", e->game.root, dir);
    int count = 0;
    char **names = SDL_GlobDirectory(path, NULL, 0, &count);
    if (!names) {
        failed(e, path, SDL_GetError());
        return;
    }
    qsort(names, (size_t)count, sizeof *names, by_name);
    snprintf(rel, sizeof rel, "sprites/%s", dir);
    if (!folder(e, rel))
        for (int i = 0; i < count; i++) {
            /* files with an extension are music and fonts, N/801 is the tile map */
            if (strchr(names[i], '.') || strchr(names[i], '/') || (!strcmp(dir, "N") && !strcmp(names[i], "801")))
                continue;
            char file[1500];
            snprintf(file, sizeof file, "%s/%s", path, names[i]);
            Blob b;
            if (blob_read(file, &b)) {
                failed(e, file, asset_error());
                continue;
            }
            /* the IFF pictures and their animations are written by animation() */
            if (b.size < 4 || (memcmp(b.data, "FORM", 4) && memcmp(b.data, "PHAS", 4))) sprite(e, dir, names[i], &b);
            blob_free(&b);
        }
    SDL_free(names);
}

/* ---- fonts ------------------------------------------------------------------------------------------------- */

static void font(Export *e, const char *name) {
    char path[1200], file[64], source[64];
    snprintf(source, sizeof source, "DATA/%s", name);
    game_path(&e->game, source, path, sizeof path);
    Font f;
    if (font_load(&f, path)) {
        failed(e, source, asset_error());
        return;
    }
    int cell = 1;
    for (int s = 0; s < 128; s++)
        if (f.glyph[s] && f.width[s] > cell) cell = f.width[s];
    int w = 16 * cell, h = 8 * f.height;
    uint8_t *sheet = calloc((size_t)w * (size_t)h, 1);
    const char *base = strrchr(name, '/') ? strrchr(name, '/') + 1 : name;
    snprintf(file, sizeof file, "fonts/%.*s.png", (int)strcspn(base, "."), base);
    if (!sheet) failed(e, file, "out of memory");
    else {
        for (int s = 0; s < 128; s++)
            for (int y = 0; f.glyph[s] && y < f.height; y++)
                memcpy(sheet + (size_t)((s / 16) * f.height + y) * (size_t)w + (size_t)(s % 16) * (size_t)cell,
                       f.glyph[s] + (size_t)y * (size_t)f.width[s], (size_t)f.width[s]);
        if (!indexed(e, file, w, h, sheet, e->game.palette, 0)) {
            row(e, file, source, w, h, cell, f.height, 0, "game"); /* x, y: the cell's size */
            e->n->fonts++;
        }
    }
    free(sheet);
    font_free(&f);
}

/* ------------------------------------------------------------------------------------------------------------ */

static int inside(const char *dir, const char *root) {
    size_t n = strlen(root);
    while (n > 1 && (root[n - 1] == '/' || root[n - 1] == '\\')) n--;
    return !strncmp(dir, root, n) && (dir[n] == 0 || dir[n] == '/' || dir[n] == '\\');
}

int export_assets(const char *game, const char *out, ExportCount *count) {
    static Export e;
    memset(&e, 0, sizeof e);
    memset(count, 0, sizeof *count);
    e.out = out, e.n = count;
    if (game_open(&e.game, game)) {
        fprintf(stderr, "[FAIL] %s\n", asset_error());
        return -1;
    }
    int there = 0;
    SDL_PathInfo info;
    if (SDL_GetPathInfo(out, &info)) {
        char **list = info.type == SDL_PATHTYPE_DIRECTORY ? SDL_GlobDirectory(out, NULL, 0, &there) : NULL;
        if (!list || there) {
            fprintf(stderr, "[FAIL] %s exists and is not an empty folder\n", out);
            SDL_free(list);
            return -1;
        }
        SDL_free(list);
    }
    if (inside(out, game)) { /* compared as written: a safeguard against the obvious slip */
        fprintf(stderr, "[FAIL] the export does not go into the game folder\n");
        return -1;
    }
    if (folder(&e, "images") || folder(&e, "pictures") || folder(&e, "animations") || folder(&e, "fonts")) return -1;
    char path[1200];
    snprintf(path, sizeof path, "%s/manifest.csv", out);
    e.manifest = fopen(path, "wb");
    if (!e.manifest) {
        fprintf(stderr, "[FAIL] cannot write %s\n", path);
        return -1;
    }
    fprintf(e.manifest, "file,source,width,height,x,y,transparent_index,palette\n");
    for (int i = 0; i < IXY_COUNT; i++)
        if (e.game.ixy[i].w) image(&e, i);
    sprites(&e, "L");
    sprites(&e, "N");
    animation(&e, "001", "011", 1);
    animation(&e, "002", "012", 0);
    static const char *fonts[] = {"KU.FNT", "XFONT3.FNT", "ZEI1.FNT", "ZEI2.FNT", "ZEI3.FNT", "ZEI4.FNT", "ZEI5.FNT",
                                  "N/BI2PC.FNT"};
    for (size_t k = 0; k < sizeof fonts / sizeof *fonts; k++) font(&e, fonts[k]);
    int bad = ferror(e.manifest);
    if (fclose(e.manifest) || bad) {
        fprintf(stderr, "[FAIL] cannot write %s\n", path);
        return -1;
    }
    return 0;
}
