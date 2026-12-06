/* Opt-in live inspector. Commands run on the game thread, between frames.
 * Protocol and field definitions are independent of the deterministic control API.
 * No arbitrary writes: only named scalar fields, while paused, with an expected old value. */
#ifndef BIING_INSPECTOR_H
#define BIING_INSPECTOR_H
#include "game.h"
#include <stdio.h>

typedef struct {
    int paused;
    unsigned steps;
    uint64_t seq, frames, edits;
} Inspector;
/* Emit one JSON line. NULL command is the ready message. Returns nonzero on output failure.
 * Commands: status, schema, list:G, read:G:I, raw:B:OFFSET,
 * pause, resume, step:N (1..50), set:G:I:F:EXPECTED:VALUE, save:PATH, load:PATH, quit.
 * Loading requires paused/idle state, returns to the office and resets the edit count.
 * Group, record, field and block numbers are zero-based. */
int inspector_command(Inspector *in, Biing *b, const char *command, FILE *out);
int inspector_error(Inspector *in, Biing *b, const char *error, FILE *out);

/* The same groups, fields and rules for the in-game trainer (trainer.c): no protocol, no pause test (the trainer
 * stops the game itself). Group, record and field numbers are those of the protocol; only writable fields change, and
 * only to a value inside their range. */
int inspector_group_count(void);
size_t inspector_field_count(int group);
const char *inspector_field_name(int group, int field);
int inspector_field_range(int group, int field, int64_t *lo, int64_t *hi); /* 1 if the field is writable */
size_t inspector_record_count(const Biing *b, int group);
int inspector_record_hospital(const Biing *b, int group, size_t record); /* -1: none (an applicant, a patient at home) */
int inspector_record_used(const Biing *b, int group, size_t record); /* 0 for an empty slot (all bytes zero) */
/* the record's name in the game's own characters, '\0'-terminated; returns its length */
size_t inspector_record_label(const Biing *b, int group, size_t record, char *out, size_t size);
int inspector_get(const Biing *b, int group, size_t record, int field, int64_t *value); /* 0 or -1 */
int inspector_put(Biing *b, int group, size_t record, int field, int64_t value); /* 0, or -1 if out of range */
#endif
