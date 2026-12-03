#include "view.h"

#include <string.h>

#define STRETCH 1.15f

static float smaller(float a, float b) { return a < b ? a : b; }

ViewLayout view_layout(int mode, int w, int h, int src_y, int src_h) {
    if (mode == VIEW_ORIGINAL) src_y = 0, src_h = VIEW_DISPLAY_H;
    float s = smaller((float)w / VIEW_DISPLAY_W, (float)h / (float)src_h);
    float dw = VIEW_DISPLAY_W * s, dh = (float)src_h * s;
    if (mode == VIEW_SLIGHT) dw = smaller((float)w, dw * STRETCH), dh = smaller((float)h, dh * STRETCH);
    if (mode == VIEW_FILL) dw = (float)w, dh = (float)h;
    return (ViewLayout){(float)src_y, (float)src_h, ((float)w - dw) / 2, ((float)h - dh) / 2, dw, dh};
}

void view_to_display(const ViewLayout *l, float *x, float *y) {
    if (l->w <= 0 || l->h <= 0) return;
    *x = (*x - l->x) * VIEW_DISPLAY_W / l->w;
    *y = l->src_y + (*y - l->y) * l->src_h / l->h;
}

static const char *const names[VIEW_COUNT] = {"slight", "fit", "fill", "original"};

const char *view_name(int mode) { return mode >= 0 && mode < VIEW_COUNT ? names[mode] : names[VIEW_SLIGHT]; }

int view_parse(const char *name) {
    for (int i = 0; name && i < VIEW_COUNT; i++)
        if (!strcmp(name, names[i])) return i;
    return -1;
}

static const char *const filters[FILTER_COUNT] = {"sharp", "edges", "soft", "pixel"};

const char *filter_name(int filter) {
    return filter >= 0 && filter < FILTER_COUNT ? filters[filter] : filters[FILTER_SHARP];
}

int filter_parse(const char *name) {
    for (int i = 0; name && i < FILTER_COUNT; i++)
        if (!strcmp(name, filters[i])) return i;
    return -1;
}

int view_prescale(float sx, float sy) {
    float s = sx > sy ? sx : sy;
    int k = (int)s;
    if ((float)k < s - 0.001f) k++;
    return k < 1 ? 1 : k > 4 ? 4 : k;
}

void view_double(const uint32_t *in, int w, int h, uint32_t *out) {
    for (int y = 0; y < h; y++) {
        const uint32_t *row = in + (size_t)y * w, *up = y ? row - w : row, *down = y < h - 1 ? row + w : row;
        uint32_t *o = out + (size_t)y * 4 * w, *n = o + 2 * (size_t)w;
        for (int x = 0; x < w; x++) {
            uint32_t p = row[x], a = up[x], d = down[x], c = row[x ? x - 1 : x], b = row[x < w - 1 ? x + 1 : x];
            o[2 * x] = c == a && c != d && a != b ? a : p;
            o[2 * x + 1] = a == b && a != c && b != d ? b : p;
            n[2 * x] = d == c && d != b && c != a ? c : p;
            n[2 * x + 1] = b == d && b != a && d != c ? d : p;
        }
    }
}
