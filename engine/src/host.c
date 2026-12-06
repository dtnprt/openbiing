/* Gamepad: left stick moves the pointer, the d-pad moves it slowly, A is the left and B the right button,
 * Y opens or closes the on-screen keyboard (for the high-score name), Minus + Plus quits.
 * Touch: the first finger is the mouse; a tap with three fingers opens or closes the keyboard. */
#include "host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "pointer.h"

#define STICK_SPEED 520.0f /* picture pixels per second at full deflection */
#define DPAD_SPEED 90.0f
#define DEAD_ZONE 0.18f

static int is_game(const char *dir) {
    char path[1200];
    struct stat st;
    snprintf(path, sizeof path, "%s/BIPRO.EXE", dir);
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static int candidate(char *buf, size_t n, const char *dir, const char *sub) {
    if (!dir || !*dir) return 0;
    size_t len = strlen(dir);
    snprintf(buf, n, "%s%s%s", dir, dir[len - 1] == '/' || dir[len - 1] == '\\' ? "" : "/", sub);
    return is_game(buf);
}

int portable_find_game(char *buf, size_t n) {
    const char *env = getenv("BIING_GAME");
    if (env && *env) {
        snprintf(buf, n, "%s", env);
        return 0;
    }
    char where[1200];
#if defined(SDL_PLATFORM_ANDROID)
    const char *ext = SDL_GetAndroidExternalStoragePath();
    if (candidate(buf, n, ext, "game")) return 0;
    snprintf(where, sizeof where, "%s/game", ext ? ext : "(no external storage)");
#elif defined(__SWITCH__)
    if (candidate(buf, n, "sdmc:/switch/biing", "game")) return 0;
    snprintf(where, sizeof where, "sdmc:/switch/biing/game");
#else
    const char *base = SDL_GetBasePath();
    if (candidate(buf, n, base, "game")) return 0;
#ifdef SDL_PLATFORM_APPLE
    /* inside Biing.app the base path is Contents/Resources: also look next to the application */
    if (candidate(buf, n, base, "../../../game")) return 0;
#endif
    if (candidate(buf, n, ".", "game")) return 0;
    char *pref = SDL_GetPrefPath("biing-engine", "Biing");
    int found = pref && candidate(buf, n, pref, "game");
    snprintf(where, sizeof where, "\"game\" next to the program, or %sgame", pref ? pref : "?/");
    SDL_free(pref);
    if (found) return 0;
#endif
    char msg[1600];
    snprintf(msg, sizeof msg,
             "No game files found.\n\nCopy the folder with BIPRO.EXE and DATA of your own copy of Biing! "
             "(disk version 1.4 or GOG) to:\n%s", where);
    fprintf(stderr, "[FAIL] %s\n", msg);
    if (!getenv("BIING_NO_DIALOG")) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Biing!", msg, NULL);
    return -1;
}

/* ---- input ----------------------------------------------------------------------------------- */

static Pointer ptr;
static int ready, moved, fingers;
static SDL_FingerID mouse_finger;
static int have_finger, quit_asked;
static SDL_Gamepad *pad;
static Uint64 last_ms;
static float sent_x, sent_y;

static void toggle_keyboard(SDL_Window *win) {
    if (SDL_TextInputActive(win)) SDL_StopTextInput(win);
    else SDL_StartTextInput(win);
}

static ViewLayout view;
static int have_view;
static int by_finger = PORTABLE_HANDHELD;

int portable_pointer_hidden(void) { return by_finger; }

void portable_set_view(const ViewLayout *layout) {
    have_view = layout != NULL;
    if (layout) view = *layout;
}

static void place(float *x, float *y) {
    if (have_view) view_to_display(&view, x, y);
}

/* real mouse events: from window pixels to the display */
static void place_event(SDL_Event *ev) {
    if (!have_view || view.w <= 0 || view.h <= 0) return;
    if (ev->type == SDL_EVENT_MOUSE_MOTION && ev->motion.which != SDL_TOUCH_MOUSEID) {
        place(&ev->motion.x, &ev->motion.y);
        ev->motion.xrel *= VIEW_DISPLAY_W / view.w, ev->motion.yrel *= view.src_h / view.h;
    } else if ((ev->type == SDL_EVENT_MOUSE_BUTTON_DOWN || ev->type == SDL_EVENT_MOUSE_BUTTON_UP) &&
               ev->button.which != SDL_TOUCH_MOUSEID)
        place(&ev->button.x, &ev->button.y);
}

/* ---- direction keys: from target to target ---- */
#define DPAD_FIRST_MS 350 /* a held key repeats after this ... */
#define DPAD_REPEAT_MS 140 /* ... and then at this interval */
static PortableTargets targets_fn;
static void *targets_ctx;
static int dpad_held[4], dpad_jumped[4]; /* indexed by POINTER_LEFT ... : held, and used for jumping (not for moving) */
static Uint64 dpad_next[4];

void portable_set_targets(PortableTargets fn, void *ctx) {
    targets_fn = fn;
    targets_ctx = ctx;
}

/* Arrow keys of a keyboard do the same as a pad's direction keys (to try the navigation on a desktop): a press steps to
 * the next target, and where none lies that way it moves the pointer a little, so that a held key glides on. */
#define KEY_NUDGE 12.0f

static int try_jump(int dir, Uint64 now) {
    PointerTarget t[96];
    float x, y;
    if (!targets_fn) return 0;
    int n = targets_fn(targets_ctx, t, 96);
    if (!pointer_step(t, n, ptr.x, ptr.y, dir, &x, &y)) return 0;
    by_finger = 0;
    pointer_jump(&ptr, x, y, now);
    moved = 1;
    return 1;
}

/* Take over what concerns fingers and gamepads; 1 if the event is used up. */
static int take(SDL_Window *win, SDL_Renderer *ren, const SDL_Event *ev) {
    Uint64 now = SDL_GetTicks();
    switch (ev->type) {
    case SDL_EVENT_JOYSTICK_ADDED: { /* a log for devices SDL has no gamepad layout for: the game cannot be steered by them */
        char guid[40];
        SDL_GUIDToString(SDL_GetJoystickGUIDForID(ev->jdevice.which), guid, sizeof guid);
        fprintf(stderr, "[INFO] controller \"%s\" (GUID %s): %s\n", SDL_GetJoystickNameForID(ev->jdevice.which), guid,
                SDL_IsGamepad(ev->jdevice.which) ? "known gamepad layout"
                : "NO gamepad layout; set SDL_GAMECONTROLLERCONFIG or SDL_GAMECONTROLLERCONFIG_FILE (a gamecontrollerdb.txt)");
        return 1;
    }
    case SDL_EVENT_GAMEPAD_ADDED:
        if (!pad) pad = SDL_OpenGamepad(ev->gdevice.which);
        return 1;
    case SDL_EVENT_GAMEPAD_REMOVED:
        if (pad && SDL_GetGamepadID(pad) == ev->gdevice.which) {
            SDL_CloseGamepad(pad), pad = NULL;
            memset(dpad_held, 0, sizeof dpad_held), memset(dpad_jumped, 0, sizeof dpad_jumped);
            pointer_button(&ptr, 0, 0), pointer_button(&ptr, 1, 0);
        }
        return 1;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP: {
        int down = ev->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        by_finger = 0;
        SDL_GamepadButton b = (SDL_GamepadButton)ev->gbutton.button;
        int dir = b == SDL_GAMEPAD_BUTTON_DPAD_LEFT ? POINTER_LEFT : b == SDL_GAMEPAD_BUTTON_DPAD_RIGHT ? POINTER_RIGHT
                  : b == SDL_GAMEPAD_BUTTON_DPAD_UP ? POINTER_UP : b == SDL_GAMEPAD_BUTTON_DPAD_DOWN ? POINTER_DOWN : -1;
        if (dir >= 0) {
            dpad_held[dir] = down;
            dpad_jumped[dir] = down ? try_jump(dir, now) : 0;
            dpad_next[dir] = now + DPAD_FIRST_MS;
            return 1;
        }
        /* buttons by their printed letter where the pad has one (the Switch's A is on the right) */
        SDL_GamepadButtonLabel label = pad ? SDL_GetGamepadButtonLabel(pad, b) : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
        if (label == SDL_GAMEPAD_BUTTON_LABEL_A || label == SDL_GAMEPAD_BUTTON_LABEL_CROSS) pointer_button(&ptr, 0, down);
        else if (label == SDL_GAMEPAD_BUTTON_LABEL_B || label == SDL_GAMEPAD_BUTTON_LABEL_CIRCLE) pointer_button(&ptr, 1, down);
        else if (down && (label == SDL_GAMEPAD_BUTTON_LABEL_Y || label == SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE)) toggle_keyboard(win);
        if (down && pad && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_START) &&
            SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_BACK))
            quit_asked = 1;
        return 1;
    }
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED: {
        int w, h;
        SDL_GetWindowSize(win, &w, &h);
        float x, y;
        SDL_RenderCoordinatesFromWindow(ren, ev->tfinger.x * (float)w, ev->tfinger.y * (float)h, &x, &y);
        place(&x, &y); /* without a logical presentation these were window pixels */
        if (ev->type == SDL_EVENT_FINGER_DOWN) {
            by_finger = 1;
            if (++fingers == 3) toggle_keyboard(win);
            if (!have_finger && fingers == 1) {
                have_finger = 1, mouse_finger = ev->tfinger.fingerID;
                pointer_jump(&ptr, x, y, now);
                pointer_button(&ptr, 0, 1);
                moved = 1;
            }
            return 1;
        }
        if (ev->type != SDL_EVENT_FINGER_MOTION && fingers) fingers--;
        if (have_finger && ev->tfinger.fingerID == mouse_finger) {
            pointer_move(&ptr, x, y);
            moved = 1;
            if (ev->type != SDL_EVENT_FINGER_MOTION) pointer_button(&ptr, 0, 0), have_finger = 0;
        }
        return 1;
    }
    case SDL_EVENT_MOUSE_MOTION:
        if (ev->motion.which == SDL_TOUCH_MOUSEID) return 1;
        by_finger = 0;
        ptr.x = ev->motion.x, ptr.y = ev->motion.y; /* the pad continues from the real mouse */
        sent_x = ptr.x, sent_y = ptr.y;
        return 0;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (ev->button.which == SDL_TOUCH_MOUSEID) return 1;
        by_finger = 0;
        return 0;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP: {
        SDL_Keycode k = ev->key.key;
        int down = ev->type == SDL_EVENT_KEY_DOWN;
        int dir = k == SDLK_LEFT ? POINTER_LEFT : k == SDLK_RIGHT ? POINTER_RIGHT : k == SDLK_UP ? POINTER_UP
                  : k == SDLK_DOWN ? POINTER_DOWN : -1;
        if (dir >= 0) { /* every press, and every repeat of a held key, is a step */
            if (down && !try_jump(dir, now)) {
                by_finger = 0;
                pointer_move(&ptr, ptr.x + (dir == POINTER_RIGHT) * KEY_NUDGE - (dir == POINTER_LEFT) * KEY_NUDGE,
                             ptr.y + (dir == POINTER_DOWN) * KEY_NUDGE - (dir == POINTER_UP) * KEY_NUDGE);
                moved = 1;
            }
            return 0; /* the game still gets the key: the high-score name field reads the arrows */
        }
        /* left Ctrl: left button, right Ctrl: right button. Handhelds with keyboard-style buttons (Miyoo Mini with
         * Onion: A = Space, B = left Ctrl, Y = left Alt, Select = right Ctrl) get A as left and Y as right too */
        int hand = PORTABLE_HANDHELD;
        if (k == SDLK_LCTRL || k == SDLK_RCTRL || (hand && (k == SDLK_SPACE || k == SDLK_LALT))) {
            by_finger = 0;
            pointer_button(&ptr, k == SDLK_RCTRL || k == SDLK_LALT, down);
            return 1;
        }
        if (!down || k != SDLK_F11 || PORTABLE_HANDHELD) return 0;
        {
            SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
            return 1;
        }
    }
    default:
        return 0;
    }
}

