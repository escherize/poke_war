#ifndef POKE_AUDIO_H
#define POKE_AUDIO_H

#include <stdbool.h>

typedef enum {
    SFX_PLACE = 0,
    SFX_ERASE,
    SFX_CLEAR,
    SFX_UI_CLICK,
    SFX_HIT_NORMAL,
    SFX_HIT_SUPER,
    SFX_HIT_RESIST,
    SFX_HIT_IMMUNE,
    SFX_FIRE,
    SFX_WATER,
    SFX_ELECTRIC,
    SFX_ICE,
    SFX_PSYCHIC,
    SFX_EXPLOSION,
    SFX_LEVEL_UP,
    SFX_FAINT,
    SFX_BERRY,
    SFX_COUNT
} SfxId;

void audio_init(void);
void audio_shutdown(void);
void audio_set_muted(bool muted);
bool audio_is_muted(void);
void audio_play(SfxId id, float pitch_jitter);

#endif
