#include "menu.h"

#include <stdio.h>
#include <string.h>


void settings_load(const char *path, Settings *s) {
    *s = (Settings){VIEW_SLIGHT, FILTER_SHARP, 0, 0, 0, 1, 1, 1, 1, ""};
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256], name[16];
    while (fgets(line, sizeof line, f)) {
        int at = 0;
        if (sscanf(line, "%15s %n", name, &at) != 1 || !at) continue;
        char *value = line + at; /* the rest of the line: a mod's file name may have spaces */
        value[strcspn(value, "\r\n")] = 0;
        int on = !strcmp(value, "1");
        if (!strcmp(name, "view") && view_parse(value) >= 0) s->view = view_parse(value);
        else if (!strcmp(name, "filter") && filter_parse(value) >= 0) s->filter = filter_parse(value);
        else if (!strcmp(name, "clean_sound")) s->clean_sound = on;
        else if (!strcmp(name, "background")) s->background = on;
        else if (!strcmp(name, "autosave")) s->autosave = on;
        else if (!strcmp(name, "mods")) s->mods = on;
        else if (!strcmp(name, "mod") && !strchr(value, '/') && !strchr(value, '\\'))
            snprintf(s->mod, sizeof s->mod, "%s", value);
        else if (!strcmp(name, "skip_notice")) s->skip_notice = on;
        else if (!strcmp(name, "skip_intro")) s->skip_intro = on;
        else if (!strcmp(name, "skip_title")) s->skip_title = on;
    }
    fclose(f);
}

int settings_save(const char *path, const Settings *s) {
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    int bad = fprintf(f, "view %s\nfilter %s\nskip_notice %d\nskip_intro %d\nskip_title %d\nclean_sound %d\nbackground %d\nautosave %d\nmods %d\n", view_name(s->view),
                      filter_name(s->filter),                      s->skip_notice, s->skip_intro, s->skip_title, s->clean_sound,
                      s->background, s->autosave, s->mods) < 0;
    if (s->mod[0] && fprintf(f, "mod %s\n", s->mod) < 0) bad = 1;
    return fclose(f) || bad ? -1 : 0;
}

/* ---- the menus --------------------------------------------------------------------------------------------- */

#define TITLE_Y0 42
#define TITLE_Y1 64
#define MENU_Y TITLE_Y1
#define MENU_W 250
#define ITEM_H 30 /* tall enough for a finger */
#define WINDOW_ITEM_H 28 /* eight lines within the display */

static int item_height(int menu) { return menu == MENU_WINDOW ? WINDOW_ITEM_H : ITEM_H; }
#define HEAD_H 22

static const struct { int x0, x1, items; } menus[MENU_COUNT] = {
    {2, 49, FILE_ITEMS}, {50, 121, OPTION_ITEMS}, {122, 185, WINDOW_ITEMS}, {186, 226, HELP_ITEMS},
};

int menu_title(float x, float y) {
    if (y < TITLE_Y0 || y >= TITLE_Y1) return MENU_NONE;
    for (int m = 0; m < MENU_COUNT; m++)
        if (x >= menus[m].x0 && x < menus[m].x1) return m;
    return MENU_NONE;
}

int menu_targets(int open_menu, PointerTarget *out, int max) {
    int n = 0;
    for (int m = 0; m < MENU_COUNT && n < max; m++)
        out[n++] = (PointerTarget){(float)menus[m].x0, TITLE_Y0, (float)menus[m].x1, TITLE_Y1};
    if (open_menu < 0 || open_menu >= MENU_COUNT) return n;
    int ih = item_height(open_menu);
    for (int i = 0; i < menus[open_menu].items && n < max; i++) {
        float y0 = (float)(MENU_Y + HEAD_H + i * ih);
        out[n++] = (PointerTarget){(float)menus[open_menu].x0, y0, (float)(menus[open_menu].x0 + MENU_W), y0 + (float)ih};
    }
    return n;
}

int menu_items(int menu) { return menu >= 0 && menu < MENU_COUNT ? menus[menu].items : 0; }

int menu_item(int menu, float x, float y) {
    if (!menu_items(menu) || x < menus[menu].x0 || x >= menus[menu].x0 + MENU_W || y < MENU_Y + HEAD_H) return -1;
    int i = (int)(y - MENU_Y - HEAD_H) / item_height(menu);
    return i < menus[menu].items ? i : -1;
}

static int *option(Settings *s, int item) {
    return item == OPTION_NOTICE ? &s->skip_notice
         : item == OPTION_INTRO  ? &s->skip_intro
         : item == OPTION_TITLE  ? &s->skip_title
         : item == OPTION_SOUND  ? &s->clean_sound
         : item == OPTION_BACKGROUND ? &s->background
         : item == OPTION_MODS   ? &s->mods
                                 : &s->autosave;
}

void menu_apply(int menu, int item, Settings *s) {
    if (item < 0 || item >= menu_items(menu)) return;
    if (menu == MENU_WINDOW && item < VIEW_COUNT) s->view = item;
    else if (menu == MENU_WINDOW) s->filter = item - VIEW_COUNT;
    if (menu == MENU_OPTIONS && item != OPTION_MOD_PICK) {
        int *flag = option(s, item);
        *flag = !*flag;
    }
}

static void box(uint32_t *d, int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) d[j * VIEW_DISPLAY_W + i] = c;
}

void ui_box(uint32_t *d, int x, int y, int w, int h, uint32_t c) { box(d, x, y, w, h, c); }

