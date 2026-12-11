/* SDL3 as the engine uses it, on top of SDL2 (BIING_SDL2 builds, for handhelds whose firmware has only SDL2, such as
 * the Miyoo Mini with Onion). This directory comes first in the include path; the engine's `#include <SDL3/SDL.h>`
 * finds this file. Only what the engine calls is covered, with SDL3's names, argument orders and bool results.
 *
 * Where SDL2 lacks something, the engine's use is met in the simplest way: replacement pictures from PNG files
 * (SDL_LoadPNG) are not available, text input has no on-screen keyboard, gamepads are SDL2 game controllers. Written
 * to need nothing newer than SDL2 2.0.9 (the version of Debian buster); newer calls are used only where
 * SDL_VERSION_ATLEAST says so. */
#ifndef BIING_COMPAT_SDL3_H
#define BIING_COMPAT_SDL3_H

#include <SDL2/SDL.h>
#include <dirent.h>
#include <errno.h>
#include <fnmatch.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BIING_COMPAT_FN static inline

/* ---- small things -------------------------------------------------------------------------------------------- */
#ifndef SDL_clamp
#define SDL_clamp(x, lo, hi) ((x) < (lo) ? (lo) : (x) > (hi) ? (hi) : (x))
#endif
#define SDL_NS_PER_SECOND 1000000000ull
#define SDL_zerop(p) SDL_memset((p), 0, sizeof *(p))
typedef SDL_mutex SDL_Mutex;

BIING_COMPAT_FN Uint64 Compat_GetTicksNS(void) {
    static Uint64 freq;
    if (!freq) freq = SDL_GetPerformanceFrequency();
    Uint64 n = SDL_GetPerformanceCounter();
    return (Uint64)((double)n * 1e9 / (double)freq);
}
#define SDL_GetTicksNS Compat_GetTicksNS
BIING_COMPAT_FN Uint64 Compat_GetTicks(void) { return Compat_GetTicksNS() / 1000000ull; }
#define SDL_GetTicks Compat_GetTicks
BIING_COMPAT_FN void Compat_DelayNS(Uint64 ns) { SDL_Delay((Uint32)(ns / 1000000ull)); }
#define SDL_DelayNS Compat_DelayNS

/* ---- init ---------------------------------------------------------------------------------------------------- */
#define SDL_INIT_GAMEPAD SDL_INIT_GAMECONTROLLER
BIING_COMPAT_FN bool Compat_Init(Uint32 f) { return SDL_Init(f) == 0; }
BIING_COMPAT_FN bool Compat_InitSubSystem(Uint32 f) { return SDL_InitSubSystem(f) == 0; }
#define SDL_Init Compat_Init
#define SDL_InitSubSystem Compat_InitSubSystem

/* ---- window, renderer, textures ------------------------------------------------------------------------------ */
typedef enum { SDL_LOGICAL_PRESENTATION_DISABLED, SDL_LOGICAL_PRESENTATION_LETTERBOX } SDL_RendererLogicalPresentation;

BIING_COMPAT_FN bool Compat_CreateWindowAndRenderer(const char *title, int w, int h, Uint32 flags, SDL_Window **win,
                                                    SDL_Renderer **ren) {
    /* SDL3's full screen is the desktop's mode. On SDL2 a mode of exactly w x h would be asked for (a handheld with one
     * fixed screen has none), and the Mini's driver reports no size for a desktop full screen: a plain window of the
     * screen's size does. The screen is the desktop mode where it has one, else 640x480. */
    if (flags & SDL_WINDOW_FULLSCREEN) {
        SDL_DisplayMode dm;
        w = 640, h = 480;
        if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0 && dm.h > 0) w = dm.w, h = dm.h;
        flags = (flags & ~(Uint32)SDL_WINDOW_FULLSCREEN) | SDL_WINDOW_SHOWN;
        fprintf(stderr, "[INFO] SDL2 window %dx%d\n", w, h);
    }
    *win = SDL_CreateWindow(title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, w, h, flags);
    if (!*win) return false;
    /* the handheld's SDL2 has a render driver of its own: use it when it is listed */
    int pick = -1;
    fprintf(stderr, "[INFO] SDL2 render drivers:");
    for (int i = 0; i < SDL_GetNumRenderDrivers(); i++) {
        SDL_RendererInfo di;
        if (SDL_GetRenderDriverInfo(i, &di) != 0) continue;
        fprintf(stderr, " %s", di.name);
        if (pick < 0 && SDL_strcasecmp(di.name, "mmiyoo") == 0) pick = i;
    }
    fprintf(stderr, " (using %d)\n", pick);
    *ren = SDL_CreateRenderer(*win, pick, 0);
    if (!*ren) return SDL_DestroyWindow(*win), false;
    SDL_RendererInfo ri;
    if (SDL_GetRendererInfo(*ren, &ri) == 0) {
        fprintf(stderr, "[INFO] SDL2 renderer %s, textures:", ri.name);
        for (Uint32 i = 0; i < ri.num_texture_formats; i++) fprintf(stderr, " %s", SDL_GetPixelFormatName(ri.texture_formats[i]));
        fprintf(stderr, "\n");
    }
    int ow = 0, oh = 0;
    SDL_GetRendererOutputSize(*ren, &ow, &oh);
    fprintf(stderr, "[INFO] SDL2 output %dx%d\n", ow, oh);
    return true;
}
#undef SDL_CreateWindowAndRenderer
#define SDL_CreateWindowAndRenderer Compat_CreateWindowAndRenderer

