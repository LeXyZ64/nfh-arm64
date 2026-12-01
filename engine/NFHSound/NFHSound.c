#include "NFHSound.h"

#include <stdio.h>
#include <stdlib.h>

#include <SDL.h>
#include <SDL_mixer.h>

#include "../../objects/scene_manager.h"

/*
 * Audio design
 *  - SFX: every sound is decoded once into a Mix_Chunk and cached. (The PSP code
 *    juggled 31 hardware channels with LRU eviction; the whole SFX set is only a few
 *    MB decoded, so no eviction is needed.)
 *  - "Music" tracks (title, jingles) are short -> decoded to a Mix_Chunk and played
 *    on a reserved mixer channel.
 *  - "House" music (the ~3 minute in-game tracks) is streamed with Mix_Music.
 *  The split matters: the pause menu plays the title track *while* the house music is
 *  paused and later resumes it at the same position - two simultaneous music
 *  streams, which a single Mix_Music cannot do.
 */

#define MUSIC_CHANNEL        0        /* reserved mixer channel for short music */
#define TOTAL_MIXER_CHANNELS 32
#define AUDIO_BUFFER_SAMPLES 2048

typedef struct {
    const char* const path;
    const float volume;
    const bool priority;   /* unused: nothing is evicted any more */
} SfxBind;

static const char* const music_bindings[] = {
    [MUSIC_DNTRNK] = "assets_my/music/dntrnk.ogg",
    [MUSIC_TITEL] = "assets_thq/music/titel.ogg",
    [MUSIC_JINGLE_LEVELSTART] = "assets_thq/music/jingle_levelstart.ogg",
    [MUSIC_INGAME1_NORMAL] = "assets_thq/music/ingame1_normal.ogg",
    [MUSIC_INGAME2_NORMAL] = "assets_thq/music/ingame2_normal.ogg",
    [MUSIC_JINGLE_SUCCESS_NORMAL] = "assets_thq/music/jingle_success_normal.ogg", 
    [MUSIC_JINGLE_FAILED] = "assets_thq/music/jingle_failed.ogg"
};

