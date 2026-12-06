/* The screen layer ("DULOG" in the game): screen scripts, hover, click, the "Hilfe!" strip and the image
 * drawing with hover invalidation. Specified in docs/screens.md, "Per-frame order" to "Click". */
#ifndef BIING_DULOG_H
#define BIING_DULOG_H

#include "gfx.h"
#include "program.h"

#define HOVER_NONE 0
#define HOVER_HELP 0xFFFE

typedef struct Dulog Dulog;
/* Runs a routine of the original by its program offset; the game layer implements the ones it knows. */
typedef void (*RoutineFn)(Dulog *d, uint32_t routine);

typedef struct {
    int x0, y0, x1, y1; /* stored ends are x + width/y + height; touching ends overlap */
} Rect;

struct Dulog {
    const Game *game;
    const Program *prog;
    Surface *screen;
    Image *cache[IXY_COUNT];

    int current; /* screen number set by the game */
    int set_up; /* screen whose setup has run */
    unsigned hovered; /* hotspot id, HOVER_NONE or HOVER_HELP */
    Rect hover_rect; /* last automatic hover bounds; retained across leaves, setup and invalidation */
    int help_enabled, help_shown; /* help_shown: state drawn last, -1 = never */
    uint8_t flags[256]; /* the player flag block that op 8 tests */

    int mouse_x, mouse_y; /* 0-639 x 0-439 */
    int click_pending, click_x, click_y;

    RoutineFn call;
    void *user;
    /* called with the image number before every draw (the blitter's load of the image, docs/screens.md "Image
     * blitter"), for the CD audio's stop on a CD read (sound_resource_read); NULL none */
    void (*load_hook)(void *ctx, int index);
    void *load_ctx;
    /* called with every image just read from the game's files, before it is cached: the window build's replacement
     * pictures (mods.h); NULL none */
    void (*replace_hook)(void *ctx, Image *img);
    void *replace_ctx;
    /* called after every image draw with its buffer position (hires.h); NULL none */
    void (*drawn_hook)(void *ctx, const Image *img, int x, int y);
    void *drawn_ctx;
};

void dulog_init(Dulog *d, const Game *g, const Program *p, Surface *s, RoutineFn call, void *user);
void dulog_free(Dulog *d);

/* Image cache; NULL (and a log line) if the image cannot be loaded. */
const Image *dulog_image(Dulog *d, int index);
/* Reads the cached images again, in place, so that the replace hook's changed answer takes effect with the next
 * drawing; pointers to cached images stay valid. */
void dulog_reload(Dulog *d);
/* The same for one cached image. */
void dulog_reload_image(Dulog *d, int index);
/* Draw image at IXY + (dx, dy); invalidates the hover if it overlaps the retained automatic bounds. */
void dulog_draw(Dulog *d, int index, int dx, int dy);
/* The same without hover invalidation. */
void dulog_draw_quiet(Dulog *d, int index, int dx, int dy);
void dulog_set_screen(Dulog *d, int screen);
/* 0xBE21: no hovered hotspot, rows 400-439 (the "Hilfe!" strip) cleared. */
void dulog_clear_strip(Dulog *d);

/* One pass of the per-frame order: setup, help strip, hover, click, the screen's per-frame routine. */
void dulog_frame(Dulog *d);

/* Hit test of one hotspot record at (x, y): left/top exclusive, right/bottom inclusive. */
int dulog_hit(const Dulog *d, const Record *r, int x, int y);

/* The hotspots a click can reach on the current screen, honouring op 8 and the search order (one that another hotspot
 * covers at its middle is left out), plus the "Hilfe!" strip while it is on. Fills out with up to max and returns how
 * many; a hit is x0 < x <= x1 and y0 < y <= y1 in the frame buffer's 640 x 440 coordinates. */
int dulog_hotspots(const Dulog *d, Rect *out, int max);

#endif
