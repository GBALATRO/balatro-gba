/**
 * @file audio_utils.h
 *
 * @brief Utilities for using maxmod to play sound effects
 */
#ifndef AUDIO_UTILS_H
#define AUDIO_UTILS_H

#include "game_variables.h"

#include <mm_types.h>

/**
 * @def MM_MODULE_FULL_VOLUME
 * @brief The maximum volume for maxmod module volume (main theme)
 */
#define MM_MODULE_FULL_VOLUME 1024

/**
 * @def MM_SFX_FULL_VOLUME
 * @brief The maximum volume for maxmod mm_sound_effect.volume
 */
#define MM_SFX_FULL_VOLUME 255

/**
 * @def MM_PAN_CENTER
 * @brief The center pan of stereo audio for maxmod
 */
#define MM_PAN_CENTER 128

/**
 * @def MM_BASE_PITCH_RATE
 * @brief The default pitch rate for the sound effect played.
 *
 * Increasing the rate increases the pitch, while decreasing lowers the pitch.
 */
#define MM_BASE_PITCH_RATE 1024

/**
 * @def SFX_DEFAULT_VOLUME
 * @brief Default volume for sound effects
 */
#define SFX_DEFAULT_VOLUME MM_SFX_FULL_VOLUME

/**
 * @def SFX_DEFAULT_PAN
 * @brief The default stereo pan, will always be center pan.
 */
#define SFX_DEFAULT_PAN MM_PAN_CENTER

/**
 * @brief Number of channels allocated for music
 * Should be the maximum number of channels used in any music module (e.g. main_them.xm)
 */
#define GBAL_NUM_MUSIC_CHANNELS 8

/**
 * @brief Number of channels allocated for sound effects
 * In truth maxmod shares the music and SFX channels but this is the max number of simultaneous
 * sound effects we want to allow in case all music channels are being used.
 */
#define GBAL_NUM_SFX_CHANNELS 6

/**
 * @def GBAL_MM_NUM_CHANNELS
 * The total number of audio channels to allocate for maxmod
 */
#define GBAL_MM_NUM_CHANNELS (GBAL_NUM_MUSIC_CHANNELS + GBAL_NUM_SFX_CHANNELS)

void gbal_maxmod_init(void);

/**
 * @brief Play a sound effect, wrapper for mmEffectEx()
 * See https://maxmod.org/ref/functions/mm_sound_effect.html
 * and https://maxmod.org/ref/functions/mmEffectEx.html
 *
 * @param id the sound id to play, from maxmod compiled soundbank.h header
 * @param rate the pitch rate, the default value is @ref MM_BASE_PTCH_RATE
 * @param volume the volume ranging from 0 (silent) to 255 (loudest)
 */
void play_sfx(mm_word id, mm_word rate, mm_byte volume);

/**
 * @brief Play music at a low pitch and slow tempo (lose screen)
 */
void play_lose_music(void);

/**
 * @brief Play music at a normal pitch and tempo
 */
void play_regular_music(void);

void set_volume(int volume);

/**
 * @brief Get MaxMod module audio value from VOLUME_OPTION value
 * @param step VOLUME_OPTION between @ref VOLUME_OPTION_MIN and @ref VOLUME_OPTION_MAX
 */
static inline int volume_module_step_to_val(u8 step)
{
    return MM_MODULE_FULL_VOLUME * step / VOLUME_OPTION_MAX;
}

#endif
