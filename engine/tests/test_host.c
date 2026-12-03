/* Fingers through portable_poll with SDL's dummy video driver: synthetic events only. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>

#include "host.h"

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

static void finger(SDL_Window *win, Uint32 type, float x, float y) {
    SDL_Event e;
    SDL_zero(e);
    e.type = type;
    e.tfinger.windowID = SDL_GetWindowID(win);
    e.tfinger.touchID = 1, e.tfinger.fingerID = 7;
    e.tfinger.x = x, e.tfinger.y = y;
    CHECK(SDL_PushEvent(&e));
}

/* the next mouse event of the given type within a second */
static SDL_Event wait_for(SDL_Window *win, SDL_Renderer *ren, Uint32 type) {
    SDL_Event e;
    for (Uint64 end = SDL_GetTicks() + 1000; SDL_GetTicks() < end; SDL_Delay(2))
        while (portable_poll(win, ren, &e))
            if (e.type == type) return e;
    fprintf(stderr, "no event %u\n", (unsigned)type);
    exit(1);
}

int main(void) {
    SDL_Window *win;
    SDL_Renderer *ren;
    SDL_Event e;
    CHECK(SDL_Init(SDL_INIT_VIDEO));
    /* a 16:9 window: the 4:3 picture is scaled by 1.5 and has bars of 160 pixels left and right */
    CHECK(SDL_CreateWindowAndRenderer("test", 1280, 720, 0, &win, &ren));
    CHECK(SDL_SetRenderLogicalPresentation(ren, 640, 480, SDL_LOGICAL_PRESENTATION_LETTERBOX));
    while (portable_poll(win, ren, &e)) {}

    float x = (160 + 513 * 1.5f) / 1280, y = 303 * 1.5f / 720;
    finger(win, SDL_EVENT_FINGER_DOWN, x, y);
    finger(win, SDL_EVENT_FINGER_UP, x, y);
    e = wait_for(win, ren, SDL_EVENT_MOUSE_MOTION);
    CHECK(SDL_fabsf(e.motion.x - 513) < 1 && SDL_fabsf(e.motion.y - 303) < 1);
    e = wait_for(win, ren, SDL_EVENT_MOUSE_BUTTON_DOWN);
    CHECK(e.button.button == SDL_BUTTON_LEFT);
    CHECK(SDL_fabsf(e.button.x - 513) < 1 && SDL_fabsf(e.button.y - 303) < 1);
    wait_for(win, ren, SDL_EVENT_MOUSE_BUTTON_UP);

    CHECK(portable_pointer_hidden());
    SDL_zero(e);
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.windowID = SDL_GetWindowID(win);
    e.motion.x = 400, e.motion.y = 300;
    CHECK(SDL_PushEvent(&e));
    wait_for(win, ren, SDL_EVENT_MOUSE_MOTION);
    CHECK(!portable_pointer_hidden());

    /* a finger in the side bar stays at the edge of the picture */
    finger(win, SDL_EVENT_FINGER_DOWN, 0.01f, 0.5f);
    e = wait_for(win, ren, SDL_EVENT_MOUSE_MOTION);
    CHECK(e.motion.x == 0 && SDL_fabsf(e.motion.y - 240) < 1);
    finger(win, SDL_EVENT_FINGER_UP, 0.01f, 0.5f);

    /* the same window with the picture placed by view.h: 400 rows from row 20, stretched over the whole window */
    wait_for(win, ren, SDL_EVENT_MOUSE_BUTTON_UP);
    CHECK(SDL_SetRenderLogicalPresentation(ren, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED));
    ViewLayout l = view_layout(VIEW_FILL, 1280, 720, 20, 400);
    portable_set_view(&l);
    finger(win, SDL_EVENT_FINGER_DOWN, 0.25f, 0.75f);
    e = wait_for(win, ren, SDL_EVENT_MOUSE_BUTTON_DOWN);
    CHECK(SDL_fabsf(e.button.x - 160) < 1 && SDL_fabsf(e.button.y - 320) < 1);
    finger(win, SDL_EVENT_FINGER_UP, 0.25f, 0.75f);
    wait_for(win, ren, SDL_EVENT_MOUSE_BUTTON_UP);
    SDL_zero(e);
    e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.windowID = SDL_GetWindowID(win);
    e.button.button = SDL_BUTTON_RIGHT, e.button.down = true;
    e.button.x = 640, e.button.y = 360;
    CHECK(SDL_PushEvent(&e));
    e = wait_for(win, ren, SDL_EVENT_MOUSE_BUTTON_DOWN);
    CHECK(SDL_fabsf(e.button.x - 320) < 1 && SDL_fabsf(e.button.y - 220) < 1);
    SDL_Quit();
    return 0;
}
