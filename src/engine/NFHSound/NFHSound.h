#ifndef NFHSOUND_H
#define NFHSOUND_H

#include <stdbool.h>

#include "../../types/music_types.h"
#include "../../types/sfx_types.h"

/* SDL2_mixer backend. Same API as the PSP/pspaalib version, plus init/shutdown
 * (replaces AalibInit()). NFHSoundLoad(sound, channel) was PSP-channel specific
 * and is no longer public. */
void NFHSoundInit(void);
void NFHSoundShutdown(void);

void NFHMusicPlay(int new_music, bool loop);
void NFHMusicStop(void);
void NFHHouseMusicLoad(void);
void NFHHouseMusicPlay(void);
void NFHHouseMusicPause(void);
void NFHHouseMusicResume(void);
void NFHHouseMusicStop(void);
void NFHSoundPlay(int sound);
void NFHSoundPreload(int sound);
void NFHSoundUnloadAll(void);
/* Decode a short music track ahead of time so it does not hitch when first played. */
void NFHMusicPreload(int music);

#endif /* NFHSOUND_H */
