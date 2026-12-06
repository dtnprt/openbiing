#include "pointer.h"

#include <string.h>

static float clampf(float v, float hi) { return v < 0 ? 0 : v > hi ? hi : v; }

void pointer_init(Pointer *p) {
    memset(p, 0, sizeof *p);
    p->x = 320, p->y = 240;
}

void pointer_move(Pointer *p, float x, float y) { p->x = clampf(x, 639), p->y = clampf(y, 479); }

void pointer_jump(Pointer *p, float x, float y, uint64_t now_ms) {
    pointer_move(p, x, y);
    p->jumped = now_ms;
}

void pointer_button(Pointer *p, int button, int down) {
    if (button < 0 || button >= POINTER_BUTTONS) return;
    if (down && !p->button[button].want) p->button[button].pending = 1;
    p->button[button].want = down != 0;
}

int pointer_poll(Pointer *p, uint64_t now_ms, int *button, int *down) {
    for (int i = 0; i < POINTER_BUTTONS; i++) {
        if (!p->button[i].down) {
            if (!p->button[i].pending || now_ms < p->jumped + POINTER_SETTLE_MS) continue;
            p->button[i].pending = 0;
            p->button[i].down = 1;
            p->button[i].since = now_ms;
        } else {
            if (p->button[i].want && !p->button[i].pending) continue;
            if (now_ms < p->button[i].since + POINTER_HOLD_MS) continue;
            p->button[i].down = 0;
        }
        *button = i, *down = p->button[i].down;
        return 1;
    }
    return 0;
}

int pointer_step(const PointerTarget *t, int n, float x, float y, int dir, float *ox, float *oy) {
    int from = -1;
    for (int i = 0; i < n; i++)
        if (t[i].x0 < x && x <= t[i].x1 && t[i].y0 < y && y <= t[i].y1) {
            from = i;
            break;
        }
    /* the start: the centre of the target the pointer is in, else the pointer itself */
    float sx = from >= 0 ? (t[from].x0 + t[from].x1) / 2 : x, sy = from >= 0 ? (t[from].y0 + t[from].y1) / 2 : y;
    int best = -1;
    float best_score = 0, bx = 0, by = 0;
    for (int i = 0; i < n; i++) {
        if (i == from) continue;
        float cx = (t[i].x0 + t[i].x1) / 2, cy = (t[i].y0 + t[i].y1) / 2;
        float dx = cx - sx, dy = cy - sy, ahead, aside;
        switch (dir) {
        case POINTER_LEFT: ahead = -dx, aside = dy; break;
        case POINTER_RIGHT: ahead = dx, aside = dy; break;
        case POINTER_UP: ahead = -dy, aside = dx; break;
        default: ahead = dy, aside = dx; break;
        }
        if (ahead < 1) continue;
        if (aside < 0) aside = -aside;
        float score = ahead + 2 * aside;
        if (best < 0 || score < best_score) best = i, best_score = score, bx = cx, by = cy;
    }
    if (best < 0) return 0;
    *ox = bx, *oy = by;
    return 1;
}
