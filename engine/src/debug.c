#include "debug.h"

#include <stdio.h>
#include <string.h>

#include "menu.h"
#include "view.h"

#define PX 16
#define PY 24
#define PW 608
#define PH 432
#define TAB_Y (PY + 30)
#define TAB_H 26
#define BODY_Y (TAB_Y + TAB_H + 10)
#define BTN_H 26
#define MAX_ITEMS 96

/* Rooms by their background (the numbers biing-export gives them). A routine is the original's own way into the room
 * (as a hotspot runs it) where one works in any game; the others only draw the background and set the screen, whose
 * per-frame routine and hotspots then do the rest, as far as the game's state allows. */
const DebugRoom DEBUG_ROOMS_LIST[] = {
    {1, 1, 0x2C79B, "B\x81ro", "Office"},
    {87, 6, 0x2EE72, "Agentur", "Agency"},
    {104, 7, 0x2EDEE, "Verwaltung", "Administration"},
    {123, 8, 0, "Club", "Club"},
    {126, 9, 0, "K\x81" "che", "Kitchen"},
    {133, 10, 0x2EDB8, "Personal", "Personnel"},
    {169, 18, 0, "Garage", "Garage"},
    {172, 19, 0, "Empfang", "Reception"},
    {178, 21, 0x31A26, "Zahnstation", "Dental station"},
    {181, 22, 0x2EEE5, "Lager", "Warehouse"},
    {184, 23, 0x36D3C, "Behandlung", "Treatment"},
    {192, 25, 0, "Bank", "Bank"},
    {198, 29, 0x3C07A, "Wartezimmer", "Waiting room"},
    {201, 30, 0x3649A, "OP", "Operating theatre"},
    {210, 31, 0x31EE3, "Neurologie", "Neurology"},
    {213, 32, 0x3677D, "Folterkammer", "Torture chamber"},
    {219, 38, 0x36D68, "Station", "Ward"},
    {219, 40, 0x3BCCB, "Neuro-Station", "Neuro ward"},
    {225, 39, 0x31D44, "Intensivstation", "Intensive care"},
    {237, 44, 0, "Pathologie", "Pathology"},
    {243, 42, 0, "Golf", "Golf"},
    {338, 56, 0, "Titelbild", "Title picture"},
    {547, 47, 0x2C899, "M\x81lltonnen", "Dustbins"},
};
const int DEBUG_ROOM_COUNT = (int)(sizeof DEBUG_ROOMS_LIST / sizeof *DEBUG_ROOMS_LIST);

enum { ACT_NONE, ACT_PAGE, ACT_ROOM, ACT_CASH, ACT_HOUR, ACT_DAY, ACT_CLOCK, ACT_TRAINER, ACT_MOD, ACT_SHOT, ACT_CLOSE };

typedef struct {
    int x0, y0, x1, y1;
    int act, arg, selected;
    char text[96];
} Item;

static const char *word(int english, int id) {
    static const char *const w[][2] = {
        {"Debug", "Debug"},                                  /* 0 */
        {"R\x84ume", "Rooms"},                               /* 1 */
        {"Werte", "Values"},                                 /* 2 */
        {"Mods", "Mods"},                                    /* 3 */
        {"Schliessen (F12)", "Close (F12)"},                 /* 4 */
        {"Bildschirmfoto (F10)", "Screenshot (F10)"},        /* 5 */
        {"Geld", "Cash"},                                    /* 6 */
        {"Stunde", "Hour"},                                  /* 7 */
        {"Tag", "Day"},                                      /* 8 */
        {"Uhr", "Clock"},                                    /* 9 */
        {"l\x84uft", "running"},                             /* 10 */
        {"steht", "stopped"},                                /* 11 */
        {"Trainer: alle Werte", "Trainer: all values"},      /* 12 */
        {"Keine eigenen Bilder", "No own pictures"},         /* 13 */
        {"Ordner mods/images", "Folder mods/images"},        /* 14 */
        {"Keine Mods in game/mods gefunden", "No mods found in game/mods"}, /* 15 */
    };
    return w[id][english != 0];
}

static void add(Item *it, int *n, int x0, int y0, int x1, int y1, int act, int arg, const char *text) {
    if (*n >= MAX_ITEMS) return;
    Item *p = &it[(*n)++];
    memset(p, 0, sizeof *p);
    p->x0 = x0, p->y0 = y0, p->x1 = x1, p->y1 = y1, p->act = act, p->arg = arg;
    snprintf(p->text, sizeof p->text, "%s", text);
}

