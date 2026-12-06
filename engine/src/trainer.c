#include "trainer.h"

#include <stdio.h>
#include <string.h>

#include "inspector.h"
#include "menu.h"
#include "view.h"

#define PX 60
#define PY 84
#define PW 520
#define PH 332
#define ROW_H 24
#define ROWS 10
#define TOP_Y (PY + 34)
#define BTN_H 26
#define HOLD_FIRST_NS 450000000ull
#define HOLD_REPEAT_NS 70000000ull
#define MAX_ITEMS 64

enum { ACT_NONE, ACT_GROUP, ACT_RECORD, ACT_STEP, ACT_BACK, ACT_CLOSE, ACT_UP, ACT_DOWN };
enum { K_TEXT, K_ROW, K_BUTTON };

typedef struct {
    int x0, y0, x1, y1;
    int kind, act;
    int group, record, field; /* what the action is about */
    int64_t delta;
    char text[96];
} Item;

/* The groups of the inspector that have something to change, and the player's hospital: 0 */
static const int GROUPS[3] = {0, 1, 2};

static const char *const GERMAN[][2] = {
    {"Cash", "Geld"},
    {"Ward price divisor", "Preisteiler Bettenstation"},
    {"Intensive care price divisor", "Preisteiler Intensivstation"},
    {"Operation price divisor", "Preisteiler Operationen"},
    {"Equipment price divisor", "Preisteiler Ger\x84te"},
    {"Doctor price divisor", "Preisteiler \x8Erzte"},
    {"Nurse price divisor", "Preisteiler Schwestern"},
    {"Material price divisor", "Preisteiler Material"},
    {"Invoice base fee", "Rechnungs-Grundgeb\x81hr"},
    {"Training level", "Ausbildungsstufe"},
    {"Bust / job-specific attribute", "Oberweite / Berufsmerkmal"},
    {"Waist / golf handicap", "Taille / Golf-Handicap"},
    {"Hips / male hourly attribute", "H\x81" "fte / Stundenmerkmal"},
    {"Age", "Alter"},
    {"Height", "Gr\x94sse"},
    {"Weight", "Gewicht"},
    {"Specific course points", "Punkte Fachkurs"},
    {"General course points", "Punkte Allgemeinkurs"},
    {"Diligence", "Fleiss"},
    {"IQ", "IQ"},
    {"Experience", "Erfahrung"},
    {"Salary demand", "Gehaltsforderung"},
    {"Mood", "Stimmung"},
    {"Health", "Gesundheit"},
    {"Baseline health", "Grundgesundheit"},
    {"Blood", "Blut"},
};

static void field_label(int group, int field, int english, char *out, size_t size) {
    const char *en = inspector_field_name(group, field);
    int n;
    if (!english) {
        for (size_t i = 0; i < sizeof GERMAN / sizeof *GERMAN; i++)
            if (!strcmp(en, GERMAN[i][0])) {
                snprintf(out, size, "%s", GERMAN[i][1]);
                return;
            }
        if (sscanf(en, "Opinion of hospital %d", &n) == 1) {
            snprintf(out, size, "Meinung \x81" "ber Haus %d", n);
            return;
        }
    }
    snprintf(out, size, "%s", en);
}

/* The words on the window; english is the game's language. Index: 0 German, 1 English. */
static const char *word(int english, int id) {
    static const char *const w[][2] = {
        {"Trainer", "Trainer"},                        /* 0 */
        {"Krankenhaus", "Hospital"},                   /* 1 */
        {"Personal", "Staff"},                         /* 2 */
        {"Patienten", "Patients"},                     /* 3 */
        {"Zur\x81" "ck", "Back"},                      /* 4 */
        {"Schliessen", "Close"},                  /* 5 */
        {"Niemand da", "Nobody here"},                 /* 6 */
        {"Das Spiel steht still, solange das Fenster offen ist.", "The game stands still while this window is open."}, /* 7 */
    };
    return w[id][english != 0];
}

static void small_large(int64_t lo, int64_t hi, int64_t *small, int64_t *large) {
    int64_t range = hi - lo;
    if (range > 1000000) *small = 1000, *large = 100000;
    else if (range > 1000) *small = 1, *large = 100;
    else *small = 1, *large = 10;
}

/* the editable fields of a group, in order */
static int field_at(int group, int n) {
    int k = 0;
    for (int f = 0; f < (int)inspector_field_count(group); f++)
        if (inspector_field_range(group, f, NULL, NULL) && k++ == n) return f;
    return -1;
}
static int field_total(int group) {
    int k = 0;
    for (int f = 0; f < (int)inspector_field_count(group); f++) k += inspector_field_range(group, f, NULL, NULL);
    return k;
}

