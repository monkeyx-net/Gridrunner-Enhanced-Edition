// sdl3_on_sdl2.cpp - SDL2 implementations behind sdl3_on_sdl2.h.
#define MINO_SDL3_ON_SDL2_IMPLEMENTATION
#include "sdl3_on_sdl2.h"

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif

struct MinoAudioStream {};

namespace mino_sdl2 {
namespace {

std::deque<MinoEvent> &pushed() {
    static std::deque<MinoEvent> queue;
    return queue;
}

// Returns false for SDL2 events the shell does not consume.
bool translate(const SDL_Event &in, MinoEvent &out) {
    std::memset(&out, 0, sizeof out);
    out.common.timestamp = Uint64(in.common.timestamp) * 1000000u;
    switch (in.type) {
    case SDL_QUIT:
    case SDL_RENDER_DEVICE_RESET:
    case SDL_APP_WILLENTERBACKGROUND:
    case SDL_APP_DIDENTERFOREGROUND:
    case SDL_APP_DIDENTERBACKGROUND:
        out.type = in.type;
        return true;
    case SDL_DISPLAYEVENT:
        if (in.display.event != SDL_DISPLAYEVENT_ORIENTATION)
            return false;
        out.type = MINO_EVENT_DISPLAY_ORIENTATION;
        out.window.data1 = Sint32(in.display.display);
        out.window.data2 = in.display.data1;
        return true;
    case SDL_KEYDOWN:
    case SDL_KEYUP:
        out.key.type = in.type;
        out.key.windowID = in.key.windowID;
        out.key.key = in.key.keysym.sym;
        out.key.scancode = in.key.keysym.scancode;
        out.key.mod = in.key.keysym.mod;
        out.key.down = in.type == SDL_KEYDOWN;
        out.key.repeat = in.key.repeat != 0;
        return true;
    case SDL_WINDOWEVENT:
        out.window.windowID = in.window.windowID;
        out.window.data1 = in.window.data1;
        out.window.data2 = in.window.data2;
        switch (in.window.event) {
        case SDL_WINDOWEVENT_RESIZED:
            out.type = MINO_EVENT_WINDOW_RESIZED;
            return true;
        case SDL_WINDOWEVENT_SIZE_CHANGED:
            out.type = MINO_EVENT_WINDOW_PIXEL_SIZE_CHANGED;
            return true;
        case SDL_WINDOWEVENT_MINIMIZED:
            out.type = MINO_EVENT_WINDOW_MINIMIZED;
            return true;
        case SDL_WINDOWEVENT_RESTORED:
            out.type = MINO_EVENT_WINDOW_RESTORED;
            return true;
        case SDL_WINDOWEVENT_FOCUS_GAINED:
            out.type = MINO_EVENT_WINDOW_FOCUS_GAINED;
            return true;
        case SDL_WINDOWEVENT_FOCUS_LOST:
            out.type = MINO_EVENT_WINDOW_FOCUS_LOST;
            return true;
        case SDL_WINDOWEVENT_ENTER:
            out.type = MINO_EVENT_WINDOW_MOUSE_ENTER;
            return true;
        case SDL_WINDOWEVENT_LEAVE:
            out.type = MINO_EVENT_WINDOW_MOUSE_LEAVE;
            return true;
        case SDL_WINDOWEVENT_DISPLAY_CHANGED:
            out.type = MINO_EVENT_WINDOW_DISPLAY_CHANGED;
            return true;
        default:
            return false;
        }
    case SDL_FINGERDOWN:
    case SDL_FINGERUP:
    case SDL_FINGERMOTION:
        out.tfinger.type = in.type;
        out.tfinger.windowID = in.tfinger.windowID;
        out.tfinger.touchID = in.tfinger.touchId;
        out.tfinger.fingerID = in.tfinger.fingerId;
        out.tfinger.x = in.tfinger.x;
        out.tfinger.y = in.tfinger.y;
        out.tfinger.dx = in.tfinger.dx;
        out.tfinger.dy = in.tfinger.dy;
        out.tfinger.pressure = in.tfinger.pressure;
        return true;
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
        out.button.type = in.type;
        out.button.windowID = in.button.windowID;
        out.button.which = in.button.which;
        out.button.button = in.button.button;
        out.button.down = in.button.state == SDL_PRESSED;
        out.button.clicks = in.button.clicks;
        out.button.x = float(in.button.x);
        out.button.y = float(in.button.y);
        return true;
    case SDL_MOUSEMOTION:
        out.motion.type = in.type;
        out.motion.windowID = in.motion.windowID;
        out.motion.which = in.motion.which;
        out.motion.state = in.motion.state;
        out.motion.x = float(in.motion.x);
        out.motion.y = float(in.motion.y);
        out.motion.xrel = float(in.motion.xrel);
        out.motion.yrel = float(in.motion.yrel);
        return true;
    case SDL_CONTROLLERBUTTONDOWN:
    case SDL_CONTROLLERBUTTONUP:
        out.gbutton.type = in.type;
        out.gbutton.which = in.cbutton.which;
        out.gbutton.button = in.cbutton.button;
        out.gbutton.down = in.cbutton.state == SDL_PRESSED;
        return true;
    case SDL_CONTROLLERDEVICEADDED:
        // SDL2 reports a device index here; SDL3 an instance ID.
        out.gdevice.type = in.type;
        out.gdevice.which = SDL_JoystickGetDeviceInstanceID(in.cdevice.which);
        return out.gdevice.which >= 0;
    case SDL_CONTROLLERDEVICEREMOVED:
    case SDL_CONTROLLERDEVICEREMAPPED:
        out.gdevice.type = in.type;
        out.gdevice.which = in.cdevice.which;
        return true;
    default:
        return false;
    }
}

struct Watch {
    EventFilter filter;
    void *userdata;
};
std::vector<Watch *> &watches() {
    static std::vector<Watch *> list;
    return list;
}
int SDLCALL watchTrampoline(void *userdata, SDL_Event *event) {
    auto *watch = static_cast<Watch *>(userdata);
    MinoEvent translated;
    if (translate(*event, translated))
        watch->filter(watch->userdata, &translated);
    return 1;
}

enum class LabelStyle { Auto, Xbox, Nintendo, PlayStation };
LabelStyle labelOverride() {
    const char *value = SDL_getenv("MINO_PAD_LABELS");
    if (!value)
        return LabelStyle::Auto;
    if (!SDL_strcasecmp(value, "nintendo"))
        return LabelStyle::Nintendo;
    if (!SDL_strcasecmp(value, "playstation"))
        return LabelStyle::PlayStation;
    if (!SDL_strcasecmp(value, "xbox"))
        return LabelStyle::Xbox;
    return LabelStyle::Auto;
}

} // namespace

// ---------------------------------------------------------------------------

bool init(Uint32 flags) {
    // Keep A/B/X/Y positional on Nintendo-style pads, matching SDL3's
    // south/east/west/north buttons. Prompts use buttonLabel() instead.
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
#ifdef GRPP_SDL2
    // GLES contexts: use EGL on X11 as SDL3 does, rather than GLX's ES profile
    // (often missing swap control, and absent on many ARM drivers). The
    // SDL_VIDEO_X11_FORCE_EGL environment variable still takes precedence.
    SDL_SetHint(SDL_HINT_VIDEO_X11_FORCE_EGL, "1");
#endif
    return SDL_Init(flags) == 0;
}
bool initSubSystem(Uint32 flags) { return SDL_InitSubSystem(flags) == 0; }
Uint64 ticksNS() {
    static const Uint64 frequency = SDL_GetPerformanceFrequency();
    static const Uint64 start = SDL_GetPerformanceCounter();
    const Uint64 elapsed = SDL_GetPerformanceCounter() - start;
    return (elapsed / frequency) * 1000000000ull +
           (elapsed % frequency) * 1000000000ull / frequency;
}
void delayNS(Uint64 ns) { SDL_Delay(Uint32(ns / 1000000ull)); }

bool pollEvent(MinoEvent *event) {
    auto &queue = pushed();
    if (!queue.empty()) {
        if (event) {
            *event = queue.front();
            queue.pop_front();
        }
        return true;
    }
    SDL_Event raw;
    while (SDL_PollEvent(&raw)) {
        MinoEvent translated;
        if (!translate(raw, translated))
            continue;
        if (event)
            *event = translated;
        else
            queue.push_back(translated);
        return true;
    }
    return false;
}
bool pushEvent(const MinoEvent *event) {
    pushed().push_back(*event);
    return true;
}
bool addEventWatch(EventFilter filter, void *userdata) {
    auto *watch = new Watch{filter, userdata};
    watches().push_back(watch);
    SDL_AddEventWatch(watchTrampoline, watch);
    return true;
}
void removeEventWatch(EventFilter filter, void *userdata) {
    auto &list = watches();
    for (auto it = list.begin(); it != list.end();) {
        if ((*it)->filter == filter && (*it)->userdata == userdata) {
            SDL_DelEventWatch(watchTrampoline, *it);
            delete *it;
            it = list.erase(it);
        } else
            ++it;
    }
}

SDL_Window *createWindow(const char *title, int w, int h, Uint32 flags) {
    // Handheld launch scripts set MINO_FULLSCREEN=1. KMSDRM is always
    // fullscreen regardless; this covers X11/Wayland-based firmware.
    const char *fullscreen = SDL_getenv("MINO_FULLSCREEN");
    if (fullscreen && SDL_atoi(fullscreen) != 0)
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    return SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags);
}
bool windowSizeInPixels(SDL_Window *window, int *w, int *h) {
    SDL_GL_GetDrawableSize(window, w, h);
    return true;
}
float windowPixelDensity(SDL_Window *window) {
    int points = 0, pixels = 0, unused = 0;
    SDL_GetWindowSize(window, &points, &unused);
    SDL_GL_GetDrawableSize(window, &pixels, &unused);
    return points > 0 && pixels > 0 ? float(pixels) / float(points) : 1.0f;
}
SDL_TouchID *touchDevices(int *count) {
    const int n = std::max(SDL_GetNumTouchDevices(), 0);
    auto *list = static_cast<SDL_TouchID *>(SDL_calloc(size_t(n) + 1, sizeof(SDL_TouchID)));
    for (int i = 0; list && i < n; ++i)
        list[i] = SDL_GetTouchDevice(i);
    if (count)
        *count = list ? n : 0;
    return list;
}
bool hasKeyboard() {
    // SDL2 cannot enumerate keyboards. Handheld scripts map pads to keys via
    // gptokeyb, so a keyboard is always assumed (it only affects menu focus).
    return true;
}