static const SfxBind sfx_bindings[] = {
    [SOUND_BUT1] = {"assets_thq/sfx/but1.wav", 1.0f, false},
    [SOUND_BUT_HOVER1] = {"assets_thq/sfx/but_hover1.wav", 1.0f, false},
    [SOUND_DOOR_CLOSE1] = {"assets_thq/sfx/door_close1.wav", 1.0f, false},
    [SOUND_DOOR_OPEN1] = {"assets_thq/sfx/door_open1.wav", 1.0f, false},
    [SOUND_ILLEGAL] = {"assets_thq/sfx/illegal.wav", 0.8f, false},
    [SOUND_LEVELSTART] = {"assets_thq/sfx/levelstart.wav", 1.0f, false},
    [SOUND_WOD_JUHU1] = {"assets_thq/sfx/wod_juhu1.wav", 1.0f, false},
    [SOUND_WOD_LAUGH1] = {"assets_thq/sfx/wod_laugh1.wav", 1.0f, false},
    [SOUND_WOD_STEP1A] = {"assets_thq/sfx/wod_step1a.wav", 1.0f, false},
    [SOUND_WOD_STEP2A] = {"assets_thq/sfx/wod_step2a.wav", 1.0f, false},
    [SOUND_OBJ_OPEN1] = {"assets_thq/sfx/obj_open1.wav", 1.0f, false},
    [SOUND_OBJ_CLOSE1] = {"assets_thq/sfx/obj_close1.wav", 1.0f, false},
    [SOUND_WOD_HA1] = {"assets_thq/sfx/wod_ha1.wav", 1.0f, false},
    [SOUND_GIVE_TAKE1] = {"assets_thq/sfx/give_take1.wav", 1.0f, false},
    [SOUND_GIVE_TAKE2] = {"assets_thq/sfx/give_take2.wav", 1.0f, false},
    [SOUND_WOD_EH1] = {"assets_thq/sfx/wod_eh1.wav", 1.0f, false},
    [SOUND_NA_USE1A] = {"assets_thq/sfx/na_use1a.wav", 1.0f, false},
    [SOUND_NA_STEP1] = {"assets_thq/sfx/na_step1.wav", 1.0f, false},
    [SOUND_NA_STEP2] = {"assets_thq/sfx/na_step2.wav", 1.0f, false},
    [SOUND_NA_SITSDOWN1] = {"assets_thq/sfx/na_sitsdown1.wav", 1.0f, false},
    [SOUND_NA_REMOTE1] = {"assets_thq/sfx/na_remote1.wav", 1.0f, false},
    [SOUND_NA_GETSUP1] = {"assets_thq/sfx/na_getsup1.wav", 1.0f, false},
    [SOUND_NA_PEEP1] = {"assets_thq/sfx/na_peep1.wav", 1.0f, false},
    [SOUND_NA_PEEP2] = {"assets_thq/sfx/na_peep2.wav", 1.0f, false},
    [SOUND_NA_PEEP3] = {"assets_thq/sfx/na_peep3.wav", 1.0f, false},
    [SOUND_NA_PEEP4] = {"assets_thq/sfx/na_peep4.wav", 1.0f, false},
    [SOUND_OBJ_SQUIEEK1] = {"assets_thq/sfx/obj_squieek1.wav", 0.7f, false},
    [SOUND_NA_WORKOUT1] = {"assets_thq/sfx/na_workout1.wav", 1.0f, false},
    [SOUND_NA_WORKOUT2] = {"assets_thq/sfx/na_workout2.wav", 1.0f, false},
    [SOUND_NA_AAA_LONG2] = {"assets_thq/sfx/na_aaa_long2.wav", 1.0f, false},
    [SOUND_OBJ_PLOP1] = {"assets_thq/sfx/obj_plop1.wav", 1.0f, false},
    [SOUND_WOD_NONO] = {"assets_thq/sfx/wod_nono.wav", 1.0f, false},
    [SOUND_WOD_LAUGH2] = {"assets_thq/sfx/wod_laugh2.wav", 1.0f, true},
    [SOUND_WOD_FEAR1] = {"assets_thq/sfx/wod_fear1.wav", 1.0f, false},
    [SOUND_INSTALL1] = {"assets_thq/sfx/install1.wav", 1.0f, true},
    [SOUND_INSTALL2] = {"assets_thq/sfx/install2.wav", 1.0f, true},
    [SOUND_USE1] = {"assets_thq/sfx/use1.wav", 1.0f, true},
    [SOUND_APPLAUSE] = {"assets_thq/sfx/applause.wav", 1.0f, false},
    [SOUND_NA_SHOUT1] = {"assets_thq/sfx/na_shout1.wav", 1.0f, true},
    [SOUND_NA_HUH1] = {"assets_thq/sfx/na_huh1.wav", 1.0f, false},
    [SOUND_NA_SUP_HUH1] = {"assets_thq/sfx/na_sup_huh1.wav", 1.0f, false},
    [SOUND_NA_RUN1] = {"assets_thq/sfx/na_run1.wav", 1.0f, false},
    [SOUND_NA_RUN2] = {"assets_thq/sfx/na_run2.wav", 1.0f, false},
    [SOUND_NA_USE1] = {"assets_thq/sfx/na_use1.wav", 1.0f, false},
    [SOUND_NA_PEEP5] = {"assets_thq/sfx/na_peep5.wav", 0.9f, false},
    [SOUND_JINGLE_JOKE] = {"assets_thq/sfx/jingle_joke.wav", 1.0f, true},
    [SOUND_NA_AAA_LONG4] = {"assets_thq/sfx/na_aaa_long4.wav", 1.0f, true},
    [SOUND_NA_BACKBREAK1] = {"assets_thq/sfx/na_backbreak1.wav", 1.0f, false},
    [SOUND_NA_AAA_WHINE1] = {"assets_thq/sfx/na_aaa_whine1.wav", 1.0f, false},
    [SOUND_NA_WHEEZE3] = {"assets_thq/sfx/na_wheeze3.wav", 1.0f, false},
    [SOUND_NA_WHEEZE4] = {"assets_thq/sfx/na_wheeze4.wav", 1.0f, false},
    [SOUND_OBJ_MICRO_BEEP1] = {"assets_thq/sfx/obj_micro_beep1.wav", 1.0f, false},
    [SOUND_BIG1] = {"assets_thq/sfx/big1.wav", 1.0f, true},
    [SOUND_BIG2] = {"assets_thq/sfx/big2.wav", 1.0f, true},
    [SOUND_BIG3] = {"assets_thq/sfx/big3.wav", 1.0f, true},
    [SOUND_NA_GRRR1] = {"assets_thq/sfx/na_grrr1.wav", 1.0f, false},
    [SOUND_NA_SUP_HUH2] = {"assets_thq/sfx/na_sup_huh2.wav", 1.0f, false},
    [SOUND_NA_FART2] = {"assets_thq/sfx/na_fart2.wav", 1.0f, false},
    [SOUND_NA_HANDS1] = {"assets_thq/sfx/na_hands1.wav", 1.0f, false},
    [SOUND_JINGLE_CAUGHT] = {"assets_thq/sfx/jingle_caught.wav", 1.0f, true},
    [SOUND_KILL_WOOSH1] = {"assets_thq/sfx/kill_woosh1.wav", 1.0f, false},
    [SOUND_NA_KILL_BLAH1] = {"assets_thq/sfx/na_kill_blah1.wav", 1.0f, false},
    [SOUND_NA_KILL_BLAH2] = {"assets_thq/sfx/na_kill_blah2.wav", 1.0f, false},
    [SOUND_NA_KILLSHOUT2] = {"assets_thq/sfx/na_killshout2.wav", 1.0f, false},
    [SOUND_OBJ_HIT1] = {"assets_thq/sfx/obj_hit1.wav", 1.0f, false},
    [SOUND_WOD_AU1] = {"assets_thq/sfx/wod_au1.wav", 1.0f, false},
    [SOUND_WOD_AU2] = {"assets_thq/sfx/wod_au2.wav", 1.0f, false},
    [SOUND_OBJ_HIT2] = {"assets_thq/sfx/obj_hit2.wav", 1.0f, false},
    [SOUND_NA_KILL_HITS1] = {"assets_thq/sfx/na_kill_hits1.wav", 1.0f, false},
    [SOUND_NA_BEATS3] = {"assets_thq/sfx/na_beats3.wav", 0.85f, false},
    [SOUND_NA_KILL_JUMPS1] = {"assets_thq/sfx/na_kill_jumps1.wav", 1.0f, false},
    [SOUND_NA_KILL_BLAH3] = {"assets_thq/sfx/na_kill_blah3.wav", 1.0f, false},
    [SOUND_NA_BEATS1] = {"assets_thq/sfx/na_beats1.wav", 1.0f, false}
};


