/* The trainer inside the game: "Hilfe" > "Trainer" in the desktop's menu bar opens a window over the display in which
 * the player's own hospital, staff and patients can be looked at and changed (the values the inspector knows, with the
 * inspector's ranges; inspector.h). The game stands still while it is open. One list of buttons serves drawing, the
 * pointer, touch and the pad's direction keys alike. Display coordinates; no SDL here. */
#ifndef BIING_TRAINER_H
#define BIING_TRAINER_H

#include <stdint.h>

#include "game.h"
#include "pointer.h"
#include "text.h"

enum { TRAINER_TOP, TRAINER_LIST, TRAINER_FIELDS };

typedef struct {
    int open;
    int level;          /* TRAINER_ */
    int group;          /* inspector group: 0 hospitals, 1 staff, 2 patients */
    int record;         /* at TRAINER_FIELDS */
    int scroll;         /* first row shown */
    unsigned edits;     /* counts every change, so that the picture is drawn anew */
    int hx, hy;         /* where the pointer is, for the highlight */
    int hold;           /* a value button is held: repeat it */
    int hold_act, hold_field, hold_group, hold_record;
    int64_t hold_delta;
    uint64_t hold_next; /* ns */
} Trainer;

void trainer_open(Trainer *t);
void trainer_close(Trainer *t);
/* one step back (list, then top, then closed); 1 if the trainer was open */
int trainer_back(Trainer *t);
/* a press of the left button at (x, y), display coordinates; the trainer takes every press while it is open (returns
 * 1 then). `now` in ns. */
int trainer_press(Trainer *t, Biing *b, float x, float y, uint64_t now);
void trainer_release(Trainer *t);
/* a held value button repeats; call once per pass with the time in ns and whether the button is down */
void trainer_hold(Trainer *t, Biing *b, int down, uint64_t now);
void trainer_hover(Trainer *t, float x, float y);
/* what the direction keys can visit */
int trainer_targets(const Trainer *t, const Biing *b, PointerTarget *out, int max);
/* a number that changes whenever the window looks different */
uint64_t trainer_stamp(const Trainer *t);
void trainer_draw(const Trainer *t, const Biing *b, uint32_t *display, const Font *font, const uint8_t *charmap,
                  int english);
#endif
