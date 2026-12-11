/* The debug window of the window build (F12): jump into any room, change the clock and the cash, open the trainer,
 * choose the mod and take a screenshot (F10 does that too, at any time). It is for testing pictures and the game's
 * flow, not part of the original. The game stands still while it is open. Display coordinates; no SDL here. */
#ifndef BIING_DEBUG_H
#define BIING_DEBUG_H

#include <stdint.h>

#include "game.h"
#include "pointer.h"
#include "text.h"

enum { DEBUG_ROOMS, DEBUG_VALUES, DEBUG_MODS, DEBUG_PAGES };
/* what debug_press leaves to the caller */
enum { DEBUG_DONE, DEBUG_OPEN_TRAINER, DEBUG_PICK_MOD, DEBUG_SHOT };

#define DEBUG_MODS_MAX 24

typedef struct {
    int open, page;
    int hx, hy;
    unsigned edits;
    /* the mods to choose from (filled by the caller): names as Settings.mod, "" = mods off */
    char mods[DEBUG_MODS_MAX][64];
    int nmods, mod_current, mod_pick; /* mod_pick: the index chosen, for DEBUG_PICK_MOD */
    char note[96]; /* a line at the bottom, e.g. where the last screenshot went */
} Debug;

/* The rooms the window can jump to: the background's image number, the screen and how to get there. */
typedef struct {
    int image, screen;
    uint32_t routine; /* the original's routine that shows the room, or 0: then the background is drawn and the screen set */
    const char *de, *en;
} DebugRoom;
extern const DebugRoom DEBUG_ROOMS_LIST[];
extern const int DEBUG_ROOM_COUNT;

void debug_toggle(Debug *t);
/* jumps into room i of DEBUG_ROOMS_LIST */
/* After a mod change: the room shown drawn again, so the frame buffer holds the new mod's pictures (a jump to the
 * room it is, from the list); 0 when the screen is none of the list's. */
int debug_redraw_room(Biing *b);
void debug_goto_room(Biing *b, int i);
/* a press at (x, y); the window takes every press while it is open. Returns a DEBUG_ action for the caller. */
int debug_press(Debug *t, Biing *b, float x, float y);
void debug_hover(Debug *t, float x, float y);
int debug_targets(const Debug *t, const Biing *b, PointerTarget *out, int max);
uint64_t debug_stamp(const Debug *t);
void debug_draw(const Debug *t, const Biing *b, uint32_t *display, const Font *font, const uint8_t *charmap, int english);

#endif
