// sdl3_on_sdl2.h - the subset of the SDL3 API used by the Gridrunner++ app
// (main.cpp, audio.cpp, gles_renderer.cpp, beam_renderer.cpp), implemented on
// SDL2. Shared with OpenMinotaur's SDL2 shell, extended for window modes,
// cursors, WAV loading and audio conversion.
//
// Selected with -DGRPP_SDL2=ON. src/sdl2/include/SDL3/*.h forward here, so the
// sources compile unchanged against either SDL major version. Only the calls
// the desktop/handheld app makes are covered (not the Android-only paths).
//
// SDL3 reports success as `true`; SDL2 as `0`. Every call whose result the
// shell tests is wrapped so it keeps SDL3's meaning.
#pragma once

#include <SDL.h>

#if !SDL_VERSION_ATLEAST(2, 24, 0)
#error "OpenMinotaur's SDL2 shell needs SDL 2.24 or newer headers"
#endif

#include <cstddef>
#include <cstdint>

// ----------------------------------------------------------------- events --
// SDL3 event layout for the fields the shell reads. Values are SDL2's where
// SDL2 has the same event, otherwise private codes that SDL2 never emits.
enum : Uint32 {
    MINO_EVENT_WINDOW_RESIZED = 0xF100,
    MINO_EVENT_WINDOW_PIXEL_SIZE_CHANGED,
    MINO_EVENT_WINDOW_MINIMIZED,
    MINO_EVENT_WINDOW_RESTORED,
    MINO_EVENT_FINGER_CANCELED,
    MINO_EVENT_WINDOW_FOCUS_GAINED,
    MINO_EVENT_WINDOW_FOCUS_LOST,
    MINO_EVENT_WINDOW_MOUSE_ENTER,
    MINO_EVENT_WINDOW_MOUSE_LEAVE,
    MINO_EVENT_WINDOW_DISPLAY_CHANGED,
    MINO_EVENT_DISPLAY_ORIENTATION,
    MINO_EVENT_DISPLAY_CURRENT_MODE_CHANGED,
};

struct MinoCommonEvent {
    Uint32 type;
    Uint32 reserved;
    Uint64 timestamp;
};
struct MinoKeyboardEvent {
    Uint32 type;
    Uint32 windowID;
    SDL_Keycode key;
    SDL_Scancode scancode;
    Uint16 mod;
    bool down;
    bool repeat;
};
struct MinoTouchFingerEvent {
    Uint32 type;
    Uint32 windowID;
    SDL_TouchID touchID;
    SDL_FingerID fingerID;
    float x, y, dx, dy, pressure;
};
struct MinoMouseButtonEvent {
    Uint32 type;
    Uint32 windowID;
    Uint32 which;
    Uint8 button;
    bool down;
    Uint8 clicks;
    float x, y;
};
struct MinoMouseMotionEvent {
    Uint32 type;
    Uint32 windowID;
    Uint32 which;
    Uint32 state;
    float x, y, xrel, yrel;
};
struct MinoGamepadButtonEvent {
    Uint32 type;
    SDL_JoystickID which;
    Uint8 button;
    bool down;
};
struct MinoGamepadDeviceEvent {
    Uint32 type;
    SDL_JoystickID which; // SDL3 semantics: always an instance ID
};
struct MinoWindowEvent {
    Uint32 type;
    Uint32 windowID;
    Sint32 data1, data2;
};
union MinoEvent {
    Uint32 type;
    MinoCommonEvent common;
    MinoKeyboardEvent key;
    MinoTouchFingerEvent tfinger;
    MinoMouseButtonEvent button;
    MinoMouseMotionEvent motion;
    MinoGamepadDeviceEvent gdevice;
    MinoGamepadButtonEvent gbutton;
    MinoWindowEvent window;
    Uint8 padding[128];
};

// ------------------------------------------------------------------ audio --
struct MinoAudioSpec {
    SDL_AudioFormat format;
    int channels;
    int freq;
};
struct MinoAudioStream;
typedef void(SDLCALL *MinoAudioStreamCallback)(void *userdata, MinoAudioStream *stream,
                                               int additional_amount, int total_amount);

