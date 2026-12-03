/* When the window build saves by itself, on a synthetic world in a folder of the test's own. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "autosave.h"

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

static int exists(const Biing *b, const char *rel) {
    char path[1200];
    game_path(&b->assets, rel, path, sizeof path);
    return SDL_GetPathInfo(path, NULL);
}

static void forget(const Biing *b, const char *rel) {
    char path[1200];
    game_path(&b->assets, rel, path, sizeof path);
    SDL_RemovePath(path);
}

int main(int argc, char **argv) {
    static Biing b;
    CHECK(argc == 2);
    snprintf(b.assets.root, sizeof b.assets.root, "%s", argv[1]);
    char games[1200];
    game_path(&b.assets, "GAMES", games, sizeof games);
    CHECK(SDL_CreateDirectory(games));
    forget(&b, AUTOSAVE_FILE), forget(&b, AUTOSAVE_PREVIOUS);
    CHECK(world_alloc(&b.world) == 0);
    b.ui.current = 1;

    Autosave a = {0, 0};
    for (int i = 0; i < AUTOSAVE_MINIMUM - 1; i++) autosave_interrupt(&a, &b);
    autosave_leave(&a, &b); /* too little play */
    CHECK(!exists(&b, AUTOSAVE_FILE));
    b.ui.current = 56; /* the title never saves */
    autosave_interrupt(&a, &b), autosave_leave(&a, &b);
    CHECK(!exists(&b, AUTOSAVE_FILE));
    b.ui.current = 1, b.clock_stopped = 1;
    autosave_interrupt(&a, &b);
    CHECK(a.played == AUTOSAVE_MINIMUM - 1);
    b.clock_stopped = 0;
    autosave_interrupt(&a, &b), autosave_leave(&a, &b);
    CHECK(exists(&b, AUTOSAVE_FILE) && !exists(&b, AUTOSAVE_PREVIOUS) && a.played == 0);

    /* the next run moves that save aside once, then overwrites only its own */
    Autosave next = {0, 0};
    for (int i = 0; i < AUTOSAVE_PERIOD; i++) autosave_interrupt(&next, &b);
    CHECK(exists(&b, AUTOSAVE_FILE) && exists(&b, AUTOSAVE_PREVIOUS) && next.played == 0);
    CHECK(!exists(&b, AUTOSAVE_FILE ".NEW"));
    world_free(&b.world);
    return 0;
}
