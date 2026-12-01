#!/bin/bash
# PortMaster launch script - Neighbours from Hell (SDL2 port of the PSP homebrew)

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

source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/neighboursfromhell"
BINARY="nfh.${DEVICE_ARCH}"

cd "$GAMEDIR" || exit 1

# Log everything (overwritten each launch). Send this file when reporting problems.
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
echo "== Neighbours from Hell == $(date)"
echo "device=$DEVICE_NAME arch=$DEVICE_ARCH cfw=$CFW_NAME"

# ---------------------------------------------------------------------------
# Sanity checks: the game data is NOT shipped with the port (it belongs to
# THQ Nordic). Tell the user what to do instead of crashing.
# ---------------------------------------------------------------------------
fail() {
  echo "ERROR: $1"
  pm_message "$1"
  sleep 6
  pm_finish
  exit 1
}

[ -x "$GAMEDIR/$BINARY" ] || chmod +x "$GAMEDIR/$BINARY" 2>/dev/null
[ -f "$GAMEDIR/$BINARY" ] || fail "Missing $BINARY - reinstall the port."

for d in assets_thq assets_my data; do
  [ -d "$GAMEDIR/$d" ] || fail "Game data missing: $d. See README (run tools/prepare_assets.py on a PC)."
done

if [ -n "$(find "$GAMEDIR/assets_thq" "$GAMEDIR/assets_my" -iname '*.at3' -print -quit 2>/dev/null)" ]; then
  fail "Music is still in PSP .at3 format. Run tools/prepare_assets.py on a PC (see README)."
fi

# ---------------------------------------------------------------------------
# Environment
# ---------------------------------------------------------------------------
export LD_LIBRARY_PATH="$GAMEDIR/libs.${DEVICE_ARCH}:$LD_LIBRARY_PATH"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"

# Display: scale 480x272 into the screen keeping aspect ratio.
#   sharp (default) | linear | integer
export NFH_SCALE="${NFH_SCALE:-sharp}"

# Face buttons. "positional": Cross=bottom button (like a PSP). If confirm/cancel feel
# reversed on your device, create the file  $GAMEDIR/swap_buttons  (empty) or set
# NFH_BUTTONS=swapped.  Create $GAMEDIR/input_debug to log every button press to log.txt.
if [ -f "$GAMEDIR/swap_buttons" ]; then export NFH_BUTTONS=swapped; fi
if [ -f "$GAMEDIR/input_debug" ]; then export NFH_INPUT_DEBUG=1; fi

# gptokeyb is only used as the "kill switch" (Select+Start exit hotkey) - the game
# reads the gamepad itself through SDL, so no mapping file (-c) is passed.
$GPTOKEYB "$BINARY" &

pm_platform_helper "$GAMEDIR/$BINARY"

./"$BINARY"

pm_finish
