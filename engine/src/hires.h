/* Higher-resolution replacement pictures over the game's 640 x 440 buffer (mods.h). The game goes on drawing its own
 * 256-colour pixels; when the window is composed, a pixel that still shows a drawn picture's own colour index at that
 * place is shown from the larger picture instead, and anything drawn over it stays as the game drew it. Nothing is
 * remembered per pixel, so copies and restores of the buffer need no attention. Only pictures drawn through the
 * screen layer are known here; where two indices happen to agree the colour is the same. */
#ifndef BIING_HIRES_H
#define BIING_HIRES_H

#include <stdint.h>

#include "gfx.h"

#define HIRES_MAX 4     /* the largest factor */
#define HIRES_PLACES 128

typedef struct {
    const Image *img; /* its hi and hik are read when composing: a reload may change them */
    int x, y;         /* buffer position */
} HiPlace;

typedef struct {
    HiPlace place[HIRES_PLACES]; /* oldest first */
    int n;
    uint8_t shown[HIRES_PLACES]; /* set by hires_scale */
} HiLayer;

/* A picture was drawn with its top-left corner at x, y; pictures without a larger version are ignored. */
void hires_note(HiLayer *l, const Image *img, int x, int y);
/* The factor needed for the pictures still on screen, 0 if none: a picture counts while a third of it shows. */
int hires_scale(HiLayer *l, const Surface *frame);
/* The wider background among those hires_scale found, the latest drawn; NULL none. */
const HiPlace *hires_wide(const HiLayer *l);
/* Draws them into out, k x the display (640 k x rows k pixels, already filled with the enlarged display), the buffer's
 * row 0 at display row top. covered, if not NULL, is display-sized: a pixel with a non-zero value there (menu,
 * pointer) is left alone. */
void hires_overlay(const HiLayer *l, const Surface *frame, int top, const uint32_t *covered, int k, uint32_t *out);

#endif
