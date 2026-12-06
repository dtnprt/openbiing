/* A software synthesizer for the MIDI music: TinySoundFont plays a SoundFont (.sf2) into its own SDL audio stream.
 * The window build uses it where the host has no MIDI synthesizer of its own (Linux, Android, Switch), and anywhere
 * when the player puts a SoundFont into game/mods (midi_host.h). No SoundFont is part of the engine's code; the
 * player's own or a freely licensed one is read from disk.
 *
 * A SoundFont is looked for in this order: the file BIING_SOUNDFONT names; mods/soundfont.sf2; the first *.sf2 (by
 * name) in mods/soundfonts/; soundfont/default.sf2 next to the program. The synthesizer is General MIDI: a GM reset
 * sets it up, other SysEx (the MT-32's, GS) is ignored, so an MT-32 score is only approximately right. */
#ifndef BIING_MIDI_SF2_H
#define BIING_MIDI_SF2_H

#include <stdint.h>

typedef struct MidiSf2 MidiSf2;

/* Finds and loads a SoundFont (mods_dir may be NULL) and starts the audio stream; NULL with a message in stderr when
 * there is none or the audio device cannot be opened. SDL's audio subsystem must be initialised. */
MidiSf2 *midi_sf2_open(const char *mods_dir);
/* 1 if a SoundFont for midi_sf2_open exists (it is not loaded). */
int midi_sf2_available(const char *mods_dir);
/* The loaded file's name, for messages. */
const char *midi_sf2_name(const MidiSf2 *s);
/* One whole MIDI message (midi_host.h); safe to call while the audio thread renders. */
void midi_sf2_send(MidiSf2 *s, const uint8_t *msg, int len);
/* Renders frames of 44.1 kHz interleaved stereo (what the audio thread does; for tests and listening samples). */
void midi_sf2_render(MidiSf2 *s, int16_t *out, int frames);
void midi_sf2_close(MidiSf2 *s);

#endif
