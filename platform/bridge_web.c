#include "raylib.h"
#include <emscripten/emscripten.h>
#include <time.h>

int pw_is_web(void) { return 1; }

int pw_get_inner_w(void) {
    return EM_ASM_INT({ return Math.max(320, window.innerWidth | 0); });
}

int pw_get_inner_h(void) {
    return EM_ASM_INT({ return Math.max(240, window.innerHeight | 0); });
}

float pw_get_dpr(void) {
    return (float)EM_ASM_DOUBLE({
        return Math.min(Math.max(window.devicePixelRatio || 1, 1), 2);
    });
}

float pw_get_mouse_x(void) {
    return (float)EM_ASM_DOUBLE({
        return (typeof window.__pwMouseX === 'number') ? window.__pwMouseX : -1000.0;
    });
}

float pw_get_mouse_y(void) {
    return (float)EM_ASM_DOUBLE({
        return (typeof window.__pwMouseY === 'number') ? window.__pwMouseY : -1000.0;
    });
}

void pw_set_canvas_css(int w, int h) {
    EM_ASM({
        var c = document.getElementById('canvas');
        if (c) {
            c.style.width = $0 + 'px';
            c.style.height = $1 + 'px';
        }
    }, w, h);
}

EM_ASYNC_JS(void, pw_yield_frame, (void), {
    await new Promise(function(resolve) { requestAnimationFrame(resolve); });
});

unsigned long long pw_time_seed(void) {
    return (unsigned long long)time(0);
}

Sound pw_load_sound_pcm(const short *pcm, unsigned int frames, unsigned int sample_rate) {
    Wave w = {0};
    w.frameCount = frames;
    w.sampleRate = sample_rate;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = (void *)pcm;
    return LoadSoundFromWave(w);
}