/* a record of the player's hospital that is in use; the game counts people from 1 (index 0 is "nobody") */
static int record_listed(const Biing *b, int group, size_t i) {
    if (group != 0 && i == 0) return 0;
    return inspector_record_hospital(b, group, i) == 0 && inspector_record_used(b, group, i);
}

/* the records of the player's hospital in a group; n-th match or -1 */
static int record_at(const Biing *b, int group, int n) {
    int k = 0;
    size_t total = inspector_record_count(b, group);
    for (size_t i = 0; i < total; i++)
        if (record_listed(b, group, i) && k++ == n) return (int)i;
    return -1;
}
static int record_total(const Biing *b, int group) {
    int k = 0;
    size_t total = inspector_record_count(b, group);
    for (size_t i = 0; i < total; i++) k += record_listed(b, group, i);
    return k;
}

static void add(Item *it, int *n, int x0, int y0, int x1, int y1, int kind, int act, const char *text) {
    if (*n >= MAX_ITEMS) return;
    Item *p = &it[(*n)++];
    memset(p, 0, sizeof *p);
    p->x0 = x0, p->y0 = y0, p->x1 = x1, p->y1 = y1, p->kind = kind, p->act = act;
    snprintf(p->text, sizeof p->text, "%s", text);
}

static int rows_total(const Trainer *t, const Biing *b) {
    if (t->level == TRAINER_TOP) return 3;
    if (t->level == TRAINER_LIST) return record_total(b, t->group);
    return field_total(t->group);
}

/* every item of the window as it stands */
static int build(const Trainer *t, const Biing *b, Item *it, int english) {
    int n = 0;
    char buf[96];
    int total = rows_total(t, b);
    int scroll = t->scroll;
    if (scroll > total - ROWS) scroll = total - ROWS;
    if (scroll < 0) scroll = 0;
    int shown = total - scroll < ROWS ? total - scroll : ROWS;
    int by = PY + PH - BTN_H - 8;
    if (t->level == TRAINER_TOP) {
        static const int labels[3] = {1, 2, 3};
        for (int i = 0; i < 3; i++) {
            add(it, &n, PX + 16, TOP_Y + i * (ROW_H + 6), PX + PW - 16, TOP_Y + i * (ROW_H + 6) + ROW_H, K_ROW, ACT_GROUP,
                word(english, labels[i]));
            it[n - 1].group = GROUPS[i];
        }
    } else if (t->level == TRAINER_LIST) {
        if (!total) add(it, &n, PX + 16, TOP_Y, PX + PW - 16, TOP_Y + ROW_H, K_TEXT, ACT_NONE, word(english, 6));
        for (int i = 0; i < shown; i++) {
            int rec = record_at(b, t->group, scroll + i);
            if (rec < 0) break;
            inspector_record_label(b, t->group, (size_t)rec, buf, sizeof buf);
            add(it, &n, PX + 16, TOP_Y + i * ROW_H, PX + PW - 56, TOP_Y + i * ROW_H + ROW_H - 2, K_ROW, ACT_RECORD, buf);
            it[n - 1].group = t->group, it[n - 1].record = rec;
        }
    } else {
        for (int i = 0; i < shown; i++) {
            int f = field_at(t->group, scroll + i);
            int64_t lo, hi, v = 0, small, large;
            if (f < 0 || !inspector_field_range(t->group, f, &lo, &hi)) break;
            inspector_get(b, t->group, (size_t)t->record, f, &v);
            small_large(lo, hi, &small, &large);
            int y = TOP_Y + i * ROW_H;
            field_label(t->group, f, english, buf, sizeof buf);
            add(it, &n, PX + 16, y, PX + 248, y + ROW_H - 2, K_TEXT, ACT_NONE, buf);
            const int64_t mult[4] = {-1, -1, 1, 1};
            for (int k = 0; k < 4; k++) { /* -- - value + ++ */
                int big = k == 0 || k == 3;
                int w = big ? 30 : 24;
                int x = k == 0 ? PX + 250 : k == 1 ? PX + 282 : k == 2 ? PX + 402 : PX + 428;
                snprintf(buf, sizeof buf, "%s%s", mult[k] < 0 ? "-" : "+", big ? (mult[k] < 0 ? "-" : "+") : "");
                add(it, &n, x, y, x + w, y + ROW_H - 2, K_BUTTON, ACT_STEP, buf);
                it[n - 1].group = t->group, it[n - 1].record = t->record, it[n - 1].field = f;
                it[n - 1].delta = mult[k] * (big ? large : small);
            }
            snprintf(buf, sizeof buf, "%lld", (long long)v);
            add(it, &n, PX + 310, y, PX + 400, y + ROW_H - 2, K_TEXT, ACT_NONE, buf);
        }
    }
    if (total > ROWS) {
        add(it, &n, PX + PW - 48, TOP_Y, PX + PW - 16, TOP_Y + 40, K_BUTTON, ACT_UP, "");
        add(it, &n, PX + PW - 48, TOP_Y + ROWS * ROW_H - 42, PX + PW - 16, TOP_Y + ROWS * ROW_H - 2, K_BUTTON, ACT_DOWN, "");
    }
    if (t->level != TRAINER_TOP) add(it, &n, PX + 16, by, PX + 136, by + BTN_H, K_BUTTON, ACT_BACK, word(english, 4));
    add(it, &n, PX + PW - 136, by, PX + PW - 16, by + BTN_H, K_BUTTON, ACT_CLOSE, word(english, 5));
    return n;
}