BIING_COMPAT_FN bool Compat_SetRenderLogicalPresentation(SDL_Renderer *r, int w, int h, SDL_RendererLogicalPresentation m) {
    return SDL_RenderSetLogicalSize(r, m == SDL_LOGICAL_PRESENTATION_DISABLED ? 0 : w, m == SDL_LOGICAL_PRESENTATION_DISABLED ? 0 : h) == 0;
}
#define SDL_SetRenderLogicalPresentation Compat_SetRenderLogicalPresentation

BIING_COMPAT_FN bool Compat_SetRenderVSync(SDL_Renderer *r, int on) {
#if SDL_VERSION_ATLEAST(2, 0, 18)
    return SDL_RenderSetVSync(r, on) == 0;
#else
    (void)r, (void)on;
    return true;
#endif
}
#define SDL_SetRenderVSync Compat_SetRenderVSync

#define SDL_PIXELFORMAT_XRGB8888 SDL_PIXELFORMAT_RGB888
BIING_COMPAT_FN SDL_Texture *Compat_CreateTexture(SDL_Renderer *r, Uint32 fmt, int access, int w, int h) {
    SDL_Texture *t = SDL_CreateTexture(r, fmt, access, w, h);
    if (!t && fmt == SDL_PIXELFORMAT_RGB888) { /* same bytes; alpha is not used: no blending */
        t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, access, w, h);
        if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_NONE);
    }
    if (!t) fprintf(stderr, "[WARN] SDL2 texture %dx%d: %s\n", w, h, SDL_GetError());
    return t;
}
#undef SDL_CreateTexture
#define SDL_CreateTexture Compat_CreateTexture
#define SDL_SCALEMODE_NEAREST 0
#define SDL_SCALEMODE_LINEAR 1
BIING_COMPAT_FN bool Compat_SetTextureScaleMode(SDL_Texture *t, int mode) {
#if SDL_VERSION_ATLEAST(2, 0, 12)
    return SDL_SetTextureScaleMode(t, mode ? SDL_ScaleModeLinear : SDL_ScaleModeNearest) == 0;
#else
    (void)t, (void)mode; /* the renderer's scale-quality hint at the texture's creation decides */
    return true;
#endif
}
#undef SDL_SetTextureScaleMode
#define SDL_SetTextureScaleMode Compat_SetTextureScaleMode

/* float rectangles: SDL2 before 2.0.10 has none, and the device's SDL may be that old, so whole pixels are drawn */
typedef struct { float x, y, w, h; } Compat_FRect;
#define SDL_FRect Compat_FRect
BIING_COMPAT_FN bool Compat_RenderTexture(SDL_Renderer *r, SDL_Texture *t, const SDL_FRect *src, const SDL_FRect *dst) {
    SDL_Rect s, d;
    if (src) s.x = (int)src->x, s.y = (int)src->y, s.w = (int)src->w, s.h = (int)src->h;
    if (dst) d.x = (int)(dst->x + 0.5f), d.y = (int)(dst->y + 0.5f), d.w = (int)(dst->w + 0.5f), d.h = (int)(dst->h + 0.5f);
    return SDL_RenderCopy(r, t, src ? &s : NULL, dst ? &d : NULL) == 0;
}
#define SDL_RenderTexture Compat_RenderTexture

