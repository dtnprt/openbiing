/* The graphics of the player's own game files as PNG, with a table that says where each one came from, for looking
 * at them and for replacement pictures. The result is game data: it stays on the player's computer. */
#ifndef BIING_EXPORT_H
#define BIING_EXPORT_H

typedef struct {
    int images, sprites, pictures, frames, fonts, failed;
} ExportCount;

/* Writes into out, which must not exist or be empty, and never into the game folder: images/NNNN.png (the game's
 * numbered images), sprites/L and sprites/N (the start programs'), pictures/ and animations/ (their full-screen
 * pictures and the animations over them), fonts/ (glyph sheets of 16 x 8 cells) and manifest.csv. 0, or -1 with a
 * message on stderr when nothing could be done; single items that fail are counted. */
int export_assets(const char *game, const char *out, ExportCount *count);

#endif
