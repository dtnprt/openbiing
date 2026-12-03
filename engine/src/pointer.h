/* One virtual mouse for fingers and gamepads (portable.c). The game samples the pointer and the button at 50 Hz
 * and expects the pointer to rest on a spot before it is pressed, so a press follows a jump of the pointer only
 * after POINTER_SETTLE_MS, and every press lasts at least POINTER_HOLD_MS. No SDL here: tested by test_pointer. */
#ifndef BIING_POINTER_H
#define BIING_POINTER_H
#include <stdint.h>

#define POINTER_SETTLE_MS 60
#define POINTER_HOLD_MS 100
#define POINTER_BUTTONS 2 /* 0 left, 1 right */

typedef struct {
    float x, y;      /* in the 640x480 picture */
    uint64_t jumped; /* time of the last jump */
    struct {
        int want, down; /* requested and reported state */
        int pending;    /* a press not yet reported (it may already be released again) */
        uint64_t since; /* when it was reported down */
    } button[POINTER_BUTTONS];
} Pointer;

void pointer_init(Pointer *p);
void pointer_move(Pointer *p, float x, float y);                  /* relative movement: a stick or a drag */
void pointer_jump(Pointer *p, float x, float y, uint64_t now_ms); /* absolute: a finger touches the picture */
void pointer_button(Pointer *p, int button, int down);
/* The next button change that is due: returns 1 and sets button and down, or 0. */
int pointer_poll(Pointer *p, uint64_t now_ms, int *button, int *down);
#endif