// ---------------------------------------------------------------- gamepad --
enum MinoGamepadButtonLabel {
    MINO_LABEL_UNKNOWN,
    MINO_LABEL_A,
    MINO_LABEL_B,
    MINO_LABEL_X,
    MINO_LABEL_Y,
    MINO_LABEL_CROSS,
    MINO_LABEL_CIRCLE,
    MINO_LABEL_SQUARE,
    MINO_LABEL_TRIANGLE,
};

// ---------------------------------------------------------------- display --
struct MinoDisplayMode {
    int displayID;
    Uint32 format;
    int w, h;
    float pixel_density;
    float refresh_rate;
    int refresh_rate_numerator;
    int refresh_rate_denominator;
};

// ---------------------------------------------------------- implementation --
namespace mino_sdl2 {
bool init(Uint32 flags);
bool initSubSystem(Uint32 flags);
Uint64 ticksNS();
void delayNS(Uint64 ns);

bool pollEvent(MinoEvent *event);
bool pushEvent(const MinoEvent *event);
typedef bool(SDLCALL *EventFilter)(void *userdata, MinoEvent *event);
bool addEventWatch(EventFilter filter, void *userdata);
void removeEventWatch(EventFilter filter, void *userdata);

SDL_Window *createWindow(const char *title, int w, int h, Uint32 flags);
bool windowSizeInPixels(SDL_Window *window, int *w, int *h);
float windowPixelDensity(SDL_Window *window);
SDL_TouchID *touchDevices(int *count);
bool hasKeyboard();

MinoAudioStream *openAudioDeviceStream(Uint32 device, const MinoAudioSpec *spec,
                                       MinoAudioStreamCallback callback, void *userdata);
bool putAudioStreamData(MinoAudioStream *stream, const void *buf, int len);
bool resumeAudioStreamDevice(MinoAudioStream *stream);
bool lockAudioStream(MinoAudioStream *stream);
bool unlockAudioStream(MinoAudioStream *stream);
void destroyAudioStream(MinoAudioStream *stream);

SDL_JoystickID *gamepads(int *count);
SDL_GameController *openGamepad(SDL_JoystickID instance);
MinoGamepadButtonLabel buttonLabel(SDL_GameController *pad, SDL_GameControllerButton button);

int *sensors(int *count);
bool sensorData(SDL_Sensor *sensor, float *data, int count);

bool createDirectory(const char *path);

const char *basePath();
const MinoDisplayMode *currentDisplayMode(int display);
bool setWindowFullscreenMode(SDL_Window *window, const MinoDisplayMode *mode);
bool setWindowFullscreen(SDL_Window *window, bool fullscreen);
float windowDisplayScale(SDL_Window *window);
const bool *keyboardState(int *count);
Uint32 mouseState(float *x, float *y);
bool loadWAV(const char *path, MinoAudioSpec *spec, Uint8 **buffer, Uint32 *length);
bool convertAudioSamples(const MinoAudioSpec *srcSpec, const Uint8 *srcData, int srcLength,
                         const MinoAudioSpec *dstSpec, Uint8 **dstData, int *dstLength);

inline bool glMakeCurrent(SDL_Window *window, SDL_GLContext context) {
    return SDL_GL_MakeCurrent(window, context) == 0;
}
inline bool glSetSwapInterval(int interval) { return SDL_GL_SetSwapInterval(interval) == 0; }
inline bool setWindowBordered(SDL_Window *window, bool bordered) {
    SDL_SetWindowBordered(window, bordered ? SDL_TRUE : SDL_FALSE);
    return true;
}
inline bool setWindowSize(SDL_Window *window, int w, int h) {
    SDL_SetWindowSize(window, w, h);
    return true;
}
inline bool setWindowPosition(SDL_Window *window, int x, int y) {
    SDL_SetWindowPosition(window, x, y);
    return true;
}
inline bool setWindowMouseGrab(SDL_Window *window, bool grabbed) {
    SDL_SetWindowMouseGrab(window, grabbed ? SDL_TRUE : SDL_FALSE);
    return true;
}
inline bool setRelativeMouseMode(bool enabled) {
    return SDL_SetRelativeMouseMode(enabled ? SDL_TRUE : SDL_FALSE) == 0;
}
inline bool captureMouse(bool enabled) {
    return SDL_CaptureMouse(enabled ? SDL_TRUE : SDL_FALSE) == 0;
}
inline bool showCursor(bool visible) {
    return SDL_ShowCursor(visible ? SDL_ENABLE : SDL_DISABLE) >= 0;
}
inline SDL_JoystickID gamepadID(SDL_GameController *pad) {
    return SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad));
}
} // namespace mino_sdl2

