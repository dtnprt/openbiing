/* The window build's own menus under the desktop's "Datei", "Optionen" and "Fenster", and the settings they keep.
 * The original's menu bar is only part of the desktop's picture; these menus are drawn over the display, never into
 * the game's buffer, so headless pictures and saved games are not affected. Coordinates are the display's. */
#ifndef BIING_MENU_H
#define BIING_MENU_H

#include "pointer.h"
#include "text.h"
#include "view.h"

typedef struct {
    int view, filter; /* view.h */
    int skip_notice, skip_intro, skip_title; /* at the next start */
    int clean_sound; /* at once (mixer.h) */
    int background; /* the rooms' background sounds, at once (sound.h) */
    int autosave;   /* autosave.h */
    int mods;       /* replacement pictures, at once (mods.h) */
    char mod[64];   /* which: a NAME.biingmod in game/mods, MODS_FOLDER for game/mods/images, "" not chosen yet */
} Settings;

#define MODS_FOLDER "images"


/* Lines "name value". A missing file or line leaves the default: VIEW_SLIGHT, FILTER_SHARP, nothing skipped, clean sound with background sounds, autosave and mods, no mod chosen. */
void settings_load(const char *path, Settings *s);
int settings_save(const char *path, const Settings *s); /* 0 or -1 */

enum { MENU_NONE = -1, MENU_FILE, MENU_OPTIONS, MENU_WINDOW, MENU_HELP, MENU_COUNT };
/* "Hilfe": the trainer */
enum { HELP_TRAINER, HELP_ITEMS };
enum { FILE_LOAD, FILE_SAVE, FILE_AUTO, FILE_PREVIOUS, FILE_QUIT, FILE_ITEMS };
/* "Fenster": the VIEW_ lines, then the FILTER_ lines */
#define WINDOW_ITEMS (VIEW_COUNT + FILTER_COUNT)
enum { OPTION_NOTICE, OPTION_INTRO, OPTION_TITLE, OPTION_SOUND, OPTION_BACKGROUND, OPTION_AUTOSAVE, OPTION_MODS, OPTION_MOD_PICK, OPTION_ITEMS };

/* The places the pad's direction keys visit (display coordinates): the three titles, and with a menu open its lines
 * too; returns how many were written. */
int menu_targets(int open_menu, PointerTarget *out, int max);
int menu_title(float x, float y); /* the menu whose title is at the point, or MENU_NONE */
int menu_items(int menu);
int menu_item(int menu, float x, float y); /* the open menu's line at the point, or -1 */
/* a line of "Optionen" or "Fenster" applied to the settings; "Datei" lines and OPTION_MOD_PICK are the caller's */
void menu_apply(int menu, int item, Settings *s);
/* the menus' own drawing, for the trainer's window (display coordinates; text in the game's characters) */
void ui_box(uint32_t *display, int x, int y, int w, int h, uint32_t colour);
void ui_label(uint32_t *display, const Font *font, const uint8_t *charmap, const char *text, int x, int y, uint32_t colour);
/* grey: bit i set = line i has nothing to do */
void menu_draw(uint32_t *display, const Font *font, const uint8_t *charmap, int menu, const Settings *s, int hover,
               unsigned grey, int english);
#endif
