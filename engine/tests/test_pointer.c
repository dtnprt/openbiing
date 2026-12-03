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

    pointer_move(&p, -5, 900);
    CHECK(p.x == 0 && p.y == 479);
    pointer_button(&p, 7, 1); /* out of range: ignored */
    return 0;
}