#ifndef MINO_SDL3_ON_SDL2_IMPLEMENTATION

// Types.
#define SDL_Event MinoEvent
#define SDL_AudioSpec MinoAudioSpec
#define SDL_AudioStream MinoAudioStream
#define SDL_WindowFlags Uint32
#define SDL_Gamepad SDL_GameController
#define SDL_GamepadButton SDL_GameControllerButton
#define SDL_GamepadAxis SDL_GameControllerAxis
#define SDL_GamepadType SDL_GameControllerType
#define SDL_GamepadButtonLabel MinoGamepadButtonLabel
#define SDL_DisplayID int

// Initialisation.
#define SDL_INIT_GAMEPAD SDL_INIT_GAMECONTROLLER
#define SDL_Init(flags) mino_sdl2::init(flags)
#define SDL_InitSubSystem(flags) mino_sdl2::initSubSystem(flags)
#define SDL_GetTicksNS() mino_sdl2::ticksNS()
#define SDL_DelayPrecise(ns) mino_sdl2::delayNS(ns)

// Events.
#define SDL_EVENT_QUIT SDL_QUIT
#define SDL_EVENT_KEY_DOWN SDL_KEYDOWN
#define SDL_EVENT_KEY_UP SDL_KEYUP
#define SDL_EVENT_DID_ENTER_BACKGROUND SDL_APP_DIDENTERBACKGROUND
#define SDL_EVENT_GAMEPAD_BUTTON_DOWN SDL_CONTROLLERBUTTONDOWN
#define SDL_EVENT_GAMEPAD_BUTTON_UP SDL_CONTROLLERBUTTONUP
#define SDL_EVENT_WINDOW_FOCUS_GAINED MINO_EVENT_WINDOW_FOCUS_GAINED
#define SDL_EVENT_WINDOW_FOCUS_LOST MINO_EVENT_WINDOW_FOCUS_LOST
#define SDL_EVENT_WINDOW_MOUSE_ENTER MINO_EVENT_WINDOW_MOUSE_ENTER
#define SDL_EVENT_WINDOW_MOUSE_LEAVE MINO_EVENT_WINDOW_MOUSE_LEAVE
#define SDL_EVENT_WINDOW_DISPLAY_CHANGED MINO_EVENT_WINDOW_DISPLAY_CHANGED
#define SDL_EVENT_DISPLAY_ORIENTATION MINO_EVENT_DISPLAY_ORIENTATION
#define SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED MINO_EVENT_DISPLAY_CURRENT_MODE_CHANGED
#define SDL_EVENT_MOUSE_MOTION SDL_MOUSEMOTION
#define SDL_EVENT_MOUSE_BUTTON_DOWN SDL_MOUSEBUTTONDOWN
#define SDL_EVENT_MOUSE_BUTTON_UP SDL_MOUSEBUTTONUP
#define SDL_EVENT_FINGER_DOWN SDL_FINGERDOWN
#define SDL_EVENT_FINGER_UP SDL_FINGERUP
#define SDL_EVENT_FINGER_MOTION SDL_FINGERMOTION
#define SDL_EVENT_FINGER_CANCELED MINO_EVENT_FINGER_CANCELED
#define SDL_EVENT_GAMEPAD_ADDED SDL_CONTROLLERDEVICEADDED
#define SDL_EVENT_GAMEPAD_REMOVED SDL_CONTROLLERDEVICEREMOVED
#define SDL_EVENT_GAMEPAD_REMAPPED SDL_CONTROLLERDEVICEREMAPPED
#define SDL_EVENT_RENDER_DEVICE_RESET SDL_RENDER_DEVICE_RESET
#define SDL_EVENT_WILL_ENTER_BACKGROUND SDL_APP_WILLENTERBACKGROUND
#define SDL_EVENT_DID_ENTER_FOREGROUND SDL_APP_DIDENTERFOREGROUND
#define SDL_EVENT_WINDOW_RESIZED MINO_EVENT_WINDOW_RESIZED
#define SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED MINO_EVENT_WINDOW_PIXEL_SIZE_CHANGED
#define SDL_EVENT_WINDOW_MINIMIZED MINO_EVENT_WINDOW_MINIMIZED
#define SDL_EVENT_WINDOW_RESTORED MINO_EVENT_WINDOW_RESTORED
#define SDL_PollEvent(e) mino_sdl2::pollEvent(e)
#define SDL_PushEvent(e) mino_sdl2::pushEvent(e)
#define SDL_AddEventWatch(f, u) mino_sdl2::addEventWatch(f, u)
#define SDL_RemoveEventWatch(f, u) mino_sdl2::removeEventWatch(f, u)
#define SDLK_A SDLK_a
#define SDLK_P SDLK_p
#define SDL_GetKeyboardState(count) mino_sdl2::keyboardState(count)

