# Gridrunner++ Enhanced on PortMaster

An SDL2 build for PortMaster handhelds. It renders with the device's own
OpenGL ES driver (no gl4es) and needs a GPU with OpenGL ES 3.0, such as the
Mali-G31 or Mali-G52 in most current handhelds. ES 2.0-only GPUs (Mali-400/450)
are not supported: the renderer relies on ES 3 instancing, multiple render
targets and integer shader types.

## Controls

The game reads the controller directly through SDL's GameController API,
using the mapping PortMaster supplies. gptokeyb runs only for the exit hotkey.

- Left stick or D-pad: move, or navigate menus.
- A (bottom face button): confirm; bomb during play.
- B (right face button): secondary fire in Arse on Fire; back in menus.
- X (left face button): select an unlocked alternate craft.
- Start: pause. Choose Exit in the pause menu to end a run.

The ship fires automatically. Orientation, frame cap, view and sensitivity are
in the pause menu; this build is always fullscreen, so the desktop display
options are hidden.

## Saves

Profiles, records, options and replays are stored in `gridrunnerpp/conf/`.

## Building

Run `ports/portmaster/build.sh` on an aarch64 Linux system; see the comments in
that script. It writes `dist/portmaster/gridrunnerpp.zip`. CMake options used:

- `GRPP_SDL2=ON`: build on SDL2 through the SDL3 compatibility layer in
  `src/sdl2/` (SDL2 2.24+ headers).
- `GRPP_HANDHELD=ON`: console-style display, as on Android: always borderless
  fullscreen, no window, display-mode or desktop cursor handling.

The default build (SDL3, desktop) is unchanged when these are off.

## Redistribution

The package includes the original game assets, which remain the property of
Llamasoft and their authors. The project README notes that inclusion does not
grant permission to reuse them, so check with the rights holders before
submitting this port to a public PortMaster repository.
