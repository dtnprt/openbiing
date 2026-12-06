/* The host MIDI output (midi_host.h): the built-in synthesizer opens, takes a message that sounds nothing (all notes
 * off on every channel) and closes; "none" and an unknown name open nothing. Exit 77 (skipped) where the system has
 * no output to open (Linux, or a session without one). Nothing audible is sent. */
#include <stdio.h>
#include <stdlib.h>

#include <SDL3/SDL.h>

#include "midi_host.h"
#include "midi_sf2.h"

int main(void) {
    int failures = 0;
    SDL_Init(SDL_INIT_AUDIO); /* the SoundFont synthesizer plays through SDL (the test runs with the dummy driver) */
    if (midi_host_open("none")) fprintf(stderr, "[FAIL] \"none\" opened an output\n"), failures++;
    if (midi_host_open("no output is called like this 7f3a")) fprintf(stderr, "[FAIL] an unknown name opened\n"), failures++;
    /* a SoundFont named by BIING_SOUNDFONT: a note must make sound, and silence must follow all-notes-off */
    if (getenv("BIING_SOUNDFONT")) {
        MidiSf2 *s = midi_sf2_open(NULL);
        if (!s) fprintf(stderr, "[FAIL] the SoundFont did not open\n"), failures++;
        else {
            static int16_t buf[2 * 22050];
            const uint8_t prog[2] = {0xC0, 0}, on[3] = {0x90, 60, 100}, off[3] = {0xB0, 0x78, 0}; /* all sound off */
            midi_sf2_send(s, prog, 2);
            midi_sf2_send(s, on, 3);
            midi_sf2_render(s, buf, 22050);
            int peak = 0;
            for (int i = 0; i < 2 * 22050; i++) peak = abs(buf[i]) > peak ? abs(buf[i]) : peak;
            midi_sf2_send(s, off, 3);
            midi_sf2_render(s, buf, 4410);
            midi_sf2_render(s, buf, 4410);
            int tail = 0;
            for (int i = 0; i < 2 * 4410; i++) tail = abs(buf[i]) > tail ? abs(buf[i]) : tail;
            if (peak < 500 || tail > 8) fprintf(stderr, "[FAIL] SoundFont: note peak %d, after sound off %d\n", peak, tail), failures++;
            else printf("[OK] %s: note peak %d, silent after all sound off\n", midi_sf2_name(s), peak);
            midi_sf2_close(s);
        }
    }
    MidiHost *h = midi_host_open(NULL);
    if (!h) {
        printf("[SKIP] no MIDI output to open here\n");
        return failures ? 1 : 77;
    }
    if (!midi_host_name(h)[0]) fprintf(stderr, "[FAIL] the output has no name\n"), failures++;
    for (int ch = 0; ch < 16; ch++) {
        uint8_t off[3] = {(uint8_t)(0xB0 + ch), 0x7B, 0x00};
        midi_host_send(h, off, 3);
    }
    midi_host_close(h);
    if (failures) return 1;
    printf("[OK] midi_host: opened %s, closed\n", "the built-in synthesizer");
    return 0;
}