// Mouse and cursor.
#define SDL_MouseID Uint32
#define SDL_PEN_MOUSEID (Uint32(-2))
#define SDL_HasMouse() true
#define SDL_GetMouseState(x, y) mino_sdl2::mouseState(x, y)
#define SDL_ShowCursor() mino_sdl2::showCursor(true)
#define SDL_HideCursor() mino_sdl2::showCursor(false)
#define SDL_SetWindowRelativeMouseMode(win, on) mino_sdl2::setRelativeMouseMode(on)
#define SDL_SetWindowMouseGrab(win, on) mino_sdl2::setWindowMouseGrab(win, on)
#define SDL_CaptureMouse(on) mino_sdl2::captureMouse(on)

// Video and GL.
#define SDL_WINDOW_HIGH_PIXEL_DENSITY SDL_WINDOW_ALLOW_HIGHDPI
#define SDL_CreateWindow(title, w, h, flags) mino_sdl2::createWindow(title, w, h, flags)
#define SDL_GetWindowSizeInPixels(win, w, h) mino_sdl2::windowSizeInPixels(win, w, h)
#define SDL_GetWindowPixelDensity(win) mino_sdl2::windowPixelDensity(win)
#define SDL_GetDisplayForWindow(win) SDL_GetWindowDisplayIndex(win)
#define SDL_GetCurrentDisplayOrientation(id) SDL_GetDisplayOrientation(id)
#define SDL_GetNaturalDisplayOrientation(id) SDL_ORIENTATION_UNKNOWN
#define SDL_GL_MakeCurrent(win, ctx) mino_sdl2::glMakeCurrent(win, ctx)
#define SDL_GL_DestroyContext(ctx) SDL_GL_DeleteContext(ctx)
#define SDL_GL_SetSwapInterval(interval) mino_sdl2::glSetSwapInterval(interval)
#define SDL_DisplayMode MinoDisplayMode
#define SDL_GetCurrentDisplayMode(display) mino_sdl2::currentDisplayMode(display)
#define SDL_SetWindowFullscreenMode(win, mode) mino_sdl2::setWindowFullscreenMode(win, mode)
#define SDL_SetWindowFullscreen(win, on) mino_sdl2::setWindowFullscreen(win, on)
#define SDL_SetWindowBordered(win, on) mino_sdl2::setWindowBordered(win, on)
#define SDL_SetWindowSize(win, w, h) mino_sdl2::setWindowSize(win, w, h)
#define SDL_SetWindowPosition(win, x, y) mino_sdl2::setWindowPosition(win, x, y)
#define SDL_GetWindowDisplayScale(win) mino_sdl2::windowDisplayScale(win)
#define SDL_SyncWindow(win) (SDL_PumpEvents(), true)
#define SDL_DestroySurface(surface) SDL_FreeSurface(surface)
#define SDL_GetBasePath() mino_sdl2::basePath()
#define SDL_SetAppMetadata(name, version, id) true
#define SDL_HINT_AUDIO_DRIVER SDL_HINT_AUDIODRIVER
#define SDL_GetTouchDevices(count) mino_sdl2::touchDevices(count)
#define SDL_HasKeyboard() mino_sdl2::hasKeyboard()

