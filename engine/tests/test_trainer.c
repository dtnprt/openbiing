/* The in-game trainer (trainer.h): navigation, the editing rules and the pointer targets, on a synthetic world. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "inspector.h"
#include "trainer.h"

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "[FAIL] line %d: %s\n", __LINE__, #x); failures++; } } while (0)

/* the window's geometry as trainer.c lays it out */
#define PX 60
#define TOP_Y 118
#define ROW_H 24

static uint8_t *staff(Biing *b, int i) { return b->world.block[BLK_STAFF] + (size_t)i * 32; }

int main(void) {
    static Biing b;
    Trainer t;
    CHECK(!world_alloc(&b.world));
    world_set_cash(&b.world, 0, 1000);
    /* two staff records: 1 is the player's, 2 belongs to another hospital; 0 is the game's "nobody" */
    uint8_t *s1 = staff(&b, 1), *s2 = staff(&b, 2);
    s1[3] = 0, s1[8] = 30, s1[14] = 50;
    s2[3] = 3, s2[8] = 40;
    staff(&b, 0)[3] = 0; /* an empty slot has hospital byte 0 as well */

    CHECK(!trainer_back(&t) || 1);
    trainer_open(&t);
    CHECK(t.open && t.level == TRAINER_TOP && trainer_stamp(&t) != 0);
    PointerTarget tg[64];
    CHECK(trainer_targets(&t, &b, tg, 64) == 4); /* three groups and "close" */
    for (int i = 0; i < 4; i++) CHECK(tg[i].x1 > tg[i].x0 && tg[i].y1 > tg[i].y0);

    /* the hospital: cash goes up by a thousand, the big button by a hundred thousand, held it repeats */
    trainer_press(&t, &b, PX + 100, TOP_Y + 6, 0);
    CHECK(t.level == TRAINER_FIELDS && t.group == 0);
    unsigned before = t.edits;
    trainer_press(&t, &b, PX + 410, TOP_Y + 6, 0); /* "+" of the first row */
    CHECK(world_cash(&b.world, 0) == 2000 && t.edits != before);
    trainer_release(&t);
    trainer_press(&t, &b, PX + 435, TOP_Y + 6, 1000); /* "++" */
    CHECK(world_cash(&b.world, 0) == 102000);
    trainer_hold(&t, &b, 1, 1000 + 100000000ull); /* too early */
    CHECK(world_cash(&b.world, 0) == 102000);
    trainer_hold(&t, &b, 1, 1000 + 500000000ull);
    CHECK(world_cash(&b.world, 0) == 202000);
    trainer_hold(&t, &b, 0, 1000 + 600000000ull); /* released: stops */
    trainer_hold(&t, &b, 1, 1000 + 900000000ull);
    CHECK(world_cash(&b.world, 0) == 202000 && !t.hold);
    trainer_press(&t, &b, PX + 255, TOP_Y + 6, 0); /* "--" */
    CHECK(world_cash(&b.world, 0) == 102000);
    trainer_release(&t);
    /* a divisor stays inside the inspector's range */
    for (int i = 0; i < 8; i++) trainer_press(&t, &b, PX + 255, TOP_Y + 6 + ROW_H, 0), trainer_release(&t);
    CHECK(world_hospital(&b.world, 0)[0x20] >= 1);

    /* back to the top, then the staff: only the player's, not the empty slot or the other hospital's */
    CHECK(trainer_back(&t) && t.level == TRAINER_TOP);
    trainer_press(&t, &b, PX + 100, TOP_Y + 36 + 6, 0);
    CHECK(t.level == TRAINER_LIST && t.group == 1);
    CHECK(trainer_targets(&t, &b, tg, 64) == 1 + 1 + 1); /* one person, "back", "close" */
    trainer_press(&t, &b, PX + 100, TOP_Y + 6, 0);
    CHECK(t.level == TRAINER_FIELDS && t.record == 1);
    /* Age is the fifth editable field of a staff record: 30 -> 31, then 10 down, then stops at 18 */
    int row = 4;
    trainer_press(&t, &b, PX + 410, (float)(TOP_Y + row * ROW_H + 6), 0);
    trainer_release(&t);
    CHECK(s1[8] == 31);
    trainer_press(&t, &b, PX + 255, (float)(TOP_Y + row * ROW_H + 6), 0);
    trainer_release(&t);
    CHECK(s1[8] == 21);
    for (int i = 0; i < 3; i++) trainer_press(&t, &b, PX + 290, (float)(TOP_Y + row * ROW_H + 6), 0), trainer_release(&t);
    CHECK(s1[8] == 18);
    CHECK(s2[8] == 40 && staff(&b, 1)[14] == 50); /* nobody else changed */

    /* a press beside every button does nothing, and the trainer still takes it */
    unsigned e = t.edits;
    CHECK(trainer_press(&t, &b, 5, 5, 0) == 1 && t.edits == e);
    /* back out: fields, list, top, closed */
    CHECK(trainer_back(&t) && t.level == TRAINER_LIST);
    CHECK(trainer_back(&t) && t.level == TRAINER_TOP);
    CHECK(trainer_back(&t) && !t.open);
    CHECK(trainer_stamp(&t) == 0 && trainer_targets(&t, &b, tg, 64) >= 0);
    CHECK(!trainer_press(&t, &b, 100, 100, 0)); /* closed: the press belongs to the game */
    world_free(&b.world);
    if (failures) return 1;
    puts("[OK] trainer");
    return 0;
}