// ------------------------------------------------------------------ audio --
// SDL3 lets any number of streams play on the default device. SDL2 opens a
// device per call, and some drivers allow only one, so every stream here shares
// one SDL2 device and the callback mixes the resumed streams.

namespace {
struct AudioStream : MinoAudioStream {
    MinoAudioStreamCallback callback = nullptr;
    void *userdata = nullptr;
    bool paused = true; // SDL3 device streams start paused.
    Uint8 *out = nullptr;
    int outLen = 0, outPos = 0;
};
struct SharedDevice {
    SDL_AudioDeviceID id = 0;
    MinoAudioSpec spec{};
    std::vector<AudioStream *> streams;
    std::vector<Uint8> scratch;
};
SharedDevice &device() {
    static SharedDevice shared;
    return shared;
}
void fill(AudioStream *s, Uint8 *buffer, int len) {
    std::memset(buffer, 0, size_t(len));
    s->out = buffer;
    s->outLen = len;
    s->outPos = 0;
    s->callback(s->userdata, s, len, len);
    s->out = nullptr;
    s->outLen = s->outPos = 0;
}
void SDLCALL audioTrampoline(void *, Uint8 *stream, int len) {
    auto &d = device();
    std::memset(stream, 0, size_t(len));
    bool first = true;
    for (AudioStream *s : d.streams) {
        if (s->paused)
            continue;
        if (first) {
            fill(s, stream, len);
            first = false;
            continue;
        }
        if (d.scratch.size() < size_t(len))
            continue; // sized on open; never allocate on the audio thread
        fill(s, d.scratch.data(), len);
        if (d.spec.format == AUDIO_F32SYS) {
            auto *dst = reinterpret_cast<float *>(stream);
            const auto *src = reinterpret_cast<const float *>(d.scratch.data());
            for (size_t i = 0; i < size_t(len) / sizeof(float); ++i)
                dst[i] = std::clamp(dst[i] + src[i], -1.0f, 1.0f);
        } else {
            SDL_MixAudioFormat(stream, d.scratch.data(), d.spec.format, Uint32(len),
                               SDL_MIX_MAXVOLUME);
        }
    }
}
} // namespace