// Audio: SDL3 device streams, fed from SDL2's pull callback.
#define SDL_AUDIO_F32 AUDIO_F32SYS
#define SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK 0xFFFFFFFFu
#define SDL_OpenAudioDeviceStream(dev, spec, cb, user)                                             \
    mino_sdl2::openAudioDeviceStream(dev, spec, cb, user)
#define SDL_PutAudioStreamData(s, buf, len) mino_sdl2::putAudioStreamData(s, buf, len)
#define SDL_ResumeAudioStreamDevice(s) mino_sdl2::resumeAudioStreamDevice(s)
#define SDL_LockAudioStream(s) mino_sdl2::lockAudioStream(s)
#define SDL_UnlockAudioStream(s) mino_sdl2::unlockAudioStream(s)
#define SDL_DestroyAudioStream(s) mino_sdl2::destroyAudioStream(s)
#undef SDL_LoadWAV // SDL2 defines it as a macro over SDL_LoadWAV_RW.
#define SDL_LoadWAV(path, spec, buf, len) mino_sdl2::loadWAV(path, spec, buf, len)
#define SDL_ConvertAudioSamples(ss, sd, sl, ds, dd, dl)                                            \
    mino_sdl2::convertAudioSamples(ss, sd, sl, ds, dd, dl)

// Gamepads. SDL2's A/B/X/Y are positional (south/east/west/north) like
// SDL3's buttons once SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS is "0",
// which mino_sdl2::init sets. The enum orders match up to MISC1.
#define SDL_GetGamepads(count) mino_sdl2::gamepads(count)
#define SDL_OpenGamepad(id) mino_sdl2::openGamepad(id)
#define SDL_CloseGamepad(pad) SDL_GameControllerClose(pad)
#define SDL_GetGamepadID(pad) mino_sdl2::gamepadID(pad)
#define SDL_GetGamepadName(pad) SDL_GameControllerName(pad)
#define SDL_GetGamepadType(pad) SDL_GameControllerGetType(pad)
#define SDL_GetGamepadAxis(pad, axis) SDL_GameControllerGetAxis(pad, axis)
#define SDL_GetGamepadButton(pad, button) (SDL_GameControllerGetButton(pad, button) != 0)
#define SDL_GetGamepadButtonLabel(pad, button) mino_sdl2::buttonLabel(pad, button)
#define SDL_GetGamepadStringForButton(button) SDL_GameControllerGetStringForButton(button)

