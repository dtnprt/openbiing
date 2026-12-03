/* The window build's automatic save: an ordinary save game beside the nine slots, which it never touches. */
#ifndef BIING_AUTOSAVE_H
#define BIING_AUTOSAVE_H

#include "game.h"

#define AUTOSAVE_FILE "GAMES/AUTOSAVE"
#define AUTOSAVE_PREVIOUS "GAMES/AUTOSAVE.OLD" /* the last one of the run before this one */
#define AUTOSAVE_PERIOD (60 * 50)              /* timer interrupts with the clock running */
#define AUTOSAVE_MINIMUM (10 * 50)             /* so much play before leaving the application saves */

typedef struct {
    int played;  /* interrupts of play since the start, the last save or the last load */
    int kept;    /* the previous run's save has been moved aside */
} Autosave;

/* Once per timer interrupt: saves after each AUTOSAVE_PERIOD of play. */
void autosave_interrupt(Autosave *a, Biing *b);
/* The application is left (closed or put in the background): saves if there was play worth keeping. */
void autosave_leave(Autosave *a, Biing *b);
/* The state is a running game that can be gone back to: not the title, an ending or a lost game. */
int autosave_possible(const Biing *b);
#endif