MinoAudioStream *openAudioDeviceStream(Uint32, const MinoAudioSpec *spec,
                                       MinoAudioStreamCallback callback, void *userdata) {
    auto &d = device();
    if (d.id && (spec->format != d.spec.format || spec->channels != d.spec.channels ||
                 spec->freq != d.spec.freq)) {
        SDL_SetError("All audio streams must share one format on SDL2");
        return nullptr;
    }
    if (!d.id) {
        SDL_AudioSpec want{};
        want.freq = spec->freq;
        want.format = spec->format;
        want.channels = Uint8(spec->channels);
        // Small enough for responsive effects, large enough for slow handhelds.
        want.samples = 1024;
        if (const char *samples = SDL_getenv("MINO_AUDIO_SAMPLES"))
            want.samples = Uint16(std::clamp(SDL_atoi(samples), 256, 8192));
        want.callback = audioTrampoline;
        SDL_AudioSpec have{};
        // No allowed changes: SDL2 converts to whatever the hardware needs.
        d.id = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (!d.id)
            return nullptr;
        d.spec = *spec;
        d.scratch.assign(size_t(have.size), 0);
    }
    auto *s = new AudioStream;
    s->callback = callback;
    s->userdata = userdata;
    SDL_LockAudioDevice(d.id);
    d.streams.push_back(s);
    SDL_UnlockAudioDevice(d.id);
    return s;
}
bool putAudioStreamData(MinoAudioStream *stream, const void *buf, int len) {
    auto *s = static_cast<AudioStream *>(stream);
    if (!s || !s->out || len < 0)
        return false;
    const int count = std::min(len, s->outLen - s->outPos);
    std::memcpy(s->out + s->outPos, buf, size_t(count));
    s->outPos += count;
    return count == len;
}
bool resumeAudioStreamDevice(MinoAudioStream *stream) {
    auto &d = device();
    SDL_LockAudioDevice(d.id);
    static_cast<AudioStream *>(stream)->paused = false;
    SDL_UnlockAudioDevice(d.id);
    SDL_PauseAudioDevice(d.id, 0);
    return true;
}
bool lockAudioStream(MinoAudioStream *) {
    SDL_LockAudioDevice(device().id);
    return true;
}
bool unlockAudioStream(MinoAudioStream *) {
    SDL_UnlockAudioDevice(device().id);
    return true;
}
void destroyAudioStream(MinoAudioStream *stream) {
    auto *s = static_cast<AudioStream *>(stream);
    auto &d = device();
    if (!s || !d.id)
        return;
    SDL_LockAudioDevice(d.id); // waits for a running callback
    d.streams.erase(std::remove(d.streams.begin(), d.streams.end(), s), d.streams.end());
    const bool last = d.streams.empty();
    SDL_UnlockAudioDevice(d.id);
    delete s;
    if (last) {
        SDL_CloseAudioDevice(d.id);
        d = SharedDevice{};
    }
}

