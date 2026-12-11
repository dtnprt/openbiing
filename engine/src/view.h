/* How the window build places the picture in its window. */
#ifndef BIING_VIEW_H
#define BIING_VIEW_H
#include <stdint.h>

enum {
    VIEW_SLIGHT,   /* without the unused rows, up to 15 % stretched into the free space, undistorted beside a
                    * wider background whose sides fill it (default) */
    VIEW_FIT,      /* without the unused rows, undistorted */
    VIEW_FILL,     /* without the unused rows, over the whole window */
    VIEW_ORIGINAL, /* the whole 640 x 480 display, undistorted */
    VIEW_COUNT
};

#define VIEW_DISPLAY_W 640
#define VIEW_DISPLAY_H 480

/* How the picture is enlarged. */
enum {
    FILTER_SHARP, /* whole-number enlargement, then smoothly to the final size: even, crisp pixels (default) */
    FILTER_EDGES, /* slanted edges rounded first (view_double), then as sharp */
    FILTER_SOFT,  /* smooth only */
    FILTER_PIXEL, /* nearest pixel, as before: uneven at fractional sizes */
    FILTER_COUNT
};
const char *filter_name(int filter);
int filter_parse(const char *name); /* -1 unknown */
/* The whole-number factor of the first step for a picture enlarged by sx, sy: 1 to 4. */
int view_prescale(float sx, float sy);
/* Twice the size by the EPX / Scale2x rule: a corner takes its two neighbours' colour where they agree and the
 * opposite ones do not. No new colours. out holds 4 x w x h pixels. */
void view_double(const uint32_t *in, int w, int h, uint32_t *out);

/* The shown rows of the display, and where they go in a window of w x h pixels. */
typedef struct {
    float src_y, src_h;
    float x, y, w, h;
} ViewLayout;
ViewLayout view_layout(int mode, int w, int h, int src_y, int src_h);
/* window pixels to display coordinates */
void view_to_display(const ViewLayout *l, float *x, float *y);

/* a mode's name in the settings file (menu.h) */
const char *view_name(int mode);
int view_parse(const char *name); /* -1 unknown */
#endif
