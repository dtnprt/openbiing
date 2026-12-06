/* What the window build needs to run as a self-contained application on desktops, phones and the Switch: finding
 * the player's game folder without a command line, and gamepad and touch input as a mouse. */
#ifndef BIING_HOST_H
#define BIING_HOST_H
#include <SDL3/SDL.h>
#include <stddef.h>

#include "pointer.h"
#include "view.h"

/* BIING_HANDHELD: a Linux build for handhelds (Miyoo, Knulli): full screen, pad and touch as a mouse */
#if defined(SDL_PLATFORM_ANDROID) || defined(__SWITCH__) || defined(BIING_HANDHELD)
#define PORTABLE_HANDHELD 1
#else
#define PORTABLE_HANDHELD 0
#endif

/* The game folder (the one with BIPRO.EXE and DATA) for a start without one: BIING_GAME, else "game" next to the
 * application or in the platform's data folder. Returns 0 and fills buf, or -1 after telling the user where the
 * folder belongs. */
int portable_find_game(char *buf, size_t n);

/* SDL_PollEvent with coordinates already converted to the 640x480 picture, and with fingers and gamepads turned into
 * mouse events. */
int portable_poll(SDL_Window *win, SDL_Renderer *ren, SDL_Event *ev);

/* The last pointing was a finger (on a handheld also: nothing has pointed yet), so the picture needs no pointer; a
 * mouse or a gamepad brings it back. */
int portable_pointer_hidden(void);

/* The places the direction keys of a pad lead to: fills out with up to max targets (in the 640x480 picture) for the
 * screen now shown and returns how many. A press jumps the pointer to the nearest one in that direction (held, it
 * repeats); where none lies that way the keys move the pointer slowly, as before. NULL: no targets. */
typedef int (*PortableTargets)(void *ctx, PointerTarget *out, int max);
void portable_set_targets(PortableTargets fn, void *ctx);

/* The picture's place while the renderer has no logical presentation; NULL when SDL's presentation does the job. */
void portable_set_view(const ViewLayout *layout);
#endif
