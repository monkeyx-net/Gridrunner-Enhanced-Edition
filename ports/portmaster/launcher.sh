#!/bin/bash
# PortMaster launcher for Gridrunner++ Enhanced (SDL2, native OpenGL ES 3).

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source "$controlfolder/control.txt"
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/gridrunnerpp"
CONFDIR="$GAMEDIR/conf"
BINARY="grpp_enhanced.${DEVICE_ARCH}"

mkdir -p "$CONFDIR"
cd "$GAMEDIR" || exit 1
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export LD_LIBRARY_PATH="$GAMEDIR/libs.${DEVICE_ARCH}:$LD_LIBRARY_PATH"

# The game reads the controller itself; gptokeyb only provides the exit hotkey.
$GPTOKEYB "$BINARY" &
pm_platform_helper "$GAMEDIR/$BINARY"

# Handheld build: always fullscreen. Needs an OpenGL ES 3.0 GPU; no gl4es.
./"$BINARY" --assets "$GAMEDIR/assets" --save-dir "$CONFDIR" \
  --window-size "${DISPLAY_WIDTH:-640}" "${DISPLAY_HEIGHT:-480}"

pm_finish
