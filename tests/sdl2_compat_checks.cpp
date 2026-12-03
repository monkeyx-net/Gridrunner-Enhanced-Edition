// Checks the SDL3-on-SDL2 layer (src/sdl2): gamepad IDs and labels,
// event translation, pushed events, directory creation and timing.
// Needs SDL 2.24+ for virtual joysticks; run with SDL_VIDEODRIVER=dummy.
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdlib>

static int failures = 0;
#define CHECK(c)                                                                                   \
    do {                                                                                           \
        if (!(c)) {                                                                                \
            std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c);                                \
            ++failures;                                                                            \
        }                                                                                          \
    } while (0)

int main() {
    CHECK(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD));
    // Occupy device index 0 with a plain joystick first, so index != instance id.
    const int dummy = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 2, 4, 0);
    SDL_Joystick *dummyJoy = SDL_JoystickOpen(dummy);
    SDL_JoystickClose(dummyJoy);
    SDL_JoystickDetachVirtual(dummy);
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
    }

    SDL_VirtualJoystickDesc desc{};
    desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
    desc.naxes = SDL_CONTROLLER_AXIS_MAX;
    desc.nbuttons = SDL_CONTROLLER_BUTTON_MAX;
    desc.name = "Mino virtual pad";
    const int index = SDL_JoystickAttachVirtualEx(&desc);
    CHECK(index >= 0);
    const SDL_JoystickID instance = SDL_JoystickGetDeviceInstanceID(index);
    std::printf("virtual pad: index %d instance %d\n", index, int(instance));

    bool added = false;
    for (int i = 0; i < 20 && !added; ++i) {
        SDL_PumpEvents();
        while (SDL_PollEvent(&e))
            if (e.type == SDL_EVENT_GAMEPAD_ADDED) {
                CHECK(e.gdevice.which == instance);
                added = true;
            }
        SDL_Delay(5);
    }
    CHECK(added);

    int n = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&n);
    bool listed = false;
    for (int i = 0; i < n; ++i)
        listed |= ids[i] == instance;
    SDL_free(ids);
    CHECK(listed);

    SDL_Gamepad *pad = SDL_OpenGamepad(instance);
    CHECK(pad != nullptr);
    SDL_Joystick *joy = SDL_GameControllerGetJoystick(pad);
    SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_B, 1);
    SDL_JoystickSetVirtualAxis(joy, SDL_CONTROLLER_AXIS_LEFTX, 32767);
    SDL_GameControllerUpdate();
    CHECK(SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_EAST));
    CHECK(!SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH));
    CHECK(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) == 32767);
    CHECK(SDL_GetGamepadID(pad) == instance);

    // Button presses arrive as SDL3 gamepad button events.
    SDL_JoystickSetVirtualButton(joy, SDL_CONTROLLER_BUTTON_START, 1);
    bool pressed = false;
    for (int i = 0; i < 20 && !pressed; ++i) {
        SDL_PumpEvents();
        while (SDL_PollEvent(&e))
            if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
                e.gbutton.button == SDL_GAMEPAD_BUTTON_START) {
                CHECK(e.gbutton.which == instance);
                CHECK(e.gbutton.down);
                pressed = true;
            }
        SDL_Delay(5);
    }
    CHECK(pressed);

    CHECK(SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_SOUTH) == SDL_GAMEPAD_BUTTON_LABEL_A);
    setenv("MINO_PAD_LABELS", "nintendo", 1);
    CHECK(SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_SOUTH) == SDL_GAMEPAD_BUTTON_LABEL_B);
    CHECK(SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_EAST) == SDL_GAMEPAD_BUTTON_LABEL_A);
    setenv("MINO_PAD_LABELS", "playstation", 1);
    CHECK(SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_SOUTH) ==
          SDL_GAMEPAD_BUTTON_LABEL_CROSS);
    CHECK(SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_START) == MINO_LABEL_UNKNOWN);

    SDL_CloseGamepad(pad);
    SDL_JoystickDetachVirtual(index);
    bool removed = false;
    for (int i = 0; i < 20 && !removed; ++i) {
        SDL_PumpEvents();
        while (SDL_PollEvent(&e))
            if (e.type == SDL_EVENT_GAMEPAD_REMOVED) {
                CHECK(e.gdevice.which == instance);
                removed = true;
            }
        SDL_Delay(5);
    }
    CHECK(removed);

    // Pushed events come back first and keep their fields.
    SDL_Event f{};
    f.type = SDL_EVENT_FINGER_DOWN;
    f.tfinger.fingerID = 1234;
    f.tfinger.x = 0.25f;
    CHECK(SDL_PushEvent(&f));
    CHECK(SDL_PollEvent(&e) && e.type == SDL_EVENT_FINGER_DOWN && e.tfinger.fingerID == 1234 &&
          e.tfinger.x == 0.25f);

    // Audio conversion: 22.05 kHz mono S16 to 48 kHz stereo F32.
    {
        const SDL_AudioSpec src{AUDIO_S16SYS, 1, 22050};
        const SDL_AudioSpec dst{SDL_AUDIO_F32, 2, 48000};
        Sint16 samples[2205];
        for (int i = 0; i < 2205; ++i)
            samples[i] = Sint16((i % 100) * 300 - 15000);
        Uint8 *out = nullptr;
        int outLength = 0;
        CHECK(SDL_ConvertAudioSamples(&src, reinterpret_cast<Uint8 *>(samples), int(sizeof samples),
                                      &dst, &out, &outLength));
        // 0.1 s at 48 kHz stereo float is 38400 bytes; resamplers may trim a little.
        CHECK(out && outLength > 37000 && outLength <= 38800 && outLength % 8 == 0);
        SDL_free(out);
    }

    // Display mode and keyboard state.
    {
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(0);
        CHECK(mode && mode->w > 0 && mode->h > 0);
        int keyCount = 0;
        const bool *keys = SDL_GetKeyboardState(&keyCount);
        CHECK(keys && keyCount > SDL_SCANCODE_RIGHT && !keys[SDL_SCANCODE_RIGHT]);
        const char *base = SDL_GetBasePath();
        CHECK(base && base == SDL_GetBasePath());
    }

    // Directories: nested creation, and success when it already exists.
    CHECK(SDL_CreateDirectory("/tmp/grpp-compat-test/a/b/"));
    CHECK(SDL_CreateDirectory("/tmp/grpp-compat-test/a/b"));
    CHECK(!SDL_CreateDirectory("/proc/forbidden/x"));

    const Uint64 t0 = SDL_GetTicksNS();
    SDL_Delay(20);
    const Uint64 dt = SDL_GetTicksNS() - t0;
    CHECK(dt >= 15000000ull && dt < 500000000ull);

    SDL_Quit();
    std::printf(failures ? "%d failures\n" : "all checks passed\n", failures);
    return failures != 0;
}