/* a row "label  [--] [-] value [+] [++]" */
static void stepper(Item *it, int *n, int y, const char *label, const char *value, int act, int small, int large) {
    char buf[32];
    add(it, n, PX + 20, y, PX + 200, y + BTN_H, ACT_NONE, 0, label);
    const int steps[4] = {-large, -small, small, large};
    const int xs[4] = {PX + 200, PX + 270, PX + 440, PX + 500};
    for (int k = 0; k < 4; k++) {
        if (!steps[k]) continue;
        snprintf(buf, sizeof buf, "%s%d", steps[k] < 0 ? "" : "+", steps[k]);
        add(it, n, xs[k], y, xs[k] + (k == 1 || k == 2 ? 56 : 66), y + BTN_H, act, steps[k], buf);
    }
    add(it, n, PX + 334, y, PX + 434, y + BTN_H, ACT_NONE, 0, value);
}

static int build(const Debug *t, const Biing *b, Item *it, int english) {
    int n = 0;
    char buf[96];
    for (int p = 0; p < DEBUG_PAGES; p++) {
        add(it, &n, PX + 12 + p * 120, TAB_Y, PX + 12 + p * 120 + 114, TAB_Y + TAB_H, ACT_PAGE, p, word(english, 1 + p));
        it[n - 1].selected = p == t->page;
    }
    if (t->page == DEBUG_ROOMS) {
        const int cols = 3, w = 192, h = 30;
        for (int i = 0; i < DEBUG_ROOM_COUNT; i++) {
            const DebugRoom *r = &DEBUG_ROOMS_LIST[i];
            int x = PX + 12 + (i % cols) * (w + 4), y = BODY_Y + (i / cols) * (h + 4);
            snprintf(buf, sizeof buf, "%04d %s", r->image, english ? r->en : r->de);
            add(it, &n, x, y, x + w, y + h, ACT_ROOM, i, buf);
            it[n - 1].selected = b->ui.current == r->screen;
        }
    } else if (t->page == DEBUG_VALUES) {
        int y = BODY_Y;
        snprintf(buf, sizeof buf, "%ld", biing_cash(b));
        stepper(it, &n, y, word(english, 6), buf, ACT_CASH, 10000, 1000000);
        y += 36;
        snprintf(buf, sizeof buf, "%02d:%02d", biing_clock(b, TAIL_HOUR), biing_clock(b, TAIL_MINUTE));
        stepper(it, &n, y, word(english, 7), buf, ACT_HOUR, 1, 6);
        y += 36;
        snprintf(buf, sizeof buf, "%d.%d.%d", biing_clock(b, TAIL_DAY), biing_clock(b, TAIL_MONTH), biing_clock(b, TAIL_YEAR));
        stepper(it, &n, y, word(english, 8), buf, ACT_DAY, 1, 7);
        y += 36;
        add(it, &n, PX + 20, y, PX + 200, y + BTN_H, ACT_NONE, 0, word(english, 9));
        add(it, &n, PX + 200, y, PX + 360, y + BTN_H, ACT_CLOCK, 0, word(english, b->clock_stopped ? 11 : 10));
        y += 48;
        add(it, &n, PX + 20, y, PX + 300, y + BTN_H, ACT_TRAINER, 0, word(english, 12));
    } else {
        if (t->nmods <= 1) add(it, &n, PX + 20, BODY_Y, PX + PW - 20, BODY_Y + BTN_H, ACT_NONE, 0, word(english, 15));
        for (int i = 0; i < t->nmods; i++) {
            int y = BODY_Y + (t->nmods <= 1 ? 34 : 0) + i * 32;
            const char *name = t->mods[i];
            if (!name[0]) name = word(english, 13);
            else if (!strcmp(name, MODS_FOLDER)) name = word(english, 14);
            add(it, &n, PX + 20, y, PX + 420, y + 28, ACT_MOD, i, name);
            it[n - 1].selected = i == t->mod_current;
        }
    }
    int by = PY + PH - BTN_H - 10;
    add(it, &n, PX + 12, by, PX + 232, by + BTN_H, ACT_SHOT, 0, word(english, 5));
    add(it, &n, PX + PW - 192, by, PX + PW - 12, by + BTN_H, ACT_CLOSE, 0, word(english, 4));
    return n;
}

void debug_toggle(Debug *t) {
    t->open = !t->open;
    t->hx = t->hy = -1;
    t->edits++;
}

void debug_goto_room(Biing *b, int i) {
    if (i < 0 || i >= DEBUG_ROOM_COUNT) return;
    const DebugRoom *r = &DEBUG_ROOMS_LIST[i];
    if (r->routine) {
        biing_routine(b, r->routine);
        return;
    }
    dulog_clear_strip(&b->ui);
    dulog_draw(&b->ui, r->image, 0, 0);
    dulog_set_screen(&b->ui, r->screen);
}

int debug_redraw_room(Biing *b) {
    for (int i = 0; i < DEBUG_ROOM_COUNT; i++)
        if (DEBUG_ROOMS_LIST[i].screen == b->ui.current) {
            debug_goto_room(b, i);
            return 1;
        }
    return 0;
}

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