// ---------------------------------------------------------------- gamepad --

SDL_JoystickID *gamepads(int *count) {
    const int n = std::max(SDL_NumJoysticks(), 0);
    auto *list = static_cast<SDL_JoystickID *>(SDL_calloc(size_t(n) + 1, sizeof(SDL_JoystickID)));
    int found = 0;
    for (int i = 0; list && i < n; ++i)
        if (SDL_IsGameController(i))
            list[found++] = SDL_JoystickGetDeviceInstanceID(i);
    if (count)
        *count = found;
    return list;
}
SDL_GameController *openGamepad(SDL_JoystickID instance) {
    for (int i = 0; i < SDL_NumJoysticks(); ++i)
        if (SDL_JoystickGetDeviceInstanceID(i) == instance)
            return SDL_IsGameController(i) ? SDL_GameControllerOpen(i) : nullptr;
    return nullptr;
}
MinoGamepadButtonLabel buttonLabel(SDL_GameController *pad, SDL_GameControllerButton button) {
    LabelStyle style = labelOverride();
    if (style == LabelStyle::Auto) {
        switch (SDL_GameControllerGetType(pad)) {
        case SDL_CONTROLLER_TYPE_PS3:
        case SDL_CONTROLLER_TYPE_PS4:
        case SDL_CONTROLLER_TYPE_PS5:
            style = LabelStyle::PlayStation;
            break;
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO:
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
        case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
            style = LabelStyle::Nintendo;
            break;
        default:
            style = LabelStyle::Xbox;
            break;
        }
    }
    // Positional order: south, east, west, north.
    static const MinoGamepadButtonLabel labels[3][4] = {
        {MINO_LABEL_A, MINO_LABEL_B, MINO_LABEL_X, MINO_LABEL_Y},
        {MINO_LABEL_B, MINO_LABEL_A, MINO_LABEL_Y, MINO_LABEL_X},
        {MINO_LABEL_CROSS, MINO_LABEL_CIRCLE, MINO_LABEL_SQUARE, MINO_LABEL_TRIANGLE},
    };
    if (button < SDL_CONTROLLER_BUTTON_A || button > SDL_CONTROLLER_BUTTON_Y)
        return MINO_LABEL_UNKNOWN;
    const int row = style == LabelStyle::Nintendo ? 1 : style == LabelStyle::PlayStation ? 2 : 0;
    return labels[row][int(button) - int(SDL_CONTROLLER_BUTTON_A)];
}