BIING_COMPAT_FN bool Compat_UpdateTexture(SDL_Texture *t, const SDL_Rect *rc, const void *px, int pitch) {
    return SDL_UpdateTexture(t, rc, px, pitch) == 0;
}
#undef SDL_UpdateTexture
#define SDL_UpdateTexture Compat_UpdateTexture
BIING_COMPAT_FN bool Compat_SetRenderTarget(SDL_Renderer *r, SDL_Texture *t) { return SDL_SetRenderTarget(r, t) == 0; }
#undef SDL_SetRenderTarget
#define SDL_SetRenderTarget Compat_SetRenderTarget
BIING_COMPAT_FN bool Compat_RenderClear(SDL_Renderer *r) { return SDL_RenderClear(r) == 0; }
#undef SDL_RenderClear
#define SDL_RenderClear Compat_RenderClear
BIING_COMPAT_FN bool Compat_SetRenderDrawColor(SDL_Renderer *r, Uint8 a, Uint8 b, Uint8 c, Uint8 d) {
    return SDL_SetRenderDrawColor(r, a, b, c, d) == 0;
}
#undef SDL_SetRenderDrawColor
#define SDL_SetRenderDrawColor Compat_SetRenderDrawColor
BIING_COMPAT_FN bool Compat_RenderPresent(SDL_Renderer *r) { SDL_RenderPresent(r); return true; }
#undef SDL_RenderPresent
#define SDL_RenderPresent Compat_RenderPresent
BIING_COMPAT_FN bool Compat_GetCurrentRenderOutputSize(SDL_Renderer *r, int *w, int *h) {
    return SDL_GetRendererOutputSize(r, w, h) == 0;
}
#define SDL_GetCurrentRenderOutputSize Compat_GetCurrentRenderOutputSize

/* window pixels to the logical picture (SDL3: from a finger's window position) */
BIING_COMPAT_FN bool Compat_RenderCoordinatesFromWindow(SDL_Renderer *r, float wx, float wy, float *x, float *y) {
    float sx = 1, sy = 1;
    SDL_Rect vp;
    int lw = 0, lh = 0;
    SDL_RenderGetLogicalSize(r, &lw, &lh);
    SDL_RenderGetScale(r, &sx, &sy);
    SDL_RenderGetViewport(r, &vp);
    if (lw && lh) { /* letterbox: SDL2 keeps the viewport and scale of the logical size */
        *x = (wx / sx) - (float)vp.x;
        *y = (wy / sy) - (float)vp.y;
    } else {
        *x = wx, *y = wy;
    }
    return true;
}
#define SDL_RenderCoordinatesFromWindow Compat_RenderCoordinatesFromWindow

BIING_COMPAT_FN bool Compat_SetWindowFullscreen(SDL_Window *w, bool on) {
    return SDL_SetWindowFullscreen(w, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) == 0;
}
#undef SDL_SetWindowFullscreen
#define SDL_SetWindowFullscreen Compat_SetWindowFullscreen
BIING_COMPAT_FN bool Compat_SetWindowTitle(SDL_Window *w, const char *t) { SDL_SetWindowTitle(w, t); return true; }
#undef SDL_SetWindowTitle
#define SDL_SetWindowTitle Compat_SetWindowTitle
BIING_COMPAT_FN bool Compat_GetWindowSize(SDL_Window *w, int *a, int *b) { SDL_GetWindowSize(w, a, b); return true; }
#undef SDL_GetWindowSize
#define SDL_GetWindowSize Compat_GetWindowSize
BIING_COMPAT_FN bool Compat_HideCursor(void) { SDL_ShowCursor(SDL_DISABLE); return true; }
#define SDL_HideCursor Compat_HideCursor
#define SDL_DestroySurface SDL_FreeSurface
BIING_COMPAT_FN SDL_Surface *Compat_LoadPNG(const char *path) { (void)path; return NULL; } /* no PNG reading in SDL2 */
#define SDL_LoadPNG Compat_LoadPNG
BIING_COMPAT_FN SDL_Surface *Compat_LoadPNG_IO(SDL_RWops *io, bool closeio) {
    if (io && closeio) SDL_RWclose(io);
    return NULL;
}
#define SDL_LoadPNG_IO Compat_LoadPNG_IO
#define SDL_IOFromConstMem(p, n) SDL_RWFromConstMem((p), (int)(n))
BIING_COMPAT_FN bool Compat_SavePNG(SDL_Surface *s, const char *path) { (void)s, (void)path; return false; } /* no PNG writing */
#define SDL_SavePNG Compat_SavePNG
#define SDL_ConvertSurface(s, f) SDL_ConvertSurfaceFormat((s), (f), 0)

