/* The window picture's layout, its setting file and the menu's hit areas: no window, no game files. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "menu.h"
#include "mixer.h"
#include "view.h"

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)
#define NEAR(a, b) CHECK(fabsf((float)(a) - (float)(b)) < 0.5f)

int main(int argc, char **argv) {
    /* a 20:9 phone */
    ViewLayout l = view_layout(VIEW_SLIGHT, 1600, 720, 20, 400);
    NEAR(l.w, 1324.8f); NEAR(l.h, 720); NEAR(l.x, 137.6f); NEAR(l.y, 0);
    l = view_layout(VIEW_FIT, 1600, 720, 20, 400);
    NEAR(l.w, 1152); NEAR(l.h, 720); NEAR(l.x, 224);
    l = view_layout(VIEW_FILL, 1600, 720, 20, 400);
    NEAR(l.w, 1600); NEAR(l.h, 720); NEAR(l.x, 0);
    l = view_layout(VIEW_ORIGINAL, 1600, 720, 20, 400);
    NEAR(l.src_y, 0); NEAR(l.src_h, 480); NEAR(l.w, 960); NEAR(l.h, 720);
    /* a 4:3 window: the free space is above and below */
    l = view_layout(VIEW_SLIGHT, 1280, 960, 20, 400);
    NEAR(l.w, 1280); NEAR(l.h, 920); NEAR(l.y, 20);
    /* the corners of the shown rows come back */
    float x = l.x, y = l.y;
    view_to_display(&l, &x, &y);
    NEAR(x, 0); NEAR(y, 20);
    x = l.x + l.w, y = l.y + l.h;
    view_to_display(&l, &x, &y);
    NEAR(x, 640); NEAR(y, 420);

    CHECK(view_parse("nonsense") == -1 && view_parse(view_name(VIEW_FILL)) == VIEW_FILL);

    CHECK(view_prescale(2.07f, 1.8f) == 3 && view_prescale(2, 2) == 2 && view_prescale(0.5f, 0.5f) == 1);
    CHECK(view_prescale(9, 9) == 4);
    /* a diagonal edge: the corner pixel between two equal neighbours takes their colour */
    const uint32_t in[4] = {1, 2, 2, 2};
    uint32_t out[16];
    view_double(in, 2, 2, out);
    CHECK(out[0] == 1 && out[5] == 2 && out[10] == 2 && out[15] == 2);
    /* the clean mix: the table's loudness without its rounding, clipped instead of wrapped */
    static const int8_t quiet[8] = {-3, -3, -3, -3, -3, -3, -3, -3}, loud[8] = {127, 127, 127, 127, 127, 127, 127, 127};
    Voice v[MIXER_VOICES] = {0};
    int16_t mix[2];
    voice_start(&v[0], quiet, 8, 1), v[0].row = 10;
    mixer_render_clean(v, 0, mix, 1);
    CHECK(mix[0] == -33 && mix[1] == -33);
    for (int k = 0; k < MIXER_VOICES; k++) voice_start(&v[k], loud, 8, 1), v[k].row = 64;
    mixer_render_clean(v, 0, mix, 1);
    CHECK(mix[0] == 32767);

    CHECK(filter_parse("edges") == FILTER_EDGES && filter_parse("x") == -1);

    /* settings: defaults without a file, then a round trip */
    CHECK(argc == 2);
    remove(argv[1]);
    Settings a, b;
    settings_load(argv[1], &a);
    CHECK(a.view == VIEW_SLIGHT && a.clean_sound && a.background && a.autosave && a.mods && !a.skip_notice && !a.skip_intro && !a.skip_title && !a.mod[0]);
    menu_apply(MENU_WINDOW, VIEW_FILL, &a);
    menu_apply(MENU_WINDOW, VIEW_COUNT + FILTER_SOFT, &a);
    menu_apply(MENU_OPTIONS, OPTION_SOUND, &a); /* off */
    menu_apply(MENU_OPTIONS, OPTION_BACKGROUND, &a); /* off */
    menu_apply(MENU_OPTIONS, OPTION_AUTOSAVE, &a); /* off */
    menu_apply(MENU_OPTIONS, OPTION_MODS, &a); /* off */
    menu_apply(MENU_OPTIONS, OPTION_INTRO, &a);
    menu_apply(MENU_OPTIONS, OPTION_TITLE, &a);
    menu_apply(MENU_OPTIONS, OPTION_TITLE, &a); /* off again */
    menu_apply(MENU_FILE, FILE_QUIT, &a);       /* not a setting */
    menu_apply(MENU_OPTIONS, OPTION_MOD_PICK, &a); /* the caller's: no box */
    snprintf(a.mod, sizeof a.mod, "%s", "My Comic.biingmod"); /* a space in the file name */
    CHECK(settings_save(argv[1], &a) == 0);
    settings_load(argv[1], &b);
    CHECK(b.view == VIEW_FILL && b.filter == FILTER_SOFT && !b.clean_sound && !b.background && !b.autosave && !b.mods && !b.skip_notice && b.skip_intro && !b.skip_title);
    CHECK(!strcmp(b.mod, "My Comic.biingmod"));

    CHECK(menu_title(20, 53) == MENU_FILE && menu_title(80, 53) == MENU_OPTIONS);
    CHECK(menu_title(150, 53) == MENU_WINDOW && menu_title(200, 53) == MENU_HELP && menu_title(240, 53) == MENU_NONE && menu_title(80, 80) == MENU_NONE);
    CHECK(menu_item(MENU_OPTIONS, 80, 70) == -1 && menu_item(MENU_OPTIONS, 80, 90) == 0);
    { /* the pad's direction keys visit what the pointer can press: every target's middle hits a title or a line */
        PointerTarget t[32];
        CHECK(menu_targets(MENU_NONE, t, 32) == MENU_COUNT);
        for (int m = 0; m < MENU_COUNT; m++)
            CHECK(menu_title((t[m].x0 + t[m].x1) / 2, (t[m].y0 + t[m].y1) / 2) == m);
        for (int m = 0; m < MENU_COUNT; m++) {
            int n = menu_targets(m, t, 32);
            CHECK(n == MENU_COUNT + menu_items(m));
            for (int i = 0; i < menu_items(m); i++)
                CHECK(menu_item(m, (t[MENU_COUNT + i].x0 + t[MENU_COUNT + i].x1) / 2,
                                (t[MENU_COUNT + i].y0 + t[MENU_COUNT + i].y1) / 2) == i);
        }
    }
    CHECK(menu_item(MENU_OPTIONS, 80, 160) == 2 && menu_item(MENU_OPTIONS, 80, 250) == 5 && menu_item(MENU_OPTIONS, 80, 280) == OPTION_MODS &&
          menu_item(MENU_OPTIONS, 80, 310) == OPTION_MOD_PICK && menu_item(MENU_OPTIONS, 80, 340) == -1);
    CHECK(menu_item(MENU_WINDOW, 150, 180) == 3 && menu_item(MENU_WINDOW, 150, 305) == 7 && menu_item(MENU_NONE, 80, 90) == -1);
    return 0;
}
