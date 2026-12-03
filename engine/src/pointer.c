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