#define SDL_StartTextInput(win) (SDL_StartTextInput(), (void)(win))
#define SDL_StopTextInput(win) (SDL_StopTextInput(), (void)(win))
#define SDL_TextInputActive(win) (SDL_IsTextInputActive())
BIING_COMPAT_FN bool Compat_ShowSimpleMessageBox(Uint32 f, const char *t, const char *m, SDL_Window *w) {
    return SDL_ShowSimpleMessageBox(f, t, m, w) == 0;
}
#undef SDL_ShowSimpleMessageBox
#define SDL_ShowSimpleMessageBox Compat_ShowSimpleMessageBox

/* ---- events -------------------------------------------------------------------------------------------------- */
enum {
    SDL_EVENT_QUIT = SDL_QUIT,
    SDL_EVENT_TERMINATING = SDL_APP_TERMINATING,
    SDL_EVENT_WILL_ENTER_BACKGROUND = SDL_APP_WILLENTERBACKGROUND,
    SDL_EVENT_KEY_DOWN = SDL_KEYDOWN,
    SDL_EVENT_KEY_UP = SDL_KEYUP,
    SDL_EVENT_TEXT_INPUT = SDL_TEXTINPUT,
    SDL_EVENT_MOUSE_MOTION = SDL_MOUSEMOTION,
    SDL_EVENT_MOUSE_BUTTON_DOWN = SDL_MOUSEBUTTONDOWN,
    SDL_EVENT_MOUSE_BUTTON_UP = SDL_MOUSEBUTTONUP,
    SDL_EVENT_FINGER_DOWN = SDL_FINGERDOWN,
    SDL_EVENT_FINGER_UP = SDL_FINGERUP,
    SDL_EVENT_FINGER_MOTION = SDL_FINGERMOTION,
    SDL_EVENT_FINGER_CANCELED = SDL_FINGERMOTION + 1,
    SDL_EVENT_JOYSTICK_ADDED = SDL_JOYDEVICEADDED,
    SDL_EVENT_GAMEPAD_ADDED = SDL_CONTROLLERDEVICEADDED,
    SDL_EVENT_GAMEPAD_REMOVED = SDL_CONTROLLERDEVICEREMOVED,
    SDL_EVENT_GAMEPAD_BUTTON_DOWN = SDL_CONTROLLERBUTTONDOWN,
    SDL_EVENT_GAMEPAD_BUTTON_UP = SDL_CONTROLLERBUTTONUP,
    SDL_EVENT_WINDOW_FOCUS_LOST = 0x7E01, /* SDL2's window events carry a sub-type; these are told apart below */
    SDL_EVENT_WINDOW_CLOSE_REQUESTED = 0x7E02,
};
#define SDL_KMOD_CTRL KMOD_CTRL
#define SDL_KMOD_ALT KMOD_ALT
#define SDL_KMOD_SHIFT KMOD_SHIFT
#define SDL_KMOD_NONE KMOD_NONE
#define SDLK_A SDLK_a
#define SDLK_B SDLK_b

typedef struct { Uint32 type; Uint32 windowID; Uint32 which; SDL_Keycode key; Uint16 mod; bool down, repeat; } Compat_KeyEvent;
typedef struct { Uint32 type; const char *text; } Compat_TextEvent;
typedef struct { Uint32 type; Uint32 windowID, which; float x, y, xrel, yrel; } Compat_MotionEvent;
typedef struct { Uint32 type; Uint32 windowID, which; Uint8 button; bool down; Uint8 clicks; float x, y; } Compat_ButtonEvent;
typedef struct { Uint32 type; Uint32 windowID; Sint64 touchID; Sint64 fingerID; float x, y, dx, dy, pressure; } Compat_FingerEvent;
typedef struct { Uint32 type; int which; } Compat_DeviceEvent;
typedef struct { Uint32 type; int which; Uint8 button; bool down; } Compat_GButtonEvent;
typedef union Compat_Event {
    Uint32 type;
    Compat_KeyEvent key;
    Compat_TextEvent text;
    Compat_MotionEvent motion;
    Compat_ButtonEvent button;
    Compat_FingerEvent tfinger;
    Compat_DeviceEvent gdevice, jdevice;
    Compat_GButtonEvent gbutton;
    Uint8 padding[128];
} Compat_Event;
typedef SDL_Event Compat_RawEvent; /* SDL2's own union, before the engine's name takes the place of SDL_Event */
#define SDL_Event Compat_Event

/* One SDL2 event in SDL3's shape; 0 for those the engine has no use for. */