static void steer(Uint64 now) {
    float dt = last_ms ? (float)(now - last_ms) / 1000.0f : 0;
    if (now == last_ms) return;
    last_ms = now;
    if (!pad || dt > 0.1f) return;
    float x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f;
    float y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f;
    float len = SDL_sqrtf(x * x + y * y), dx = 0, dy = 0;
    if (len > DEAD_ZONE) {
        float k = (len - DEAD_ZONE) / (1 - DEAD_ZONE); /* squared: precise near the centre */
        dx = x / len * k * k * STICK_SPEED, dy = y / len * k * k * STICK_SPEED;
    }
    for (int d = 0; d < 4; d++)
        if (dpad_held[d] && dpad_jumped[d] && now >= dpad_next[d]) {
            try_jump(d, now); /* at the end of a row the pointer stays: it does not start to glide */
            dpad_next[d] = now + DPAD_REPEAT_MS;
        }
    dx += (float)((dpad_held[POINTER_RIGHT] && !dpad_jumped[POINTER_RIGHT]) -
                  (dpad_held[POINTER_LEFT] && !dpad_jumped[POINTER_LEFT])) * DPAD_SPEED;
    dy += (float)((dpad_held[POINTER_DOWN] && !dpad_jumped[POINTER_DOWN]) -
                  (dpad_held[POINTER_UP] && !dpad_jumped[POINTER_UP])) * DPAD_SPEED;
    if (dx != 0 || dy != 0) by_finger = 0, pointer_move(&ptr, ptr.x + dx * dt, ptr.y + dy * dt), moved = 1;
}

