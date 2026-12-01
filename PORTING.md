# Neighbours from Hell - SDL2 / R36S port: build & first-run guide

## 1. Prepare the game data (PC, once)
```
python3 tools/prepare_assets.py NFH_PSP_v0_2_2.zip out/      # needs python3 + ffmpeg(libvorbis)
```
Produces `out/assets_thq`, `out/assets_my`, `out/data` with the music converted `.at3 -> .ogg`.

## 2. Build the aarch64 binary (PC with Docker)
```
docker run --privileged --rm tonistiigi/binfmt --install arm64   # once, on x86 PCs
tools/docker_build.sh        # -> nfh.aarch64 + libs.aarch64/
tools/package_port.sh        # -> dist/neighboursfromhell.zip   (no game data inside)
```
The docker script is the one piece that could not be run where this port was developed:
if a step fails (download URL, configure flag, library check) the error message says which.

## 3. Install on the R36S
1. Unzip `dist/neighboursfromhell.zip` into the SD card's `roms/ports/` (script + folder).
2. Copy `out/assets_thq`, `out/assets_my`, `out/data` into `roms/ports/neighboursfromhell/`.
3. Refresh the Ports list and start "Neighbours From Hell".

## 4. First-run checklist (please report which line fails, with `log.txt`)
- [ ] Picture fills the 4:3 screen with black bars top/bottom, nothing stretched.
- [ ] Language select appears; D-pad moves, **A** confirms.
- [ ] Music plays on the main menu, sound effects play in the tutorial.
- [ ] Pause menu (Start): title music plays, and the level music resumes where it was.
- [ ] Select+Start (hold 1 s) quits back to the frontend.
- [ ] Frame rate looks like 60 fps (animations not fast or slow).

## 5. Troubleshooting
| Symptom | Fix |
|--|--|
| Message "Game data missing" / "still in .at3 format" | Step 1 + 3.2 |
| Black screen, `log.txt` shows renderer/window error | Send `log.txt`; try another firmware's SDL2 |
| A/B (confirm/cancel) feel reversed | create empty file `swap_buttons` in the port folder |
| Not sure which button is which | create empty file `input_debug`, press buttons, read `log.txt` |
| Text/picture looks soft | `export NFH_SCALE=integer` or `sharp` in the launch script |
| Error screen about `.ogg` | music not converted, or `libs.aarch64` SDL2_mixer lacks OGG support |
| Crackling sound | raise `AUDIO_BUFFER_SAMPLES` in `src/engine/NFHSound/NFHSound.c` to 4096 |