BIING_COMPAT_FN int Compat_TranslateEvent(const Compat_RawEvent *r, Compat_Event *e) {
    memset(e, 0, sizeof *e);
    switch (r->type) {
    case SDL_QUIT: case SDL_APP_TERMINATING: case SDL_APP_WILLENTERBACKGROUND: e->type = r->type; return 1;
    case SDL_KEYDOWN: case SDL_KEYUP:
        e->key.type = r->type, e->key.windowID = r->key.windowID, e->key.key = r->key.keysym.sym;
        e->key.mod = r->key.keysym.mod, e->key.down = r->key.state == SDL_PRESSED, e->key.repeat = r->key.repeat != 0;
        return 1;
    case SDL_TEXTINPUT:
        e->type = r->type;
        {
            static char text[SDL_TEXTINPUTEVENT_TEXT_SIZE];
            memcpy(text, r->text.text, sizeof text);
            e->text.text = text;
        }
        return 1;
    case SDL_MOUSEMOTION:
        e->motion.type = r->type, e->motion.windowID = r->motion.windowID, e->motion.which = r->motion.which;
        e->motion.x = (float)r->motion.x, e->motion.y = (float)r->motion.y;
        e->motion.xrel = (float)r->motion.xrel, e->motion.yrel = (float)r->motion.yrel;
        return 1;
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP:
        e->button.type = r->type, e->button.windowID = r->button.windowID, e->button.which = r->button.which;
        e->button.button = r->button.button, e->button.down = r->button.state == SDL_PRESSED;
        e->button.clicks = r->button.clicks, e->button.x = (float)r->button.x, e->button.y = (float)r->button.y;
        return 1;
    case SDL_FINGERDOWN: case SDL_FINGERUP: case SDL_FINGERMOTION:
        e->tfinger.type = r->type, e->tfinger.touchID = r->tfinger.touchId, e->tfinger.fingerID = r->tfinger.fingerId;
        e->tfinger.x = r->tfinger.x, e->tfinger.y = r->tfinger.y, e->tfinger.dx = r->tfinger.dx;
        e->tfinger.dy = r->tfinger.dy, e->tfinger.pressure = r->tfinger.pressure;
        return 1;
    case SDL_JOYDEVICEADDED: e->jdevice.type = r->type, e->jdevice.which = r->jdevice.which; return 1;
    case SDL_CONTROLLERDEVICEADDED: case SDL_CONTROLLERDEVICEREMOVED:
        e->gdevice.type = r->type, e->gdevice.which = r->cdevice.which;
        return 1;
    case SDL_CONTROLLERBUTTONDOWN: case SDL_CONTROLLERBUTTONUP:
        e->gbutton.type = r->type, e->gbutton.which = r->cbutton.which, e->gbutton.button = r->cbutton.button;
        e->gbutton.down = r->cbutton.state == SDL_PRESSED;
        return 1;
    case SDL_WINDOWEVENT:
        if (r->window.event == SDL_WINDOWEVENT_FOCUS_LOST) return e->type = SDL_EVENT_WINDOW_FOCUS_LOST, 1;
        if (r->window.event == SDL_WINDOWEVENT_CLOSE) return e->type = SDL_EVENT_WINDOW_CLOSE_REQUESTED, 1;
        return 0;
    default: return 0;
    }
}

BIING_COMPAT_FN bool Compat_PollEvent(Compat_Event *e) {
    Compat_RawEvent r;
    while (SDL_PollEvent(&r))
        if (Compat_TranslateEvent(&r, e)) return true;
    return false;
}
#undef SDL_PollEvent
#define SDL_PollEvent Compat_PollEvent

/* the engine's tests queue events: the kinds they use go back into SDL2's shape */
BIING_COMPAT_FN bool Compat_PushEvent(Compat_Event *e) {
    Compat_RawEvent r;
    memset(&r, 0, sizeof r);
    r.type = e->type;
    switch (e->type) {
    case SDL_KEYDOWN: case SDL_KEYUP:
        r.key.windowID = e->key.windowID, r.key.keysym.sym = e->key.key, r.key.keysym.mod = e->key.mod;
        r.key.state = e->key.down ? SDL_PRESSED : SDL_RELEASED;
        break;
    case SDL_TEXTINPUT: snprintf(r.text.text, sizeof r.text.text, "%s", e->text.text); break;
    case SDL_MOUSEMOTION:
        r.motion.windowID = e->motion.windowID, r.motion.x = (Sint32)e->motion.x, r.motion.y = (Sint32)e->motion.y;
        break;
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP:
        r.button.windowID = e->button.windowID, r.button.button = e->button.button;
        r.button.state = e->button.down ? SDL_PRESSED : SDL_RELEASED;
        r.button.x = (Sint32)e->button.x, r.button.y = (Sint32)e->button.y;
        break;
    case SDL_FINGERDOWN: case SDL_FINGERUP: case SDL_FINGERMOTION:
        r.tfinger.touchId = e->tfinger.touchID, r.tfinger.fingerId = e->tfinger.fingerID;
        r.tfinger.x = e->tfinger.x, r.tfinger.y = e->tfinger.y;
        break;
    case SDL_QUIT: break;
    default: return false;
    }
    return SDL_PushEvent(&r) >= 0;
}
#undef SDL_PushEvent
#define SDL_PushEvent Compat_PushEvent
BIING_COMPAT_FN bool Compat_ConvertEventToRenderCoordinates(SDL_Renderer *r, Compat_Event *e) {
    (void)r, (void)e; /* SDL2 has converted mouse events by the logical size already */
    return true;
}
#define SDL_ConvertEventToRenderCoordinates Compat_ConvertEventToRenderCoordinates