void trainer_open(Trainer *t) {
    memset(t, 0, sizeof *t);
    t->open = 1;
    t->level = TRAINER_TOP;
    t->hx = t->hy = -1;
}
void trainer_close(Trainer *t) { t->open = 0, t->hold = 0; }

int trainer_back(Trainer *t) {
    if (!t->open) return 0;
    t->hold = 0;
    if (t->level == TRAINER_FIELDS && t->group != 0) t->level = TRAINER_LIST;
    else if (t->level != TRAINER_TOP) t->level = TRAINER_TOP;
    else t->open = 0;
    t->scroll = 0;
    t->edits++;
    return 1;
}

static void apply(Trainer *t, Biing *b, const Item *a) {
    int64_t v, lo, hi;
    switch (a->act) {
    case ACT_GROUP:
        t->group = a->group, t->scroll = 0;
        if (a->group == 0) t->level = TRAINER_FIELDS, t->record = 0; /* the player's hospital */
        else t->level = TRAINER_LIST;
        break;
    case ACT_RECORD: t->level = TRAINER_FIELDS, t->record = a->record, t->scroll = 0; break;
    case ACT_STEP:
        if (inspector_get(b, a->group, (size_t)a->record, a->field, &v) || !inspector_field_range(a->group, a->field, &lo, &hi))
            break;
        v += a->delta;
        if (v < lo) v = lo;
        if (v > hi) v = hi;
        inspector_put(b, a->group, (size_t)a->record, a->field, v);
        break;
    case ACT_BACK: trainer_back(t); return;
    case ACT_CLOSE: trainer_close(t); break;
    case ACT_UP: t->scroll = t->scroll > ROWS ? t->scroll - ROWS : 0; break;
    case ACT_DOWN: t->scroll += ROWS; break;
    }
    if (t->scroll < 0) t->scroll = 0;
    int total = rows_total(t, b);
    if (t->scroll > total - ROWS) t->scroll = total > ROWS ? total - ROWS : 0;
    t->edits++;
}

int trainer_press(Trainer *t, Biing *b, float x, float y, uint64_t now) {
    if (!t->open) return 0;
    Item it[MAX_ITEMS];
    int n = build(t, b, it, program_english(&b->prog));
    for (int i = 0; i < n; i++) {
        if (it[i].act == ACT_NONE || x < (float)it[i].x0 || x >= (float)it[i].x1 || y < (float)it[i].y0 || y >= (float)it[i].y1)
            continue;
        if (it[i].act == ACT_STEP) {
            t->hold = 1, t->hold_act = it[i].act, t->hold_group = it[i].group, t->hold_record = it[i].record;
            t->hold_field = it[i].field, t->hold_delta = it[i].delta, t->hold_next = now + HOLD_FIRST_NS;
        } else if (it[i].act == ACT_UP || it[i].act == ACT_DOWN) {
            t->hold = 1, t->hold_act = it[i].act, t->hold_next = now + HOLD_FIRST_NS;
        }
        apply(t, b, &it[i]);
        return 1;
    }
    return 1; /* a press beside the buttons does nothing, and the game below does not get it */
}

void trainer_release(Trainer *t) { t->hold = 0; }