// ---------------------------------------------------------------- sensors --

int *sensors(int *count) {
    const int n = std::max(SDL_NumSensors(), 0);
    auto *list = static_cast<int *>(SDL_calloc(size_t(n) + 1, sizeof(int)));
    for (int i = 0; list && i < n; ++i)
        list[i] = i;
    if (count)
        *count = list ? n : 0;
    return list;
}
bool sensorData(SDL_Sensor *sensor, float *data, int count) {
    return SDL_SensorGetData(sensor, data, count) == 0;
}

// ------------------------------------------------------------------ files --

bool createDirectory(const char *path) {
    // SDL3 creates missing parents and succeeds when the directory exists.
    std::string p = path ? path : "";
    while (p.size() > 1 && (p.back() == '/' || p.back() == '\\'))
        p.pop_back();
    if (p.empty())
        return false;
    for (size_t i = 1; i <= p.size(); ++i) {
        if (i != p.size() && p[i] != '/' && p[i] != '\\')
            continue;
        const std::string part = p.substr(0, i);
#ifdef _WIN32
        const int rc = _mkdir(part.c_str());
#else
        const int rc = mkdir(part.c_str(), 0755);
#endif
        if (rc != 0 && errno != EEXIST) {
            SDL_SetError("Couldn't create directory '%s': %s", part.c_str(), std::strerror(errno));
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------- display --

const char *basePath() {
    // SDL3 returns a cached string the caller must not free; SDL2 allocates.
    static char *path = SDL_GetBasePath();
    return path;
}
const MinoDisplayMode *currentDisplayMode(int display) {
    static MinoDisplayMode result;
    SDL_DisplayMode mode{};
    if (SDL_GetCurrentDisplayMode(display, &mode) != 0)
        return nullptr;
    result = MinoDisplayMode{display,
                             mode.format,
                             mode.w,
                             mode.h,
                             1.0f,
                             float(mode.refresh_rate),
                             mode.refresh_rate,
                             mode.refresh_rate ? 1 : 0};
    return &result;
}
namespace {
// SDL3 picks the kind of fullscreen ahead of entering it: no mode means
// borderless desktop fullscreen, a mode means exclusive fullscreen.
bool &exclusiveFullscreen() {
    static bool exclusive = false;
    return exclusive;
}
} // namespace
bool setWindowFullscreenMode(SDL_Window *window, const MinoDisplayMode *mode) {
    exclusiveFullscreen() = mode != nullptr;
    if (!mode)
        return true;
    SDL_DisplayMode wanted{};
    wanted.format = mode->format;
    wanted.w = mode->w;
    wanted.h = mode->h;
    wanted.refresh_rate = mode->refresh_rate_numerator && mode->refresh_rate_denominator
                              ? mode->refresh_rate_numerator / mode->refresh_rate_denominator
                              : int(mode->refresh_rate);
    return SDL_SetWindowDisplayMode(window, &wanted) == 0;
}
bool setWindowFullscreen(SDL_Window *window, bool fullscreen) {
    const Uint32 flags = !fullscreen             ? 0
                         : exclusiveFullscreen() ? SDL_WINDOW_FULLSCREEN
                                                 : SDL_WINDOW_FULLSCREEN_DESKTOP;
    return SDL_SetWindowFullscreen(window, flags) == 0;
}
float windowDisplayScale(SDL_Window *window) {
    // SDL2 has no content scale; the drawable/window ratio covers HiDPI.
    return windowPixelDensity(window);
}

// --------------------------------------------------------------- input --

const bool *keyboardState(int *count) {
    static bool keys[SDL_NUM_SCANCODES];
    int n = 0;
    const Uint8 *state = SDL_GetKeyboardState(&n);
    n = std::min(n, int(SDL_NUM_SCANCODES));
    for (int i = 0; i < n; ++i)
        keys[i] = state[i] != 0;
    if (count)
        *count = n;
    return keys;
}
Uint32 mouseState(float *x, float *y) {
    int ix = 0, iy = 0;
    const Uint32 buttons = SDL_GetMouseState(&ix, &iy);
    if (x)
        *x = float(ix);
    if (y)
        *y = float(iy);
    return buttons;
}

// --------------------------------------------------------- audio data --

bool loadWAV(const char *path, MinoAudioSpec *spec, Uint8 **buffer, Uint32 *length) {
    SDL_AudioSpec loaded{};
    if (!SDL_LoadWAV(path, &loaded, buffer, length))
        return false;
    spec->format = loaded.format;
    spec->channels = loaded.channels;
    spec->freq = loaded.freq;
    return true;
}
bool convertAudioSamples(const MinoAudioSpec *srcSpec, const Uint8 *srcData, int srcLength,
                         const MinoAudioSpec *dstSpec, Uint8 **dstData, int *dstLength) {
    *dstData = nullptr;
    *dstLength = 0;
    SDL_AudioCVT cvt;
    const int built =
        SDL_BuildAudioCVT(&cvt, srcSpec->format, Uint8(srcSpec->channels), srcSpec->freq,
                          dstSpec->format, Uint8(dstSpec->channels), dstSpec->freq);
    if (built < 0)
        return false;
    cvt.len = srcLength;
    cvt.buf =
        static_cast<Uint8 *>(SDL_malloc(size_t(srcLength) * size_t(std::max(cvt.len_mult, 1))));
    if (!cvt.buf)
        return SDL_OutOfMemory() == 0;
    std::memcpy(cvt.buf, srcData, size_t(srcLength));
    if (built > 0 && SDL_ConvertAudio(&cvt) != 0) {
        SDL_free(cvt.buf);
        return false;
    }
    *dstData = cvt.buf;
    *dstLength = built > 0 ? cvt.len_cvt : srcLength;
    return true;
}

} // namespace mino_sdl2