/* ---- gamepads (SDL2: game controllers) ----------------------------------------------------------------------- */
typedef SDL_GameController SDL_Gamepad;
typedef SDL_GameControllerButton SDL_GamepadButton;
typedef int SDL_GamepadButtonLabel;
#define SDL_GAMEPAD_BUTTON_START SDL_CONTROLLER_BUTTON_START
#define SDL_GAMEPAD_BUTTON_BACK SDL_CONTROLLER_BUTTON_BACK
#define SDL_GAMEPAD_BUTTON_DPAD_UP SDL_CONTROLLER_BUTTON_DPAD_UP
#define SDL_GAMEPAD_BUTTON_DPAD_DOWN SDL_CONTROLLER_BUTTON_DPAD_DOWN
#define SDL_GAMEPAD_BUTTON_DPAD_LEFT SDL_CONTROLLER_BUTTON_DPAD_LEFT
#define SDL_GAMEPAD_BUTTON_DPAD_RIGHT SDL_CONTROLLER_BUTTON_DPAD_RIGHT
#define SDL_GAMEPAD_AXIS_LEFTX SDL_CONTROLLER_AXIS_LEFTX
#define SDL_GAMEPAD_AXIS_LEFTY SDL_CONTROLLER_AXIS_LEFTY
enum {
    SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN, SDL_GAMEPAD_BUTTON_LABEL_A, SDL_GAMEPAD_BUTTON_LABEL_B,
    SDL_GAMEPAD_BUTTON_LABEL_Y, SDL_GAMEPAD_BUTTON_LABEL_CROSS, SDL_GAMEPAD_BUTTON_LABEL_CIRCLE,
    SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE,
};
/* SDL2 names buttons by their place (A at the bottom, as on a Xbox pad): that is the printed letter here */
BIING_COMPAT_FN SDL_GamepadButtonLabel Compat_GetGamepadButtonLabel(SDL_Gamepad *g, SDL_GamepadButton b) {
    (void)g;
    return b == SDL_CONTROLLER_BUTTON_A ? SDL_GAMEPAD_BUTTON_LABEL_A : b == SDL_CONTROLLER_BUTTON_B ? SDL_GAMEPAD_BUTTON_LABEL_B
         : b == SDL_CONTROLLER_BUTTON_Y ? SDL_GAMEPAD_BUTTON_LABEL_Y : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
}
#define SDL_GetGamepadButtonLabel Compat_GetGamepadButtonLabel
#define SDL_OpenGamepad SDL_GameControllerOpen
#define SDL_CloseGamepad SDL_GameControllerClose
#define SDL_GetGamepadButton SDL_GameControllerGetButton
#define SDL_GetGamepadAxis SDL_GameControllerGetAxis
#define SDL_IsGamepad SDL_IsGameController
BIING_COMPAT_FN int Compat_GetGamepadID(SDL_Gamepad *g) { return (int)SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(g)); }
#define SDL_GetGamepadID Compat_GetGamepadID
#define SDL_GetJoystickNameForID SDL_JoystickNameForIndex
#define SDL_GetJoystickGUIDForID SDL_JoystickGetDeviceGUID
#define SDL_GUIDToString SDL_JoystickGetGUIDString