void trainer_hold(Trainer *t, Biing *b, int down, uint64_t now) {
    if (!t->open || !t->hold) return;
    if (!down) {
        trainer_release(t);
        return;
    }
    if (now < t->hold_next) return;
    Item a = {0};
    a.act = t->hold_act, a.group = t->hold_group, a.record = t->hold_record, a.field = t->hold_field, a.delta = t->hold_delta;
    apply(t, b, &a);
    t->hold_next = now + HOLD_REPEAT_NS;
}

void trainer_hover(Trainer *t, float x, float y) {
    int hx = (int)x, hy = (int)y;
    if (hx != t->hx || hy != t->hy) t->hx = hx, t->hy = hy;
}

int trainer_targets(const Trainer *t, const Biing *b, PointerTarget *out, int max) {
    Item it[MAX_ITEMS];
    int n = build(t, b, it, program_english(&b->prog)), k = 0;
    for (int i = 0; i < n && k < max; i++)
        if (it[i].act != ACT_NONE)
            out[k++] = (PointerTarget){(float)it[i].x0, (float)it[i].y0, (float)it[i].x1, (float)it[i].y1};
    return k;
}

uint64_t trainer_stamp(const Trainer *t) {
    if (!t->open) return 0;
    uint64_t h = 1469598103934665603ull;
    const unsigned parts[] = {(unsigned)t->level, (unsigned)t->group, (unsigned)t->record, (unsigned)t->scroll, t->edits,
                              (unsigned)t->hx, (unsigned)t->hy};
    for (size_t i = 0; i < sizeof parts / sizeof *parts; i++) h = (h ^ parts[i]) * 1099511628211ull;
    return h | 1;
}

static void draw_triangle(uint32_t *d, int x, int y, int w, int up, uint32_t c) {
    for (int j = 0; j < 8; j++) {
        int half = up ? j : 7 - j, row = up ? y + j : y + j;
        ui_box(d, x + w / 2 - half, row, 2 * half + 1, 1, c);
    }
}

void trainer_draw(const Trainer *t, const Biing *b, uint32_t *d, const Font *font, const uint8_t *charmap, int english) {
    if (!t->open) return;
    Item it[MAX_ITEMS];
    int n = build(t, b, it, english);
    char buf[96];
    ui_box(d, PX, PY, PW, PH, 0xFF000000u);
    ui_box(d, PX + 1, PY + 1, PW - 2, PH - 2, 0xFFC0C0C0u);
    ui_box(d, PX + 1, PY + 1, PW - 2, 24, 0xFF000080u);
    if (t->level == TRAINER_TOP) snprintf(buf, sizeof buf, "%s", word(english, 0));
    else if (t->level == TRAINER_LIST) snprintf(buf, sizeof buf, "%s - %s", word(english, 0), word(english, t->group == 1 ? 2 : 3));
    else {
        char name[64];
        inspector_record_label(b, t->group, (size_t)t->record, name, sizeof name);
        snprintf(buf, sizeof buf, "%s - %s", word(english, 0), name);
    }
    ui_label(d, font, charmap, buf, PX + 12, PY + 7, 0xFFFFFFFFu);
    for (int i = 0; i < n; i++) {
        const Item *p = &it[i];
        int over = p->act != ACT_NONE && t->hx >= p->x0 && t->hx < p->x1 && t->hy >= p->y0 && t->hy < p->y1;
        uint32_t ink = 0xFF000000u;
        if (p->kind == K_ROW || p->kind == K_BUTTON) {
            ui_box(d, p->x0, p->y0, p->x1 - p->x0, p->y1 - p->y0, 0xFF000000u);
            ui_box(d, p->x0 + 1, p->y0 + 1, p->x1 - p->x0 - 2, p->y1 - p->y0 - 2, over ? 0xFF000080u : 0xFFD8D8D8u);
            if (over) ink = 0xFFFFFFFFu;
        }
        if (p->act == ACT_UP || p->act == ACT_DOWN) {
            draw_triangle(d, p->x0 + 8, (p->y0 + p->y1) / 2 - 4, 16, p->act == ACT_UP, ink);
            continue;
        }
        if (!p->text[0]) continue;
        int tx = p->x0 + (p->kind == K_BUTTON && p->act == ACT_STEP ? 6 : 8);
        if (p->kind == K_BUTTON && p->act != ACT_STEP) tx = p->x0 + 12;
        ui_label(d, font, charmap, p->text, tx, p->y0 + (p->y1 - p->y0 - 12) / 2, ink);
    }
    ui_label(d, font, charmap, word(english, 7), PX + 16, PY + PH - 52, 0xFF505050u);
}
