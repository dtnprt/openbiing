#include "pointer.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

int main(void) {
    Pointer p;
    int b, d;
    pointer_init(&p);
    CHECK(!pointer_poll(&p, 0, &b, &d));

    /* a tap shorter than one frame: pressed after settling, held long enough, released once */
    pointer_jump(&p, 100, 200, 1000);
    pointer_button(&p, 0, 1);
    pointer_button(&p, 0, 0);
    CHECK(!pointer_poll(&p, 1000 + POINTER_SETTLE_MS - 1, &b, &d));
    CHECK(pointer_poll(&p, 1000 + POINTER_SETTLE_MS, &b, &d) && b == 0 && d == 1);
    CHECK(!pointer_poll(&p, 1000 + POINTER_SETTLE_MS + POINTER_HOLD_MS - 1, &b, &d));
    CHECK(pointer_poll(&p, 1000 + POINTER_SETTLE_MS + POINTER_HOLD_MS, &b, &d) && b == 0 && d == 0);
    CHECK(!pointer_poll(&p, 5000, &b, &d));

    /* held buttons stay down until released; the right one is independent */
    pointer_button(&p, 1, 1);
    CHECK(pointer_poll(&p, 6000, &b, &d) && b == 1 && d == 1);
    CHECK(!pointer_poll(&p, 9000, &b, &d));
    pointer_button(&p, 1, 0);
    CHECK(pointer_poll(&p, 9001, &b, &d) && b == 1 && d == 0);

    /* two quick taps are two clicks */
    pointer_button(&p, 0, 1), pointer_button(&p, 0, 0);
    CHECK(pointer_poll(&p, 10000, &b, &d) && d == 1);
    pointer_button(&p, 0, 1), pointer_button(&p, 0, 0);
    CHECK(pointer_poll(&p, 10000 + POINTER_HOLD_MS, &b, &d) && d == 0);
    CHECK(pointer_poll(&p, 10001 + POINTER_HOLD_MS, &b, &d) && d == 1);
    CHECK(pointer_poll(&p, 10001 + 2 * POINTER_HOLD_MS, &b, &d) && d == 0);

    /* the direction keys: a 3 x 2 grid of buttons and one far button */
    {
        PointerTarget g[7];
        for (int i = 0; i < 6; i++)
            g[i] = (PointerTarget){100.0f + 150 * (i % 3), 100.0f + 100 * (i / 3), 180.0f + 150 * (i % 3), 140.0f + 100 * (i / 3)};
        g[6] = (PointerTarget){500, 400, 560, 430};
        float ox, oy;
        CHECK(pointer_step(g, 7, 130, 120, POINTER_RIGHT, &ox, &oy) && ox == 290 && oy == 120); /* from the first to the second */
        CHECK(pointer_step(g, 7, 130, 120, POINTER_DOWN, &ox, &oy) && ox == 140 && oy == 220);   /* below it, not the far one */
        CHECK(!pointer_step(g, 7, 130, 120, POINTER_LEFT, &ox, &oy));                              /* nothing further left */
        CHECK(!pointer_step(g, 7, 130, 120, POINTER_UP, &ox, &oy));
        CHECK(pointer_step(g, 7, 400, 220, POINTER_DOWN, &ox, &oy) && ox == 530 && oy == 415);   /* from the last grid button to the far one */
        CHECK(pointer_step(g, 7, 20, 20, POINTER_DOWN, &ox, &oy) && oy == 120);                  /* from a free spot: the first one ahead */
        CHECK(!pointer_step(g, 0, 20, 20, POINTER_DOWN, &ox, &oy));
    }

    pointer_move(&p, -5, 900);
    CHECK(p.x == 0 && p.y == 479);
    pointer_button(&p, 7, 1); /* out of range: ignored */
    return 0;
}
