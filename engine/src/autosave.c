#include "autosave.h"

#include <SDL3/SDL.h>
#include <stdio.h>

enum { SCREEN_GAME_OVER = 47, SCREEN_TITLE = 56, SCREEN_QUIT = 156, SCREEN_ENTRY = 158, SCREEN_LIST = 159 };

int autosave_possible(const Biing *b) {
    int s = b->ui.current;
    return !b->load_failed && !b->input_active && s != SCREEN_TITLE && s != SCREEN_GAME_OVER && s != SCREEN_QUIT &&
           s != SCREEN_ENTRY && s != SCREEN_LIST && biing_cash(b) >= 0;
}

static void save(Autosave *a, Biing *b) {
    char path[1200], previous[1200], fresh[1200];
    game_path(&b->assets, AUTOSAVE_FILE, path, sizeof path);
    game_path(&b->assets, AUTOSAVE_PREVIOUS, previous, sizeof previous);
    game_path(&b->assets, AUTOSAVE_FILE ".NEW", fresh, sizeof fresh);
    a->played = 0;
    /* written beside and then renamed, so that an interrupted write leaves the older save whole */
    if (world_save_edition(&b->world, fresh, &b->prog)) {
        fprintf(stderr, "[ERROR] autosave: %s\n", asset_error());
        return;
    }
    if (!a->kept && SDL_GetPathInfo(path, NULL) && !SDL_RenamePath(path, previous))
        fprintf(stderr, "[ERROR] autosave: %s\n", SDL_GetError());
    a->kept = 1;
    if (!SDL_RenamePath(fresh, path)) fprintf(stderr, "[ERROR] autosave: %s\n", SDL_GetError());
}

void autosave_interrupt(Autosave *a, Biing *b) {
    if (b->clock_stopped || !autosave_possible(b)) return;
    if (++a->played >= AUTOSAVE_PERIOD) save(a, b);
}

void autosave_leave(Autosave *a, Biing *b) {
    if (a->played >= AUTOSAVE_MINIMUM && autosave_possible(b)) save(a, b);
}