int debug_press(Debug *t, Biing *b, float x, float y) {
    if (!t->open) return DEBUG_DONE;
    Item it[MAX_ITEMS];
    int n = build(t, b, it, program_english(&b->prog));
    for (int i = 0; i < n; i++) {
        const Item *p = &it[i];
        if (p->act == ACT_NONE || x < (float)p->x0 || x >= (float)p->x1 || y < (float)p->y0 || y >= (float)p->y1) continue;
        t->edits++;
        switch (p->act) {
        case ACT_PAGE: t->page = p->arg; break;
        case ACT_ROOM:
            t->open = 0;
            debug_goto_room(b, p->arg);
            break;
        case ACT_CASH: biing_set_cash(b, biing_cash(b) + p->arg); break;
        case ACT_HOUR: world_set_tail(&b->world, TAIL_HOUR, ((biing_clock(b, TAIL_HOUR) + p->arg) % 24 + 24) % 24); break;
        case ACT_DAY: world_set_tail(&b->world, TAIL_DAY, clamp(biing_clock(b, TAIL_DAY) + p->arg, 1, 28)); break;
        case ACT_CLOCK: b->clock_stopped = !b->clock_stopped; break;
        case ACT_TRAINER: t->open = 0; return DEBUG_OPEN_TRAINER;
        case ACT_MOD: t->mod_pick = p->arg, t->mod_current = p->arg; return DEBUG_PICK_MOD;
        case ACT_SHOT: return DEBUG_SHOT;
        case ACT_CLOSE: t->open = 0; break;
        }
        return DEBUG_DONE;
    }
    return DEBUG_DONE;
}

void debug_hover(Debug *t, float x, float y) { t->hx = (int)x, t->hy = (int)y; }

int debug_targets(const Debug *t, const Biing *b, PointerTarget *out, int max) {
    Item it[MAX_ITEMS];
    int n = build(t, b, it, program_english(&b->prog)), k = 0;
    for (int i = 0; i < n && k < max; i++)
        if (it[i].act != ACT_NONE)
            out[k++] = (PointerTarget){(float)it[i].x0, (float)it[i].y0, (float)it[i].x1, (float)it[i].y1};
    return k;
}

uint64_t debug_stamp(const Debug *t) {
    if (!t->open) return 0;
    uint64_t h = 1469598103934665603ull;
    const unsigned parts[] = {(unsigned)t->page, t->edits, (unsigned)t->hx, (unsigned)t->hy, (unsigned)t->mod_current};
    for (size_t i = 0; i < sizeof parts / sizeof *parts; i++) h = (h ^ parts[i]) * 1099511628211ull;
    for (const char *c = t->note; *c; c++) h = (h ^ (unsigned char)*c) * 1099511628211ull;
    return h | 1;
}

void debug_draw(const Debug *t, const Biing *b, uint32_t *d, const Font *font, const uint8_t *charmap, int english) {
    if (!t->open) return;
    Item it[MAX_ITEMS];
    int n = build(t, b, it, english);
    char buf[128];
    ui_box(d, PX, PY, PW, PH, 0xFF000000u);
    ui_box(d, PX + 1, PY + 1, PW - 2, PH - 2, 0xFFC0C0C0u);
    ui_box(d, PX + 1, PY + 1, PW - 2, 24, 0xFF800000u);
    snprintf(buf, sizeof buf, "%s - screen %d, %s %d, %02d:%02d", word(english, 0), b->ui.current, word(english, 8),
             biing_clock(b, TAIL_DAY), biing_clock(b, TAIL_HOUR), biing_clock(b, TAIL_MINUTE));
    ui_label(d, font, charmap, buf, PX + 12, PY + 7, 0xFFFFFFFFu);
    for (int i = 0; i < n; i++) {
        const Item *p = &it[i];
        uint32_t ink = 0xFF000000u;
        if (p->act != ACT_NONE) {
            int over = t->hx >= p->x0 && t->hx < p->x1 && t->hy >= p->y0 && t->hy < p->y1;
            uint32_t fill = over ? 0xFF000080u : p->selected ? 0xFFFFFFA0u : 0xFFD8D8D8u;
            ui_box(d, p->x0, p->y0, p->x1 - p->x0, p->y1 - p->y0, 0xFF000000u);
            ui_box(d, p->x0 + 1, p->y0 + 1, p->x1 - p->x0 - 2, p->y1 - p->y0 - 2, fill);
            if (over) ink = 0xFFFFFFFFu;
        }
        ui_label(d, font, charmap, p->text, p->x0 + 8, p->y0 + (p->y1 - p->y0 - 12) / 2, ink);
    }
    if (t->note[0]) ui_label(d, font, charmap, t->note, PX + 12, PY + PH - BTN_H - 34, 0xFF505050u);
}