#define SDL_GAMEPAD_BUTTON_SOUTH SDL_CONTROLLER_BUTTON_A
#define SDL_GAMEPAD_BUTTON_EAST SDL_CONTROLLER_BUTTON_B
#define SDL_GAMEPAD_BUTTON_WEST SDL_CONTROLLER_BUTTON_X
#define SDL_GAMEPAD_BUTTON_NORTH SDL_CONTROLLER_BUTTON_Y
#define SDL_GAMEPAD_BUTTON_BACK SDL_CONTROLLER_BUTTON_BACK
#define SDL_GAMEPAD_BUTTON_GUIDE SDL_CONTROLLER_BUTTON_GUIDE
#define SDL_GAMEPAD_BUTTON_START SDL_CONTROLLER_BUTTON_START
#define SDL_GAMEPAD_BUTTON_LEFT_STICK SDL_CONTROLLER_BUTTON_LEFTSTICK
#define SDL_GAMEPAD_BUTTON_RIGHT_STICK SDL_CONTROLLER_BUTTON_RIGHTSTICK
#define SDL_GAMEPAD_BUTTON_LEFT_SHOULDER SDL_CONTROLLER_BUTTON_LEFTSHOULDER
#define SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER SDL_CONTROLLER_BUTTON_RIGHTSHOULDER
#define SDL_GAMEPAD_BUTTON_DPAD_UP SDL_CONTROLLER_BUTTON_DPAD_UP
#define SDL_GAMEPAD_BUTTON_DPAD_DOWN SDL_CONTROLLER_BUTTON_DPAD_DOWN
#define SDL_GAMEPAD_BUTTON_DPAD_LEFT SDL_CONTROLLER_BUTTON_DPAD_LEFT
#define SDL_GAMEPAD_BUTTON_DPAD_RIGHT SDL_CONTROLLER_BUTTON_DPAD_RIGHT
#define SDL_GAMEPAD_BUTTON_COUNT SDL_CONTROLLER_BUTTON_MAX
#define SDL_GAMEPAD_AXIS_LEFTX SDL_CONTROLLER_AXIS_LEFTX
#define SDL_GAMEPAD_AXIS_LEFTY SDL_CONTROLLER_AXIS_LEFTY
#define SDL_GAMEPAD_AXIS_RIGHTX SDL_CONTROLLER_AXIS_RIGHTX
#define SDL_GAMEPAD_AXIS_RIGHTY SDL_CONTROLLER_AXIS_RIGHTY
#define SDL_GAMEPAD_AXIS_LEFT_TRIGGER SDL_CONTROLLER_AXIS_TRIGGERLEFT
#define SDL_GAMEPAD_AXIS_RIGHT_TRIGGER SDL_CONTROLLER_AXIS_TRIGGERRIGHT
#define SDL_GAMEPAD_AXIS_COUNT SDL_CONTROLLER_AXIS_MAX
#define SDL_GAMEPAD_TYPE_XBOX360 SDL_CONTROLLER_TYPE_XBOX360
#define SDL_GAMEPAD_TYPE_XBOXONE SDL_CONTROLLER_TYPE_XBOXONE
#define SDL_GAMEPAD_TYPE_PS3 SDL_CONTROLLER_TYPE_PS3
#define SDL_GAMEPAD_TYPE_PS4 SDL_CONTROLLER_TYPE_PS4
#define SDL_GAMEPAD_TYPE_PS5 SDL_CONTROLLER_TYPE_PS5
#define SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO
#define SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_LEFT
#define SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT                                              \
    SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT
#define SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR
#define SDL_GAMEPAD_BUTTON_LABEL_A MINO_LABEL_A
#define SDL_GAMEPAD_BUTTON_LABEL_B MINO_LABEL_B
#define SDL_GAMEPAD_BUTTON_LABEL_X MINO_LABEL_X
#define SDL_GAMEPAD_BUTTON_LABEL_Y MINO_LABEL_Y
#define SDL_GAMEPAD_BUTTON_LABEL_CROSS MINO_LABEL_CROSS
#define SDL_GAMEPAD_BUTTON_LABEL_CIRCLE MINO_LABEL_CIRCLE
#define SDL_GAMEPAD_BUTTON_LABEL_SQUARE MINO_LABEL_SQUARE
#define SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE MINO_LABEL_TRIANGLE

// Sensors: SDL3 IDs become SDL2 device indices.
#define SDL_GetSensors(count) mino_sdl2::sensors(count)
#define SDL_GetSensorTypeForID(index) SDL_SensorGetDeviceType(index)
#define SDL_OpenSensor(index) SDL_SensorOpen(index)
#define SDL_CloseSensor(sensor) SDL_SensorClose(sensor)
#define SDL_GetSensorData(sensor, data, n) mino_sdl2::sensorData(sensor, data, n)

// Files.
#define SDL_IOFromFile(path, mode) SDL_RWFromFile(path, mode)
#define SDL_ReadIO(io, ptr, size) SDL_RWread(io, ptr, 1, size)
#define SDL_CloseIO(io) SDL_RWclose(io)
#define SDL_GetIOStatus(io) 0
#define SDL_IO_STATUS_ERROR 1
#define SDL_CreateDirectory(path) mino_sdl2::createDirectory(path)

// SDL2 has no native file dialog: the request completes with no selection.
#define SDL_ShowOpenFileDialog(cb, user, win, filters, nfilters, location, many)                   \
    (cb)(user, nullptr, -1)

#endif // MINO_SDL3_ON_SDL2_IMPLEMENTATION