/* ---- audio: a stream is a device that is fed with SDL_QueueAudio, or one with a callback that pulls ------------ */
#define SDL_AUDIO_S16 AUDIO_S16LSB
#define SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK 0
typedef SDL_AudioSpec Compat_RawAudioSpec; /* SDL2's own, before the engine's name takes its place */
typedef struct { SDL_AudioFormat format; int channels; int freq; } Compat_AudioSpec; /* SDL3's order of fields */
#define SDL_AudioSpec Compat_AudioSpec
struct Compat_AudioStream;
typedef void (*Compat_StreamCallback)(void *user, struct Compat_AudioStream *stream, int additional, int total);
typedef struct Compat_AudioStream {
    SDL_AudioDeviceID dev;
    SDL_AudioStream *conv; /* from the engine's rate to the device's, when the hardware lacks the engine's */
    int src_freq, dev_freq;
    Compat_StreamCallback cb;
    void *user;
    Uint8 *out; /* inside a callback: where the next bytes go */
    int out_left;
} Compat_AudioStream;
#define SDL_AudioStream Compat_AudioStream
typedef Compat_StreamCallback SDL_AudioStreamCallback;

BIING_COMPAT_FN void Compat_AudioPull(void *user, Uint8 *buf, int len) {
    Compat_AudioStream *s = user;
    memset(buf, 0, (size_t)len);
    s->out = buf, s->out_left = len;
    s->cb(s->user, s, len, len);
    s->out = NULL;
}
BIING_COMPAT_FN Compat_AudioStream *Compat_OpenAudioDeviceStream(int dev, const Compat_AudioSpec *spec,
                                                                 Compat_StreamCallback cb, void *user) {
    (void)dev;
    Compat_AudioStream *s = calloc(1, sizeof *s);
    if (!s) return NULL;
    Compat_RawAudioSpec want, have;
    SDL_zero(want);
    want.freq = spec->freq, want.format = spec->format, want.channels = (Uint8)spec->channels, want.samples = 1024;
    s->cb = cb, s->user = user;
    s->src_freq = s->dev_freq = spec->freq;
    if (!cb && spec->freq != 22050 && spec->freq != 44100 && spec->freq != 48000 && spec->freq != 32000
        && spec->freq != 16000 && spec->freq != 11025 && spec->freq != 8000)
        want.freq = s->dev_freq = 44100; /* a pull callback is the engine's own (44100); a queue is converted below */
    if (cb) want.callback = Compat_AudioPull, want.userdata = s;
    s->dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0); /* allowed changes 0: SDL converts to the hardware's */
    if (!s->dev) return free(s), NULL;
    s->dev_freq = have.freq;
    if (!cb && have.freq != spec->freq) {
        s->conv = SDL_NewAudioStream(spec->format, (Uint8)spec->channels, spec->freq, have.format, have.channels, have.freq);
        if (!s->conv) return SDL_CloseAudioDevice(s->dev), free(s), NULL;
    }
    return s;
}
#define SDL_OpenAudioDeviceStream Compat_OpenAudioDeviceStream
BIING_COMPAT_FN bool Compat_ResumeAudioStreamDevice(Compat_AudioStream *s) { SDL_PauseAudioDevice(s->dev, 0); return true; }
#define SDL_ResumeAudioStreamDevice Compat_ResumeAudioStreamDevice
BIING_COMPAT_FN bool Compat_PutAudioStreamData(Compat_AudioStream *s, const void *buf, int len) {
    if (s->out) { /* inside the callback */
        int n = len < s->out_left ? len : s->out_left;
        memcpy(s->out, buf, (size_t)n);
        s->out += n, s->out_left -= n;
        return true;
    }
    if (!s->conv) return SDL_QueueAudio(s->dev, buf, (Uint32)len) == 0;
    if (SDL_AudioStreamPut(s->conv, buf, len) != 0) return false;
    Uint8 tmp[4096];
    for (int n; (n = SDL_AudioStreamGet(s->conv, tmp, sizeof tmp)) > 0;)
        if (SDL_QueueAudio(s->dev, tmp, (Uint32)n) != 0) return false;
    return true;
}
#define SDL_PutAudioStreamData Compat_PutAudioStreamData
BIING_COMPAT_FN int Compat_GetAudioStreamQueued(Compat_AudioStream *s) { /* in the engine's units of time */
    return (int)((Uint64)SDL_GetQueuedAudioSize(s->dev) * (Uint64)s->src_freq / (Uint64)s->dev_freq);
}
#define SDL_GetAudioStreamQueued Compat_GetAudioStreamQueued
BIING_COMPAT_FN bool Compat_ClearAudioStream(Compat_AudioStream *s) {
    SDL_ClearQueuedAudio(s->dev);
    if (s->conv) SDL_AudioStreamClear(s->conv);
    return true;
}
#define SDL_ClearAudioStream Compat_ClearAudioStream
BIING_COMPAT_FN void Compat_DestroyAudioStream(Compat_AudioStream *s) {
    if (!s) return;
    SDL_CloseAudioDevice(s->dev);
    if (s->conv) SDL_FreeAudioStream(s->conv);
    free(s);
}
#define SDL_DestroyAudioStream Compat_DestroyAudioStream

