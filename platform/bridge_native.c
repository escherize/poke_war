#include "raylib.h"
#include <time.h>

int pw_is_web(void) { return 0; }
int pw_get_inner_w(void) { return GetScreenWidth(); }
int pw_get_inner_h(void) { return GetScreenHeight(); }
float pw_get_dpr(void) { return 1.0f; }
float pw_get_mouse_x(void) { return GetMousePosition().x; }
float pw_get_mouse_y(void) { return GetMousePosition().y; }
void pw_set_canvas_css(int w, int h) { (void)w; (void)h; }
void pw_yield_frame(void) {}
unsigned long long pw_time_seed(void) { return (unsigned long long)time(0); }

Sound pw_load_sound_pcm(const short *pcm, unsigned int frames, unsigned int sample_rate) {
    Wave w = {0};
    w.frameCount = frames;
    w.sampleRate = sample_rate;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = (void *)pcm;
    return LoadSoundFromWave(w);
}