int portable_poll(SDL_Window *win, SDL_Renderer *ren, SDL_Event *ev) {
    if (!ready) {
        pointer_init(&ptr);
        sent_x = ptr.x, sent_y = ptr.y;
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
        SDL_InitSubSystem(SDL_INIT_GAMEPAD); /* without it the game is still playable by mouse and touch */
        ready = 1;
    }
    while (SDL_PollEvent(ev)) {
        /* fingers are converted in take(), from their window-relative positions */
        if (ev->type < SDL_EVENT_FINGER_DOWN || ev->type > SDL_EVENT_FINGER_CANCELED)
        {
            SDL_ConvertEventToRenderCoordinates(ren, ev);
            place_event(ev);
        }
        if (!take(win, ren, ev)) return 1;
    }
    Uint64 now = SDL_GetTicks();
    steer(now);
    SDL_zerop(ev);
    if (quit_asked) {
        quit_asked = 0;
        ev->type = SDL_EVENT_QUIT;
        return 1;
    }
    if (moved) {
        moved = 0;
        ev->type = SDL_EVENT_MOUSE_MOTION;
        ev->motion.x = ptr.x, ev->motion.y = ptr.y;
        ev->motion.xrel = ptr.x - sent_x, ev->motion.yrel = ptr.y - sent_y;
        sent_x = ptr.x, sent_y = ptr.y;
        return 1;
    }
    int button, down;
    if (pointer_poll(&ptr, now, &button, &down)) {
        ev->type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        ev->button.button = button ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
        ev->button.down = down;
        ev->button.x = ptr.x, ev->button.y = ptr.y;
        return 1;
    }
    return 0;
}
