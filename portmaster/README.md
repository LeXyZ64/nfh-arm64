## Notes

SDL2 port of the open-source PSP homebrew "Neighbours from Hell" (MIT-licensed code).
Thanks to its original authors for the game code, and to THQ Nordic / JoWooD / Mindscape
for the original game. **The game data is not included** and must come from the PSP
release `NFH_PSP_v0_2_2.zip`.

## Installing the game data

The PSP release stores its music in the PSP-only ATRAC3 format, which cannot be played here.
Convert it once on a PC (needs python3 and ffmpeg with libvorbis):

```
python3 tools/prepare_assets.py NFH_PSP_v0_2_2.zip out/
```

Copy the three folders from `out/` (`assets_thq`, `assets_my`, `data`) into
`ports/neighboursfromhell/` on the handheld.

## Controls

| Button | Action |
|--|--|
| D-Pad | Move / navigate menus |
| A (bottom face button) | Confirm / action (PSP Cross) |
| B (right face button) | Back / cancel (PSP Circle) |
| X, Y | PSP Square / Triangle |
| L1, R1 (also L2, R2) | PSP L / R |
| Left stick | Camera (where the game uses the analog nub) |
| Start | Pause |
| Select + Start (hold) | Quit |

If confirm and cancel feel swapped on your device, create an empty file named `swap_buttons`
in the port folder. Create an empty file named `input_debug` to log button presses to `log.txt`.

## Display

The game's 480x272 picture is scaled to the screen keeping its aspect ratio (black bars, no
stretching). Set `NFH_SCALE=linear` or `integer` in the launch script to change the filter.

## Compile

```
tools/docker_build.sh      # builds nfh.aarch64 + libs.aarch64 in an arm64 Ubuntu 20.04 container
tools/package_port.sh      # assembles the PortMaster zip
```