/* ---- files --------------------------------------------------------------------------------------------------- */
typedef enum { SDL_PATHTYPE_NONE, SDL_PATHTYPE_FILE, SDL_PATHTYPE_DIRECTORY, SDL_PATHTYPE_OTHER } SDL_PathType;
typedef struct { SDL_PathType type; Sint64 size; } SDL_PathInfo;
BIING_COMPAT_FN bool Compat_GetPathInfo(const char *path, SDL_PathInfo *info) {
    struct stat st;
    if (stat(path, &st) != 0) return false;
    if (info) info->type = S_ISREG(st.st_mode) ? SDL_PATHTYPE_FILE : S_ISDIR(st.st_mode) ? SDL_PATHTYPE_DIRECTORY : SDL_PATHTYPE_OTHER, info->size = st.st_size;
    return true;
}
#define SDL_GetPathInfo Compat_GetPathInfo
BIING_COMPAT_FN bool Compat_CreateDirectory(const char *path) { /* like SDL3: parents too, existing is fine */
    char tmp[1024];
    snprintf(tmp, sizeof tmp, "%s", path);
    for (char *p = tmp + 1; *p; p++)
        if (*p == '/') {
            *p = 0;
            mkdir(tmp, 0777);
            *p = '/';
        }
    return mkdir(tmp, 0777) == 0 || errno == EEXIST;
}
#define SDL_CreateDirectory Compat_CreateDirectory
BIING_COMPAT_FN bool Compat_RenamePath(const char *a, const char *b) { return rename(a, b) == 0; }
#define SDL_RenamePath Compat_RenamePath
BIING_COMPAT_FN bool Compat_RemovePath(const char *path) { return remove(path) == 0 || rmdir(path) == 0; }
#define SDL_RemovePath Compat_RemovePath
BIING_COMPAT_FN bool Compat_SaveFile(const char *path, const void *data, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    size_t w = n ? fwrite(data, 1, n, f) : 0;
    return fclose(f) == 0 && w == n;
}
#define SDL_SaveFile Compat_SaveFile
#define SDL_GLOB_CASEINSENSITIVE 1
BIING_COMPAT_FN char **Compat_GlobDirectory(const char *dir, const char *pattern, Uint32 flags, int *count) {
    DIR *d = opendir(dir);
    if (!d) return NULL;
    int cap = 16, n = 0;
    char **list = malloc((size_t)cap * sizeof *list);
    for (struct dirent *e; list && (e = readdir(d));) {
        char pat[256], nm[256];
        snprintf(pat, sizeof pat, "%s", pattern ? pattern : "*");
        snprintf(nm, sizeof nm, "%s", e->d_name);
        if (flags & SDL_GLOB_CASEINSENSITIVE) {
            for (char *c = pat; *c; c++) *c = (char)SDL_tolower((unsigned char)*c);
            for (char *c = nm; *c; c++) *c = (char)SDL_tolower((unsigned char)*c);
        }
        if (fnmatch(pat, nm, 0)) continue;
        if (n + 1 >= cap) list = realloc(list, (size_t)(cap *= 2) * sizeof *list);
        if (list) list[n++] = strdup(e->d_name);
    }
    closedir(d);
    if (list) list[n] = NULL;
    if (count) *count = n;
    return list;
}
#define SDL_GlobDirectory Compat_GlobDirectory
/* SDL2 allocates the base path and SDL3 keeps it: keep it here too */
BIING_COMPAT_FN const char *Compat_GetBasePath(void) {
    static char *base;
    if (!base) base = SDL_GetBasePath();
    return base;
}
#undef SDL_GetBasePath
#define SDL_GetBasePath Compat_GetBasePath

/* SDL3's UTF-8 reader: returns the code point and moves the cursor */
BIING_COMPAT_FN Uint32 Compat_StepUTF8(const char **p, size_t *left) {
    const unsigned char *s = (const unsigned char *)*p;
    Uint32 c = s[0];
    int n = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
    if (n == 1) c = c < 0x80 ? c : 0xFFFD;
    else {
        c &= (0xFFu >> (n + 1));
        for (int i = 1; i < n; i++) c = (c << 6) | (s[i] & 0x3F);
    }
    *p += n;
    if (left) *left = *left > (size_t)n ? *left - (size_t)n : 0;
    return c;
}
#define SDL_StepUTF8 Compat_StepUTF8

#ifdef __cplusplus
}
#endif
#endif