/* The menus' font (FX position 7) draws a drop shadow in this palette index; in one colour it would thicken every
 * letter into a blur, so it is left out. */
#define SHADOW 1

/* the font's glyphs without their shadow, in one colour */
static void label(uint32_t *d, const Font *font, const uint8_t *charmap, const char *s, int x, int y, uint32_t c) {
    static Surface mask;
    mask.w = SCREEN_W, mask.h = SCREEN_H;
    surface_clear(&mask, 0);
    TextLayout l = {font, charmap, 0, 0, SCREEN_W, 0, 5, 0}; /* the shadow's column parts the letters */
    text_plain(&mask, &l, (const uint8_t *)s, strlen(s));
    for (int j = 0; j < ITEM_H && y + j < VIEW_DISPLAY_H; j++)
        for (int i = 0; x + i < VIEW_DISPLAY_W; i++)
            if (mask.px[j * SCREEN_W + i] && mask.px[j * SCREEN_W + i] != SHADOW) d[(y + j) * VIEW_DISPLAY_W + x + i] = c;
}

void menu_draw(uint32_t *d, const Font *font, const uint8_t *charmap, int menu, const Settings *s, int hover,
               unsigned grey, int english) {
    /* 0x81: u umlaut in the game's character set */
    static const char *const text[2][MENU_COUNT][1 + WINDOW_ITEMS] = {
        {{"Spielstand", "Laden", "Sichern", "Autosave laden", "Vorigen Autosave laden", "Beenden"},
         {"Beim Start \x81" "berspringen", "Hinweistext", "Vorspann", "Titelbild", "Ton entrauschen", "Hintergrundger\x84usche", "Autosave jede Minute", "Eigene Bilder (Mods)", "Mod w\x84hlen:"},
         {"Bildformat und Gl\x84ttung", "Leicht gestreckt", "Unverzerrt", "Ganzer Bildschirm", "Original mit Rand",
          "Scharf", "Kanten gegl\x84ttet", "Weich", "Harte Pixel"},
         {"Hilfe", "Trainer"}},
        {{"Saved game", "Load", "Save", "Load autosave", "Load previous autosave", "Quit game"},
         {"Skip at start", "Notice", "Intro", "Title picture", "Reduce sound noise", "Background sounds", "Autosave every minute", "Own pictures (mods)", "Choose mod:"},
         {"Size and smoothing", "Slightly stretched", "Undistorted", "Whole screen", "Original with border",
          "Sharp", "Smoothed edges", "Soft", "Hard pixels"},
         {"Help", "Trainer"}},
    };
    if (!menu_items(menu)) return;
    const char *const *t = text[english != 0][menu];
    int x = menus[menu].x0, n = menus[menu].items, ih = item_height(menu), h = HEAD_H + n * ih + 4;
    box(d, x, MENU_Y, MENU_W, h, 0xFF000000u);
    box(d, x + 1, MENU_Y + 1, MENU_W - 2, h - 2, 0xFFC0C0C0u);
    label(d, font, charmap, t[0], x + 10, MENU_Y + 6, 0xFF505050u);
    box(d, x + 6, MENU_Y + HEAD_H - 2, MENU_W - 12, 1, 0xFF808080u);
    for (int i = 0; i < n; i++) {
        int y = MENU_Y + HEAD_H + i * ih;
        uint32_t ink = 0xFF000000u;
        if (i == hover) box(d, x + 3, y + 1, MENU_W - 6, ih - 2, 0xFF000080u), ink = 0xFFFFFFFFu;
        if (menu == MENU_WINDOW && i == VIEW_COUNT) box(d, x + 6, y, MENU_W - 12, 1, 0xFF808080u);
        if (menu == MENU_WINDOW && (i == s->view || i == VIEW_COUNT + s->filter)) box(d, x + 12, y + ih / 2 - 4, 8, 8, ink);
        if (menu == MENU_OPTIONS && i == OPTION_MOD_PICK) { /* no box: a click goes on to the next mod */
            char line[128];
            const char *name = !s->mod[0] ? "-" : !strcmp(s->mod, MODS_FOLDER) ? (english ? "folder" : "Ordner") : s->mod;
            size_t len = strlen(name), ext = strlen(".biingmod");
            int shown = (int)(len > ext && !strcmp(name + len - ext, ".biingmod") ? len - ext : len);
            snprintf(line, sizeof line, "%s %.*s", t[i + 1], shown, name);
            label(d, font, charmap, line, x + 30, y + (ih - 12) / 2, grey >> i & 1 ? 0xFF808080u : ink);
            continue;
        }
        if (menu == MENU_OPTIONS) { /* a check box */
            Settings copy = *s;
            int on = *option(&copy, i);
            if (i == OPTION_SOUND) box(d, x + 6, y, MENU_W - 12, 1, 0xFF808080u);
            box(d, x + 10, y + ih / 2 - 6, 12, 12, ink);
            box(d, x + 11, y + ih / 2 - 5, 10, 10, 0xFFFFFFFFu);
            if (on) box(d, x + 13, y + ih / 2 - 3, 6, 6, 0xFF000000u);
        }
        if (grey >> i & 1) ink = 0xFF808080u;
        label(d, font, charmap, t[i + 1], x + 30, y + (ih - 12) / 2, ink);
    }
}

void ui_label(uint32_t *d, const Font *font, const uint8_t *charmap, const char *s, int x, int y, uint32_t c) {
    label(d, font, charmap, s, x, y, c);
}
