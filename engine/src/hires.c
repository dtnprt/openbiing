#include "hires.h"

#include <string.h>

void hires_note(HiLayer *l, const Image *img, int x, int y) {
    if (!img || !img->hi) return;
    int i = 0;
    while (i < l->n && !(l->place[i].img == img && l->place[i].x == x && l->place[i].y == y)) i++;
    if (i == l->n && l->n == HIRES_PLACES) i = 0; /* full: the oldest goes */
    if (i < l->n) {
        memmove(l->place + i, l->place + i + 1, (size_t)(l->n - i - 1) * sizeof *l->place);
        l->n--;
    }
    l->place[l->n++] = (HiPlace){img, x, y};
    memset(l->shown, 0, sizeof l->shown);
}

/* whether the buffer still shows the picture's pixel (col, row) */
static int shows(const Surface *f, const HiPlace *p, int col, int row) {
    const Image *img = p->img;
    int x = p->x + col, y = p->y + row;
    if (x < 0 || y < 0 || x >= f->w || y >= f->h) return 0;
    size_t k = (size_t)row * (size_t)img->w + (size_t)col;
    if (img->flags == IMG_RLE ? img->mask && !img->mask[k] : img->flags == IMG_RAW_40 && !img->px[k]) return 0;
    return f->px[(size_t)y * (size_t)f->w + (size_t)x] == img->px[k];
}

static int opaque(const Image *img, size_t k) {
    return img->flags == IMG_RLE ? !img->mask || img->mask[k] : img->flags != IMG_RAW_40 || img->px[k];
}

static int on_screen(const Surface *f, const HiPlace *p) {
    const Image *img = p->img;
    int step = (long)img->w * img->h > 4096 ? 4 : 1, all = 0, same = 0;
    for (int row = 0; row < img->h; row += step)
        for (int col = 0; col < img->w; col += step) {
            if (!opaque(img, (size_t)row * (size_t)img->w + (size_t)col)) continue;
            all++;
            same += shows(f, p, col, row);
        }
    return all && 3 * same >= all;
}

int hires_scale(HiLayer *l, const Surface *frame) {
    int k = 0;
    for (int i = 0; i < l->n; i++) {
        l->shown[i] = l->place[i].img->hi && on_screen(frame, &l->place[i]);
        if (l->shown[i] && l->place[i].img->hik > k) k = l->place[i].img->hik;
    }
    return k > HIRES_MAX ? HIRES_MAX : k;
}

const HiPlace *hires_wide(const HiLayer *l) {
    for (int i = l->n - 1; i >= 0; i--)
        if (l->shown[i] && l->place[i].img->wide && !l->place[i].x) return &l->place[i];
    return NULL;
}

static uint32_t over(uint32_t top, uint32_t under) {
    uint32_t a = top >> 24;
    if (a == 255) return top;
    uint32_t out = 0xFF000000u;
    for (int s = 0; s < 24; s += 8)
        out |= (((top >> s & 255) * a + (under >> s & 255) * (255 - a) + 127) / 255) << s;
    return out;
}

void hires_overlay(const HiLayer *l, const Surface *frame, int top, const uint32_t *covered, int k, uint32_t *out) {
    size_t wide = (size_t)frame->w * (size_t)k;
    for (int i = 0; i < l->n; i++) { /* oldest first: what was drawn later wins */
        if (!l->shown[i]) continue;
        const HiPlace *p = &l->place[i];
        const Image *img = p->img;
        int m = img->hik;
        for (int row = 0; row < img->h; row++)
            for (int col = 0; col < img->w; col++) {
                if (!shows(frame, p, col, row)) continue;
                int x = p->x + col, y = p->y + row + top;
                if (covered && covered[(size_t)y * (size_t)frame->w + (size_t)x]) continue;
                for (int j = 0; j < k; j++) {
                    const uint32_t *src = img->hi + (size_t)(row * m + j * m / k) * (size_t)(img->w * m) + (size_t)col * m;
                    uint32_t *dst = out + (size_t)(y * k + j) * wide + (size_t)x * k;
                    for (int n = 0; n < k; n++) dst[n] = over(src[n * m / k], dst[n]);
                }
            }
    }
}
