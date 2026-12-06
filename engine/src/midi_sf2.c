/* The SoundFont synthesizer (midi_sf2.h): TinySoundFont, MIT, engine/third_party/tinysoundfont. */
#include "midi_sf2.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__)
#pragma GCC diagnostic push /* the vendored header is not written to this project's warning level */
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wdouble-promotion"
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define TSF_IMPLEMENTATION
#include "tinysoundfont/tsf.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#define RATE 44100
#define VOICES 64
#define GAIN_DB (-3.0f) /* a little headroom: sixteen channels add up */
#define CHUNK 1024      /* frames rendered at a time */

struct MidiSf2 {
    tsf *synth;
    SDL_AudioStream *stream;
    SDL_Mutex *lock; /* the game thread sends, the audio thread renders */
    char name[256];
};

static int has_suffix(const char *s, const char *suffix) {
    size_t a = strlen(s), b = strlen(suffix);
    return a >= b && !SDL_strcasecmp(s + a - b, suffix);
}

static int is_file(const char *path) {
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE;
}

/* The path of the SoundFont to use, or 0. */
static int find(const char *mods_dir, char *out, size_t n) {
    const char *env = getenv("BIING_SOUNDFONT");
    if (env && *env) {
        snprintf(out, n, "%s", env);
        return is_file(out);
    }
    if (mods_dir && *mods_dir) {
        snprintf(out, n, "%s/soundfont.sf2", mods_dir);
        if (is_file(out)) return 1;
        char dir[512];
        snprintf(dir, sizeof dir, "%s/soundfonts", mods_dir);
        int count = 0;
        char **list = SDL_GlobDirectory(dir, "*.sf2", SDL_GLOB_CASEINSENSITIVE, &count);
        if (list) {
            const char *best = NULL;
            for (int i = 0; i < count; i++)
                if (has_suffix(list[i], ".sf2") && (!best || SDL_strcasecmp(list[i], best) < 0)) best = list[i];
            if (best) snprintf(out, n, "%s/%s", dir, best);
            int found = best != NULL;
            SDL_free(list);
            if (found) return 1;
        }
    }
    const char *base = SDL_GetBasePath();
    if (base) {
        snprintf(out, n, "%ssoundfont/default.sf2", base);
        if (is_file(out)) return 1;
    }
    return 0;
}

int midi_sf2_available(const char *mods_dir) {
    char path[1024];
    return find(mods_dir, path, sizeof path);
}

static void reset_channels(tsf *f) {
    tsf_reset(f);
    for (int c = 0; c < 16; c++) tsf_channel_set_presetnumber(f, c, 0, c == 9); /* channel 10 plays drums */
}

void midi_sf2_render(MidiSf2 *s, int16_t *out, int frames) {
    SDL_LockMutex(s->lock);
    tsf_render_short(s->synth, out, frames, 0);
    SDL_UnlockMutex(s->lock);
}

static void SDLCALL render(void *user, SDL_AudioStream *stream, int additional, int total) {
    (void)total;
    MidiSf2 *s = user;
    short buf[CHUNK * 2];
    while (additional > 0) {
        int frames = additional / 4 < CHUNK ? additional / 4 : CHUNK;
        if (frames <= 0) break;
        midi_sf2_render(s, buf, frames);
        SDL_PutAudioStreamData(stream, buf, frames * 4);
        additional -= frames * 4;
    }
}

MidiSf2 *midi_sf2_open(const char *mods_dir) {
    char path[1024];
    if (!find(mods_dir, path, sizeof path)) {
        fprintf(stderr, "[WARN] MIDI: no SoundFont found (put one at game/mods/soundfont.sf2, or name it in "
                        "BIING_SOUNDFONT); no MIDI music\n");
        return NULL;
    }
    MidiSf2 *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    s->synth = tsf_load_filename(path);
    if (!s->synth) {
        fprintf(stderr, "[WARN] MIDI: cannot read the SoundFont %s; no MIDI music\n", path);
        free(s);
        return NULL;
    }
    tsf_set_output(s->synth, TSF_STEREO_INTERLEAVED, RATE, GAIN_DB);
    tsf_set_max_voices(s->synth, VOICES);
    reset_channels(s->synth);
    s->lock = SDL_CreateMutex();
    SDL_AudioSpec spec = {SDL_AUDIO_S16, 2, RATE};
    s->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, render, s);
    if (!s->lock || !s->stream) {
        fprintf(stderr, "[WARN] MIDI: no audio stream for the SoundFont: %s; no MIDI music\n", SDL_GetError());
        midi_sf2_close(s);
        return NULL;
    }
    const char *slash = strrchr(path, '/');
    snprintf(s->name, sizeof s->name, "SoundFont %.240s", slash ? slash + 1 : path);
    SDL_ResumeAudioStreamDevice(s->stream);
    return s;
}

const char *midi_sf2_name(const MidiSf2 *s) { return s ? s->name : ""; }

void midi_sf2_send(MidiSf2 *s, const uint8_t *msg, int len) {
    if (!s || len <= 0) return;
    SDL_LockMutex(s->lock);
    tsf *f = s->synth;
    if (msg[0] == 0xF0) {
        /* GM system on: F0 7E <device> 09 01 F7 */
        if (len >= 6 && msg[1] == 0x7E && msg[3] == 0x09 && msg[4] == 0x01) reset_channels(f);
    } else if (msg[0] >= 0x80 && msg[0] < 0xF0) {
        int ch = msg[0] & 15, a = len > 1 ? msg[1] & 0x7F : 0, b = len > 2 ? msg[2] & 0x7F : 0;
        switch (msg[0] & 0xF0) {
        case 0x80: tsf_channel_note_off(f, ch, a); break;
        case 0x90:
            if (b) tsf_channel_note_on(f, ch, a, (float)b / 127.0f);
            else tsf_channel_note_off(f, ch, a);
            break;
        case 0xB0: tsf_channel_midi_control(f, ch, a, b); break;
        case 0xC0: tsf_channel_set_presetnumber(f, ch, a, ch == 9); break;
        case 0xE0: tsf_channel_set_pitchwheel(f, ch, a | b << 7); break;
        default: break; /* key and channel pressure: not used */
        }
    }
    SDL_UnlockMutex(s->lock);
}

void midi_sf2_close(MidiSf2 *s) {
    if (!s) return;
    if (s->stream) SDL_DestroyAudioStream(s->stream); /* stops the audio thread's callback first */
    if (s->synth) tsf_close(s->synth);
    if (s->lock) SDL_DestroyMutex(s->lock);
    free(s);
}
