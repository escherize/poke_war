#include "audio.h"
#include "raylib.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SAMPLE_RATE 22050

static Sound g_sfx[SFX_COUNT];
static bool g_sfx_loaded[SFX_COUNT] = {0};
static float g_last_play_time[SFX_COUNT] = {0};
static bool g_audio_ready = false;
static bool g_muted = false;

static float gba_square(float phase, float duty) {
    float f = phase - floorf(phase);
    return (f < duty) ? 1.0f : -1.0f;
}

static float gba_triangle(float phase) {
    float f = phase - floorf(phase);
    return (f < 0.5f) ? (4.0f * f - 1.0f) : (3.0f - 4.0f * f);
}

static Sound make_synth_sound(int sample_count, short *pcm) {
    Wave w = {0};
    w.frameCount = (unsigned int)sample_count;
    w.sampleRate = SAMPLE_RATE;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = pcm;
    Sound s = LoadSoundFromWave(w);
    free(pcm);
    return s;
}

static Sound synth_tone(float duration, float f0, float f1, int wave_type, float vol, float duty) {
    int n = (int)(duration * SAMPLE_RATE);
    if (n < 64) n = 64;
    short *pcm = (short *)calloc((size_t)n, sizeof(short));
    float phase = 0.0f;
    unsigned int rng = 1234567u;
    for (int i = 0; i < n; i++) {
        float t = (float)i / (float)n;
        float freq = f0 + (f1 - f0) * t;
        phase += freq / SAMPLE_RATE;
        float env = (1.0f - t);
        if (t < 0.04f) env *= (t / 0.04f);
        float sample = 0.0f;
        if (wave_type == 0) sample = gba_square(phase, duty);
        else if (wave_type == 1) sample = gba_triangle(phase);
        else if (wave_type == 2) sample = sinf(phase * 6.283185f);
        else {
            rng = rng * 1664525u + 1013904223u;
            float noise = ((float)(rng >> 16) / 32768.0f) - 1.0f;
            sample = noise * 0.7f + gba_square(phase, 0.25f) * 0.3f;
        }
        float v = sample * env * vol * 28000.0f;
        if (v > 32000.0f) v = 32000.0f;
        if (v < -32000.0f) v = -32000.0f;
        pcm[i] = (short)v;
    }
    return make_synth_sound(n, pcm);
}

static Sound synth_arpeggio(const float *notes, int count, float step_dur, float vol) {
    int step_n = (int)(step_dur * SAMPLE_RATE);
    int total = step_n * count;
    short *pcm = (short *)calloc((size_t)total, sizeof(short));
    float phase = 0.0f;
    for (int k = 0; k < count; k++) {
        float freq = notes[k];
        for (int i = 0; i < step_n; i++) {
            float t = (float)i / (float)step_n;
            phase += freq / SAMPLE_RATE;
            float env = (1.0f - t * 0.75f);
            if (t < 0.05f) env *= (t / 0.05f);
            float s = gba_square(phase, 0.25f) * 0.65f + gba_triangle(phase * 2.0f) * 0.35f;
            pcm[k * step_n + i] = (short)(s * env * vol * 24000.0f);
        }
    }
    return make_synth_sound(total, pcm);
}

void audio_init(void) {
    if (g_audio_ready) return;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        TraceLog(LOG_WARNING, "Audio device not ready; running silent.");
        return;
    }

    g_sfx[SFX_PLACE]       = synth_tone(0.065f, 340.0f, 590.0f, 1, 0.38f, 0.5f);
    g_sfx[SFX_ERASE]       = synth_tone(0.075f, 360.0f, 180.0f, 2, 0.28f, 0.5f);
    g_sfx[SFX_CLEAR]       = synth_tone(0.18f,  480.0f, 140.0f, 1, 0.36f, 0.5f);
    g_sfx[SFX_UI_CLICK]    = synth_tone(0.045f, 640.0f, 820.0f, 2, 0.25f, 0.5f);

    g_sfx[SFX_HIT_NORMAL]  = synth_tone(0.085f, 240.0f, 110.0f, 3, 0.36f, 0.5f);
    // Classic FireRed sharp super-effective crunch
    const float se_notes[3] = {523.25f, 698.46f, 1046.5f};
    g_sfx[SFX_HIT_SUPER]   = synth_arpeggio(se_notes, 3, 0.042f, 0.42f);
    g_sfx[SFX_HIT_RESIST]  = synth_tone(0.095f, 155.0f, 92.0f,  1, 0.34f, 0.5f);
    g_sfx[SFX_HIT_IMMUNE]  = synth_tone(0.070f, 760.0f, 690.0f, 2, 0.24f, 0.5f);

    g_sfx[SFX_FIRE]        = synth_tone(0.16f,  210.0f, 120.0f, 3, 0.30f, 0.25f);
    g_sfx[SFX_WATER]       = synth_tone(0.15f,  420.0f, 260.0f, 2, 0.32f, 0.5f);
    g_sfx[SFX_ELECTRIC]    = synth_tone(0.14f,  980.0f, 340.0f, 0, 0.30f, 0.15f);
    g_sfx[SFX_ICE]         = synth_tone(0.16f, 1180.0f, 720.0f, 2, 0.28f, 0.5f);
    g_sfx[SFX_PSYCHIC]     = synth_tone(0.20f,  520.0f, 880.0f, 0, 0.26f, 0.5f);
    g_sfx[SFX_EXPLOSION]   = synth_tone(0.34f,  140.0f,  42.0f, 3, 0.55f, 0.5f);

    const float lv_notes[4] = {523.25f, 659.25f, 783.99f, 1046.50f};
    g_sfx[SFX_LEVEL_UP]    = synth_arpeggio(lv_notes, 4, 0.055f, 0.34f);
    g_sfx[SFX_FAINT]       = synth_tone(0.22f,  380.0f, 110.0f, 0, 0.26f, 0.25f);

    const float br_notes[2] = {587.33f, 880.0f};
    g_sfx[SFX_BERRY]       = synth_arpeggio(br_notes, 2, 0.050f, 0.28f);

    for (int i = 0; i < SFX_COUNT; i++) {
        g_sfx_loaded[i] = true;
        SetSoundVolume(g_sfx[i], 0.55f);
    }
    g_audio_ready = true;
}

void audio_shutdown(void) {
    if (!g_audio_ready) return;
    for (int i = 0; i < SFX_COUNT; i++) {
        if (g_sfx_loaded[i]) UnloadSound(g_sfx[i]);
        g_sfx_loaded[i] = false;
    }
    CloseAudioDevice();
    g_audio_ready = false;
}

void audio_set_muted(bool muted) {
    g_muted = muted;
}

bool audio_is_muted(void) {
    return g_muted;
}

void audio_play(SfxId id, float pitch_jitter) {
    if (!g_audio_ready || g_muted || id < 0 || id >= SFX_COUNT || !g_sfx_loaded[id]) return;
    float now = (float)GetTime();
    float min_gap = (id == SFX_PLACE || id == SFX_ERASE) ? 0.032f : 0.065f;
    if (now - g_last_play_time[id] < min_gap) return;
    g_last_play_time[id] = now;

    float pitch = 1.0f;
    if (pitch_jitter > 0.0f) {
        float r = ((float)(rand() % 1000) / 500.0f) - 1.0f;
        pitch += r * pitch_jitter;
    }
    SetSoundPitch(g_sfx[id], pitch);
    PlaySound(g_sfx[id]);
}