#define SFX_COUNT   ((int)(sizeof(sfx_bindings) / sizeof(sfx_bindings[0])))
#define MUSIC_COUNT ((int)(sizeof(music_bindings) / sizeof(music_bindings[0])))

static bool audio_ok = false;
static Mix_Chunk* sfx_chunks[sizeof(sfx_bindings) / sizeof(sfx_bindings[0])];
static int        sfx_last_channel[sizeof(sfx_bindings) / sizeof(sfx_bindings[0])];
static Mix_Chunk* music_chunks[sizeof(music_bindings) / sizeof(music_bindings[0])];
static int        music_loaded = -1;        /* last short track requested */

static Mix_Music* house_music = NULL;
static int        house_music_loaded = -1;

static bool is_house_track(int m) {
    return m == MUSIC_INGAME1_NORMAL || m == MUSIC_INGAME2_NORMAL;
}

void NFHSoundInit(void) {
    if (audio_ok)
        return;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "audio: SDL audio init failed: %s (running silent)\n", SDL_GetError());
        return;
    }
    Mix_Init(MIX_INIT_OGG);
    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, AUDIO_BUFFER_SAMPLES) != 0) {
        fprintf(stderr, "audio: Mix_OpenAudio failed: %s (running silent)\n", Mix_GetError());
        return;
    }
    Mix_AllocateChannels(TOTAL_MIXER_CHANNELS);
    Mix_ReserveChannels(1);                 /* channel 0 = short music, never taken by SFX */
    for (int i = 0; i < SFX_COUNT; i++)
        sfx_last_channel[i] = -1;
    audio_ok = true;
}

void NFHSoundShutdown(void) {
    if (!audio_ok)
        return;
    Mix_HaltChannel(-1);
    Mix_HaltMusic();
    NFHSoundUnloadAll();
    for (int i = 0; i < MUSIC_COUNT; i++) {
        if (music_chunks[i]) { Mix_FreeChunk(music_chunks[i]); music_chunks[i] = NULL; }
    }
    if (house_music) { Mix_FreeMusic(house_music); house_music = NULL; }
    Mix_CloseAudio();
    Mix_Quit();
    audio_ok = false;
}

/* ------------------------------ short music ------------------------------ */

static Mix_Chunk* get_music_chunk(int m) {
    if (m < 0 || m >= MUSIC_COUNT)
        return NULL;
    if (!music_chunks[m]) {
        music_chunks[m] = Mix_LoadWAV(music_bindings[m]);      /* also decodes OGG */
        if (!music_chunks[m])
            scene_error("Ошибка загрузки\n\n\n\n%s\n\n\n\n%s", music_bindings[m], Mix_GetError());
    }
    return music_chunks[m];
}

void NFHMusicPreload(int music) {
    if (audio_ok && !is_house_track(music))
        get_music_chunk(music);
}

void NFHMusicPlay(int new_music, bool loop) {
    if (!audio_ok)
        return;
    if (music_loaded != new_music) {
        Mix_HaltChannel(MUSIC_CHANNEL);     /* switching tracks replaces whatever played */
        music_loaded = new_music;
    }
    if (!Mix_Playing(MUSIC_CHANNEL)) {
        Mix_Chunk* c = get_music_chunk(new_music);
        if (c)
            Mix_PlayChannel(MUSIC_CHANNEL, c, loop ? -1 : 0);
    }
}

void NFHMusicStop(void) {
    if (audio_ok)
        Mix_HaltChannel(MUSIC_CHANNEL);
}

/* ------------------------------ house music ------------------------------ */

void NFHHouseMusicLoad(void) {
    if (!audio_ok)
        return;
    int new_music = (rand() % 2) ? MUSIC_INGAME1_NORMAL : MUSIC_INGAME2_NORMAL;
    if (house_music_loaded != new_music || !house_music) {
        Mix_HaltMusic();
        if (house_music)
            Mix_FreeMusic(house_music);
        house_music = Mix_LoadMUS(music_bindings[new_music]);
        if (!house_music)
            scene_error("Ошибка загрузки\n\n\n\n%s\n\n\n\n%s", music_bindings[new_music], Mix_GetError());
        house_music_loaded = new_music;
    }
}

void NFHHouseMusicPlay(void) {
    if (!audio_ok || !house_music)
        return;
    Mix_HaltMusic();                         /* restart from the beginning */
    Mix_PlayMusic(house_music, -1);
}

void NFHHouseMusicPause(void) {
    if (audio_ok && Mix_PlayingMusic() && !Mix_PausedMusic())
        Mix_PauseMusic();
}

void NFHHouseMusicResume(void) {
    if (audio_ok && Mix_PausedMusic())
        Mix_ResumeMusic();
}

void NFHHouseMusicStop(void) {
    if (audio_ok)
        Mix_HaltMusic();
}

/* ---------------------------------- SFX ---------------------------------- */

static Mix_Chunk* get_sfx(int sound) {
    if (sound < 0 || sound >= SFX_COUNT || !sfx_bindings[sound].path)
        return NULL;
    if (!sfx_chunks[sound]) {
        Mix_Chunk* c = Mix_LoadWAV(sfx_bindings[sound].path);
        if (!c) {
            scene_error("Ошибка загрузки\n\n\n\n%s\n\n\n\n%s", sfx_bindings[sound].path, Mix_GetError());
            return NULL;
        }
        Mix_VolumeChunk(c, (int)(sfx_bindings[sound].volume * MIX_MAX_VOLUME));
        sfx_chunks[sound] = c;
    }
    return sfx_chunks[sound];
}

void NFHSoundPreload(int sound) {
    if (audio_ok)
        get_sfx(sound);
}

void NFHSoundPlay(int sound) {
    if (!audio_ok)
        return;
    Mix_Chunk* c = get_sfx(sound);
    if (!c)
        return;

    /* Re-triggering a sound that is still playing restarts it (PSP behaviour). */
    int prev = sfx_last_channel[sound];
    if (prev >= 0 && Mix_Playing(prev) && Mix_GetChunk(prev) == c)
        Mix_HaltChannel(prev);

    sfx_last_channel[sound] = Mix_PlayChannel(-1, c, 0);   /* -1 = first free, non-reserved */
}

void NFHSoundUnloadAll(void) {
    if (!audio_ok)
        return;
    for (int i = 0; i < SFX_COUNT; i++) {
        if (sfx_chunks[i]) {
            int ch = sfx_last_channel[i];
            if (ch >= 0 && Mix_Playing(ch) && Mix_GetChunk(ch) == sfx_chunks[i])
                Mix_HaltChannel(ch);
            Mix_FreeChunk(sfx_chunks[i]);
            sfx_chunks[i] = NULL;
        }
        sfx_last_channel[i] = -1;
    }
}
