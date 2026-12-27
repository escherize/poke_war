#include "terrain.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static unsigned int hash2i(int x, int y) {
    unsigned int h = (unsigned int)(x * 374761393u + y * 668265263u);
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

static float hash2f(int x, int y) {
    return (float)(hash2i(x, y) & 0xFFFFu) / 65535.0f;
}

static float vnoise(float x, float y) {
    int xi = (int)floorf(x);
    int yi = (int)floorf(y);
    float xf = x - xi;
    float yf = y - yi;
    float u = xf * xf * (3.0f - 2.0f * xf);
    float v = yf * yf * (3.0f - 2.0f * yf);
    float a = hash2f(xi, yi);
    float b = hash2f(xi + 1, yi);
    float c = hash2f(xi, yi + 1);
    float d = hash2f(xi + 1, yi + 1);
    return (a + (b - a) * u) + ((c + (d - c) * u) - (a + (b - a) * u)) * v;
}

static float fbm2(float x, float y) {
    return vnoise(x, y) * 0.65f + vnoise(x * 2.13f + 17.3f, y * 2.13f - 9.1f) * 0.35f;
}

static inline void put_px(Image *img, int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= img->width || y >= img->height) return;
    if (c.a == 0) return;
    ((Color *)img->data)[y * img->width + x] = c;
}

static inline Color get_px(const Image *img, int x, int y) {
    if (x < 0 || y < 0 || x >= img->width || y >= img->height) return BLANK;
    return ((Color *)img->data)[y * img->width + x];
}

// Clean GBA cel-shaded scalloped leaf cluster (NO random 1px dot scatter!)
static void draw_cel_lobe(Image *img, float cx, float cy, float rx, float ry, Color col, int seed) {
    int x0 = (int)floorf(cx - rx - 2), x1 = (int)ceilf(cx + rx + 2);
    int y0 = (int)floorf(cy - ry - 2), y1 = (int)ceilf(cy + ry + 2);
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            float dx = (x + 0.5f - cx) / rx;
            float dy = (y + 0.5f - cy) / ry;
            float ang = atan2f(dy, dx);
            float scallop = sinf(ang * 5.0f + seed * 1.7f) * 0.08f + cosf(ang * 3.0f - seed) * 0.05f;
            if (sqrtf(dx * dx + dy * dy) <= 1.0f + scallop) {
                put_px(img, x, y, col);
            }
        }
    }
}

static void add_pixel_outline(Image *img, Color outline_col) {
    int w = img->width, h = img->height;
    unsigned char *mask = (unsigned char *)calloc((size_t)(w * h), 1);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (get_px(img, x, y).a > 200) mask[y * w + x] = 1;
        }
    }
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (mask[y * w + x]) continue;
            bool adj = false;
            for (int k = 0; k < 4; k++) {
                int nx = x + dx[k], ny = y + dy[k];
                if (nx >= 0 && ny >= 0 && nx < w && ny < h && mask[ny * w + nx]) {
                    adj = true; break;
                }
            }
            if (adj) put_px(img, x, y, outline_col);
        }
    }
    free(mask);
}

// Crisp pixel-stepped oval shadow (matches GBA pixel art, zero blurry vector gradients!)
static void draw_pixel_shadow(float cx, float cy, float rx, float ry, Color col) {
    int irx = (int)roundf(rx);
    int iry = (int)roundf(ry);
    if (irx < 4) irx = 4;
    if (iry < 2) iry = 2;
    for (int dy = -iry; dy <= iry; dy += 2) {
        float ny = (float)dy / (float)iry;
        float span = sqrtf(fmaxf(0.0f, 1.0f - ny * ny)) * (float)irx;
        int hw = ((int)roundf(span) / 2) * 2;
        if (hw <= 0) continue;
        int sx = ((int)roundf(cx) / 2) * 2 - hw;
        int sy = ((int)roundf(cy) / 2) * 2 + dy;
        DrawRectangle(sx, sy, hw * 2, 2, col);
    }
}

// ==================== UNIFIED GBA FIRERED PIXEL-ART PROPS ====================

// All 3 tree variants share ONE unified Pokemon FireRed GBA cel-shaded pixel-art style!
// Variant 0: Broad Viridian Oak
// Variant 1: Layered Kanto Conifer (clustered scalloped evergreen boughs, NOT flat horizontal stripes!)
// Variant 2: Twin-Crown Pallet Oak (rich layered leaf clusters matching Variant 0!)
// Burnt:     Charred leafless skeleton (Battle Draw aftermath!)
static Texture2D make_firered_tree(int variant, bool burnt) {
    const int w = 46, h = 56;
    Image img = GenImageColor(w, h, BLANK);
    int cx = 23;

    if (burnt) {
        Color ch_out  = {28, 24, 24, 255};
        Color ch_dark = {46, 38, 38, 255};
        Color ch_mid  = {72, 60, 58, 255};
        Color ch_ash  = {102, 88, 84, 255};
        for (int y = 18; y <= 51; y++) {
            float t = (float)(y - 18) / 33.0f;
            int hw = 2 + (int)(t * t * 3.6f);
            for (int x = cx - hw; x <= cx + hw; x++) {
                Color c = (x <= cx - hw + 1) ? ch_ash : ((x >= cx + hw - 1) ? ch_dark : ch_mid);
                put_px(&img, x, y, c);
            }
        }
        for (int k = 0; k < 12; k++) {
            put_px(&img, cx - 2 - k, 23 - k, ch_mid); put_px(&img, cx - 1 - k, 23 - k, ch_dark);
            put_px(&img, cx + 2 + k, 21 - k, ch_mid); put_px(&img, cx + 1 + k, 21 - k, ch_dark);
            if (k < 8) {
                put_px(&img, cx - 1 - k / 2, 18 - k, ch_mid);
                put_px(&img, cx + 1 + k / 2, 17 - k, ch_dark);
            }
        }
        add_pixel_outline(&img, ch_out);
        Texture2D tex = LoadTextureFromImage(img);
        SetTextureFilter(tex, TEXTURE_FILTER_POINT);
        UnloadImage(img);
        return tex;
    }

    // Unified FireRed Viridian Forest palette (harmonized across all 3 variants!)
    Color outline   = { 24,  52,  36, 255};
    Color bark_dk   = { 86,  52,  32, 255};
    Color bark_mid  = {134,  84,  48, 255};
    Color bark_hi   = {172, 118,  68, 255};

    Color leaf_cav  = (variant == 1) ? (Color){ 24,  62,  46, 255} : (Color){ 28,  68,  44, 255};
    Color leaf_deep = (variant == 1) ? (Color){ 36,  92,  58, 255} : (Color){ 40, 102,  54, 255};
    Color leaf_mid  = (variant == 1) ? (Color){ 54, 138,  72, 255} : (Color){ 64, 154,  68, 255};
    Color leaf_hi   = (variant == 1) ? (Color){ 92, 186,  86, 255} : (Color){108, 202,  82, 255};
    Color leaf_sun  = (variant == 1) ? (Color){144, 222, 108, 255} : (Color){164, 234, 106, 255};

    // Clean cel-shaded trunk (vertical bark ridges instead of random dot noise!)
    int trunk_top = (variant == 1) ? 35 : 27;
    for (int y = trunk_top; y <= 51; y++) {
        float t = (float)(y - trunk_top) / (float)(51 - trunk_top);
        int ox = (variant == 2) ? (int)(sinf(t * 2.2f) * 1.5f) : 0;
        int hw = ((variant == 1) ? 3 : 4) + (int)(t * t * 3.5f);
        for (int x = cx + ox - hw; x <= cx + ox + hw; x++) {
            Color c = bark_mid;
            if (x <= cx + ox - hw + 1) c = bark_hi;
            else if (x >= cx + ox + hw - 2) c = bark_dk;
            else if (x == cx + ox && y > trunk_top + 6) c = bark_dk; // Clean vertical bark groove
            if (y <= trunk_top + 5) c = bark_dk;                     // Canopy cast shadow
            put_px(&img, x, y, c);
        }
    }
    // Root flare + base emerald grass sprigs
    put_px(&img, cx - 8, 51, bark_mid); put_px(&img, cx + 8, 51, bark_dk);

    typedef struct { float x, y, rx, ry; int s; } Lobe;

    if (variant == 1) {
        // Unified Cel-Shaded Kanto Cypress/Spruce (rich clustered evergreen boughs!)
        const Lobe boughs[10] = {
            // Lower wide bough cluster
            {13.5f, 34.0f, 8.2f, 5.2f, 1}, {32.5f, 34.0f, 8.2f, 5.2f, 2}, {23.0f, 35.0f, 9.6f, 5.2f, 3},
            // Mid bough cluster
            {15.5f, 25.0f, 7.6f, 5.4f, 4}, {30.5f, 25.5f, 7.4f, 5.2f, 5}, {23.0f, 25.5f, 8.8f, 5.6f, 6},
            // Upper bough cluster
            {18.0f, 16.5f, 6.4f, 5.0f, 7}, {28.0f, 17.0f, 6.2f, 4.8f, 8}, {23.0f, 15.5f, 7.2f, 5.4f, 9},
            // Spire crown
            {23.0f,  8.5f, 5.2f, 5.0f, 10}
        };
        for (int i = 0; i < 10; i++)
            draw_cel_lobe(&img, boughs[i].x, boughs[i].y + 1.2f, boughs[i].rx, boughs[i].ry, leaf_cav, boughs[i].s);
        for (int i = 0; i < 10; i++)
            draw_cel_lobe(&img, boughs[i].x - 0.5f, boughs[i].y, boughs[i].rx * 0.90f, boughs[i].ry * 0.85f, leaf_deep, boughs[i].s);
        for (int i = 0; i < 10; i++)
            draw_cel_lobe(&img, boughs[i].x - 1.2f, boughs[i].y - 1.0f, boughs[i].rx * 0.72f, boughs[i].ry * 0.68f, leaf_mid, boughs[i].s);
        for (int i = 3; i < 10; i++)
            draw_cel_lobe(&img, boughs[i].x - 1.8f, boughs[i].y - 1.7f, boughs[i].rx * 0.46f, boughs[i].ry * 0.42f, leaf_hi, boughs[i].s);
        for (int i = 6; i < 10; i++)
            draw_cel_lobe(&img, boughs[i].x - 2.0f, boughs[i].y - 2.2f, boughs[i].rx * 0.25f, boughs[i].ry * 0.22f, leaf_sun, boughs[i].s);
    } else if (variant == 2) {
        // Unified Twin-Crown Pallet Oak (rich GBA clustered canopy lobes!)
        const Lobe lobes[10] = {
            {13.0f, 27.0f, 8.8f, 6.0f, 11}, {31.5f, 25.0f, 9.2f, 6.2f, 12}, {22.5f, 28.0f, 9.0f, 5.8f, 13},
            {12.5f, 20.5f, 8.2f, 6.2f, 14}, {31.0f, 18.0f, 8.8f, 6.6f, 15}, {21.5f, 20.0f, 8.2f, 6.4f, 16},
            {14.0f, 14.5f, 6.2f, 4.8f, 17}, {28.5f, 11.5f, 7.2f, 5.4f, 18}, {34.0f, 14.0f, 5.4f, 4.4f, 19},
            {24.5f,  9.0f, 5.6f, 4.4f, 20}
        };
        for (int i = 0; i < 10; i++)
            draw_cel_lobe(&img, lobes[i].x, lobes[i].y + 1.2f, lobes[i].rx, lobes[i].ry, leaf_cav, lobes[i].s);
        for (int i = 0; i < 10; i++)
            draw_cel_lobe(&img, lobes[i].x - 0.5f, lobes[i].y, lobes[i].rx * 0.90f, lobes[i].ry * 0.86f, leaf_deep, lobes[i].s);
        for (int i = 0; i < 10; i++)
            draw_cel_lobe(&img, lobes[i].x - 1.1f, lobes[i].y - 1.0f, lobes[i].rx * 0.74f, lobes[i].ry * 0.70f, leaf_mid, lobes[i].s);
        for (int i = 3; i < 10; i++)
            draw_cel_lobe(&img, lobes[i].x - 1.7f, lobes[i].y - 1.8f, lobes[i].rx * 0.50f, lobes[i].ry * 0.44f, leaf_hi, lobes[i].s);
        for (int i = 6; i < 10; i++)
            draw_cel_lobe(&img, lobes[i].x - 2.0f, lobes[i].y - 2.3f, lobes[i].rx * 0.28f, lobes[i].ry * 0.24f, leaf_sun, lobes[i].s);
    } else {
        // Unified Classic Broad Viridian Oak (clean GBA clustered canopy, zero dot scatter!)
        const Lobe lobes[10] = {
            {12.5f, 29.0f, 9.0f, 6.2f, 21}, {33.5f, 29.0f, 9.0f, 6.2f, 22}, {23.0f, 30.5f, 10.6f, 6.0f, 23},
            {11.5f, 21.5f, 8.8f, 6.8f, 24}, {34.0f, 22.0f, 8.6f, 6.6f, 25}, {23.0f, 21.5f, 10.8f, 7.6f, 26},
            {16.5f, 13.5f, 8.0f, 6.0f, 27}, {29.0f, 14.0f, 7.8f, 5.8f, 28}, {22.5f,  9.5f,  7.4f, 5.4f, 29},
            {19.5f, 17.0f, 6.4f, 4.8f, 30}
        };
        for (int i = 0; i < 10; i++)
            draw_cel_lobe(&img, lobes[i].x, lobes[i].y + 1.2f, lobes[i].rx, lobes[i].ry, leaf_cav, lobes[i].s);
        for (int i = 0; i < 10; i++)
            draw_cel_lobe(&img, lobes[i].x - 0.5f, lobes[i].y, lobes[i].rx * 0.90f, lobes[i].ry * 0.86f, leaf_deep, lobes[i].s);
        for (int i = 0; i < 10; i++)
            draw_cel_lobe(&img, lobes[i].x - 1.1f, lobes[i].y - 1.0f, lobes[i].rx * 0.74f, lobes[i].ry * 0.70f, leaf_mid, lobes[i].s);
        for (int i = 3; i < 10; i++)
            draw_cel_lobe(&img, lobes[i].x - 1.7f, lobes[i].y - 1.8f, lobes[i].rx * 0.50f, lobes[i].ry * 0.44f, leaf_hi, lobes[i].s);
        for (int i = 6; i < 10; i++)
            draw_cel_lobe(&img, lobes[i].x - 2.0f, lobes[i].y - 2.3f, lobes[i].rx * 0.28f, lobes[i].ry * 0.24f, leaf_sun, lobes[i].s);
    }

    // Crisp emerald root grass sprigs
    put_px(&img, cx - 7, 51, leaf_mid); put_px(&img, cx - 8, 50, leaf_hi);
    put_px(&img, cx + 6, 51, leaf_deep); put_px(&img, cx + 7, 50, leaf_mid);

    add_pixel_outline(&img, outline);

    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    UnloadImage(img);
    return tex;
}

// 3 Truly Distinct Chiseled Kanto Rock Tunnel Boulders (NO copy-paste clones!)
// Variant 0: Broad flat-topped granite crag with moss
// Variant 1: Tall jagged leaning spire rock (no moss, sharp vertical fracture)
// Variant 2: Split twin-boulder outcrop (main rock + nested side stone)
static Texture2D make_firered_rock(int variant) {
    const int w = 34, h = 30;
    Image img = GenImageColor(w, h, BLANK);

    Color outline = { 44,  42,  50, 255};
    Color rk_deep = { 82,  80,  90, 255};
    Color rk_dark = {114, 112, 120, 255};
    Color rk_mid  = {156, 152, 154, 255};
    Color rk_hi   = {198, 194, 188, 255};
    Color rk_spec = {228, 224, 214, 255};
    Color moss_hi = {104, 184,  80, 255};
    Color moss_dk = { 56, 124,  60, 255};

    for (int y = 3; y <= 26; y++) {
        for (int x = 2; x <= 31; x++) {
            bool inside = false;
            float shade = 0.0f;
            if (variant == 0) {
                // Broad blocky Kanto ledge boulder
                float fx = (x - 16.5f) / 12.2f;
                float fy = (y - 17.5f) / 8.8f;
                if (y > 24) fy *= 1.5f;
                float d = hypotf(fx, fy) * 0.62f + (fabsf(fx) * 0.78f + fabsf(fy) * 0.72f) * 0.45f;
                if (d < 0.98f && y >= 8) {
                    inside = true;
                    shade = fx * 0.7f + fy * 0.6f;
                }
            } else if (variant == 1) {
                // Tall angular leaning spire crag
                float fx = (x - 16.5f + (y - 16.0f) * 0.14f) / 10.2f;
                float fy = (y - 16.0f) / 11.2f;
                if (y > 24) fy *= 1.6f;
                float d = fabsf(fx) * 0.88f + fabsf(fy) * 0.68f + hypotf(fx, fy) * 0.25f;
                if (d < 1.02f && y >= 5) {
                    inside = true;
                    shade = fx * 0.85f + fy * 0.45f;
                }
            } else {
                // Twin-boulder outcrop (left big rock + right smaller nestled boulder)
                float fx1 = (x - 13.0f) / 9.2f, fy1 = (y - 17.0f) / 9.2f;
                float fx2 = (x - 23.5f) / 6.8f, fy2 = (y - 20.5f) / 6.2f;
                float d1 = hypotf(fx1, fy1) * 0.65f + (fabsf(fx1) + fabsf(fy1)) * 0.35f;
                float d2 = hypotf(fx2, fy2) * 0.65f + (fabsf(fx2) + fabsf(fy2)) * 0.35f;
                if ((d1 < 0.96f || d2 < 0.96f) && y <= 25) {
                    inside = true;
                    shade = (d1 < d2) ? (fx1 * 0.7f + fy1 * 0.55f) : (fx2 * 0.75f + fy2 * 0.55f + 0.12f);
                }
            }
            if (!inside) continue;

            Color c = rk_mid;
            if (y >= 24 || shade > 0.46f)       c = rk_deep;
            else if (shade > 0.14f)             c = rk_dark;
            else if (shade < -0.34f && y < 16)  c = rk_spec;
            else if (shade < -0.06f)            c = rk_hi;
            put_px(&img, x, y, c);
        }
    }

    // Distinct fracture lines per variant
    if (variant == 0) {
        for (int i = 0; i < 8; i++) { put_px(&img, 14 + i / 2, 11 + i, rk_deep); put_px(&img, 13 + i / 2, 11 + i, rk_hi); }
        put_px(&img, 20, 10, moss_hi); put_px(&img, 21, 10, moss_hi); put_px(&img, 22, 10, moss_dk);
        put_px(&img, 20, 11, moss_dk); put_px(&img, 21, 11, moss_dk);
    } else if (variant == 1) {
        for (int i = 0; i < 10; i++) { put_px(&img, 17 - i / 3, 9 + i, rk_deep); put_px(&img, 16 - i / 3, 9 + i, rk_hi); }
        for (int i = 0; i < 5; i++) put_px(&img, 17 + i, 17 + i / 2, rk_deep);
    } else {
        for (int i = 0; i < 7; i++) put_px(&img, 19, 16 + i, rk_deep);
        put_px(&img, 9, 12, moss_hi); put_px(&img, 10, 12, moss_hi); put_px(&img, 10, 13, moss_dk);
    }

    add_pixel_outline(&img, outline);

    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    UnloadImage(img);
    return tex;
}

// Vivid FireRed Oran & Sitrus Berry Bush (32x28 pixel art)
static Texture2D make_berry_bush(int berry_kind, bool has_berries) {
    const int w = 32, h = 28;
    Image img = GenImageColor(w, h, BLANK);

    Color outline  = { 24,  54,  36, 255};
    Color bush_cav = { 34,  84,  48, 255};
    Color bush_mid = { 58, 148,  66, 255};
    Color bush_hi  = {104, 198,  84, 255};
    Color bush_sun = {154, 228, 108, 255};

    draw_cel_lobe(&img, 16.0f, 18.0f, 11.4f, 7.2f, bush_cav, 41);
    draw_cel_lobe(&img, 10.0f, 14.5f,  7.0f, 5.8f, bush_mid, 42);
    draw_cel_lobe(&img, 21.5f, 14.8f,  7.0f, 5.6f, bush_mid, 43);
    draw_cel_lobe(&img, 16.0f, 11.2f,  7.8f, 5.8f, bush_mid, 44);
    draw_cel_lobe(&img, 14.2f,  9.6f,  5.2f, 3.6f, bush_hi,  45);
    draw_cel_lobe(&img,  9.0f, 12.6f,  3.6f, 2.6f, bush_hi,  46);
    draw_cel_lobe(&img, 13.0f,  8.2f,  2.5f, 1.6f, bush_sun, 47);

    add_pixel_outline(&img, outline);

    if (has_berries) {
        Color b_out  = (berry_kind == 0) ? (Color){ 20,  52, 138, 255} : (Color){148,  84,  12, 255};
        Color b_dark = (berry_kind == 0) ? (Color){ 40, 108, 226, 255} : (Color){226, 156,  20, 255};
        Color b_mid  = (berry_kind == 0) ? (Color){ 72, 168, 255, 255} : (Color){255, 216,  44, 255};
        Color b_hi   = (berry_kind == 0) ? (Color){218, 246, 255, 255} : (Color){255, 252, 198, 255};

        const int pos[4][2] = {{8, 13}, {16, 9}, {20, 15}, {12, 17}};
        for (int i = 0; i < 4; i++) {
            int bx = pos[i][0], by = pos[i][1];
            put_px(&img, bx,     by + 3, b_out);
            put_px(&img, bx + 1, by + 3, b_out);
            put_px(&img, bx + 2, by + 3, b_out);
            put_px(&img, bx + 3, by + 1, b_out);
            put_px(&img, bx + 3, by + 2, b_out);
            for (int dy = 0; dy < 3; dy++) {
                for (int dx = 0; dx < 3; dx++) {
                    Color c = (dx == 2 || dy == 2) ? b_dark : b_mid;
                    if (dx == 0 && dy == 0) c = b_hi;
                    put_px(&img, bx + dx, by + dy, c);
                }
            }
        }
    }

    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    UnloadImage(img);
    return tex;
}

// 3 Truly Distinct Viridian Tall-Grass Clusters (NO flat horizontal barcode bars!)
static Texture2D make_grass_tuft_tex(int variant) {
    const int w = 22, h = 18;
    Image img = GenImageColor(w, h, BLANK);

    Color base_sh = { 34,  96,  44, 255};
    Color mid_g   = { 60, 154,  62, 255};
    Color hi_g    = {112, 206,  80, 255};
    Color tip_g   = {170, 236, 108, 255};
    Color flower  = (variant == 2) ? (Color){255, 224, 96, 255} : (Color){255, 148, 178, 255};

    typedef struct { int bx, by, bh, lean; } Blade;
    const Blade b0[5] = {{5,15,7,-3},{8,16,10,-1},{11,15,11,0},{14,16,9,2},{17,14,6,3}};
    const Blade b1[4] = {{6,15,9,-2},{10,16,12,0},{13,15,10,1},{16,14,7,3}};
    const Blade b2[6] = {{4,14,6,-2},{7,16,9,-1},{10,15,11,0},{13,16,10,1},{16,15,8,2},{18,14,5,3}};

    const Blade *arr = (variant == 0) ? b0 : (variant == 1 ? b1 : b2);
    int cnt = (variant == 0) ? 5 : (variant == 1 ? 4 : 6);

    for (int b = 0; b < cnt; b++) {
        for (int k = 0; k < arr[b].bh; k++) {
            float t = (float)k / (float)arr[b].bh;
            int px = arr[b].bx + (int)roundf(arr[b].lean * t * t);
            int py = arr[b].by - k;
            Color c = (k == 0) ? base_sh : (k < arr[b].bh - 3 ? mid_g : (k < arr[b].bh - 1 ? hi_g : tip_g));
            put_px(&img, px, py, c);
            if (k > 0 && k < arr[b].bh - 2) put_px(&img, px + 1, py, mid_g);
        }
    }
    // Tiny Kanto meadow wildflower bud on variant 2!
    if (variant == 2) {
        put_px(&img, 14, 7, flower);
        put_px(&img, 15, 7, flower);
        put_px(&img, 14, 6, WHITE);
    }

    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    UnloadImage(img);
    return tex;
}

// FireRed Overworld Voltorb / Item Pokeball Trap (20x20 pixel art)
static Texture2D make_trap_tex(void) {
    const int w = 20, h = 20;
    Image img = GenImageColor(w, h, BLANK);

    Color outline = { 34,  32,  38, 255};
    Color red_dk  = {194,  40,  40, 255};
    Color red_hi  = {242,  68,  58, 255};
    Color red_sp  = {255, 174, 158, 255};
    Color wht_hi  = {248, 248, 252, 255};
    Color wht_dk  = {192, 198, 212, 255};
    Color band    = { 42,  40,  48, 255};

    float cx = 10.0f, cy = 10.5f, r = 6.8f;
    for (int y = 2; y < 19; y++) {
        for (int x = 2; x < 19; x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy;
            float d = sqrtf(dx * dx + dy * dy);
            if (d > r) continue;
            Color col;
            if (y == 10) col = band;
            else if (y < 10) {
                col = (dx > 1.8f || d > r - 1.3f) ? red_dk : red_hi;
                if (dx < -1.0f && dy < -1.2f && d < r - 1.5f) col = red_sp;
            } else {
                col = (dx > 1.5f || dy > 3.2f) ? wht_dk : wht_hi;
            }
            put_px(&img, x, y, col);
        }
    }
    for (int y = 9; y <= 11; y++)
        for (int x = 9; x <= 11; x++)
            put_px(&img, x, y, band);
    put_px(&img, 10, 10, wht_hi);
    add_pixel_outline(&img, outline);

    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    UnloadImage(img);
    return tex;
}

// Unmistakable Battle Draw-style Pixel-Art Dock Icons for Water, Ice, and Lava!
// Water = vivid sapphire droplet | Ice = isometric 3D glacial cube | Lava = volcanic magma crater!
static Texture2D make_surface_icon(SurfaceType st) {
    const int sz = 28;
    Image img = GenImageColor(sz, sz, BLANK);

    if (st == SURF_WATER) {
        // Classic crisp pixel-art sapphire water droplet!
        Color out = { 28,  72, 134, 255};
        Color dk  = { 40, 118, 206, 255};
        Color mid = { 64, 162, 244, 255};
        Color hi  = {142, 216, 255, 255};
        Color sp  = {238, 250, 255, 255};
        for (int y = 3; y <= 24; y++) {
            float t = (float)(y - 3) / 21.0f;
            float hw = (t < 0.62f) ? (t / 0.62f) * 8.2f : sqrtf(fmaxf(0.0f, 1.0f - powf((t - 0.62f) / 0.38f, 2.0f))) * 8.2f;
            for (int x = 4; x <= 23; x++) {
                float dx = x - 14.0f;
                if (fabsf(dx) > hw) continue;
                Color c = mid;
                if (dx > hw * 0.45f || t > 0.85f) c = dk;
                else if (dx < -hw * 0.25f && t > 0.35f && t < 0.78f) c = hi;
                put_px(&img, x, y, c);
            }
        }
        put_px(&img, 10, 14, sp); put_px(&img, 11, 14, sp);
        put_px(&img, 10, 15, sp); put_px(&img, 10, 16, hi);
        add_pixel_outline(&img, out);
    } else if (st == SURF_ICE) {
        // Crisp isometric 3D glacial ice cube!
        Color out  = { 58, 114, 162, 255};
        Color top  = {224, 248, 255, 255};
        Color left = {166, 224, 252, 255};
        Color rgt  = {118, 192, 236, 255};
        Color hi   = {248, 254, 255, 255};
        // Top diamond face (y=4..12)
        for (int y = 4; y <= 12; y++) {
            int dy = abs(y - 8);
            int hw = (4 - dy) * 2 + 1;
            for (int x = 14 - hw; x <= 14 + hw; x++) put_px(&img, x, y, top);
        }
        // Left & right side faces (y=9..22)
        for (int i = 0; i <= 9; i++) {
            int xl = 5 + i;
            int xr = 23 - i;
            int y_top = 8 + (i + 1) / 2;
            for (int y = y_top; y <= y_top + 10; y++) {
                put_px(&img, xl, y, (y == y_top || xl <= 7) ? hi : left);
                put_px(&img, xr, y, rgt);
            }
        }
        // Specular diagonal gleam on front-left face
        put_px(&img, 8, 14, hi); put_px(&img, 9, 13, hi); put_px(&img, 10, 15, hi);
        // Inner isometric ridge line
        for (int y = 13; y <= 22; y++) put_px(&img, 14, y, (Color){92, 162, 212, 255});
        add_pixel_outline(&img, out);
    } else if (st == SURF_LAVA) {
        // Volcanic smoking magma crater!
        Color out = { 34,  24,  28, 255};
        Color r_d = { 66,  42,  42, 255};
        Color r_m = {104,  62,  54, 255};
        Color l_r = {216,  56,  18, 255};
        Color l_o = {248, 128,  26, 255};
        Color l_y = {255, 218,  72, 255};
        // Crater body
        for (int y = 9; y <= 23; y++) {
            float t = (float)(y - 9) / 14.0f;
            int hw = (int)(7.0f + t * 4.5f);
            for (int x = 14 - hw; x <= 14 + hw; x++) {
                Color c = (x > 16 || y > 20) ? r_d : r_m;
                put_px(&img, x, y, c);
            }
        }
        // Glowing lava caldera inside top
        for (int y = 9; y <= 15; y++) {
            for (int x = 8; x <= 20; x++) {
                float dx = (x - 14.0f) / 6.2f, dy = (y - 12.0f) / 3.0f;
                float d = dx * dx + dy * dy;
                if (d > 1.0f) continue;
                put_px(&img, x, y, (d < 0.28f) ? l_y : (d < 0.62f ? l_o : l_r));
            }
        }
        // Lava drip spilling down front lip!
        put_px(&img, 13, 16, l_o); put_px(&img, 14, 16, l_y); put_px(&img, 14, 17, l_o);
        put_px(&img, 14, 18, l_r); put_px(&img, 15, 16, l_r);
        add_pixel_outline(&img, out);
    }

    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    UnloadImage(img);
    return tex;
}

// ==================== HARD-EDGED GBA PIXEL-ART SURFACE BAKER ====================

static inline SurfaceType sample_surf(const TerrainWorld *tw, int x, int y) {
    if (x < 0 || y < 0 || x >= tw->surf_w || y >= tw->surf_h) return SURF_NONE;
    return (SurfaceType)tw->surface[y][x];
}

static int dist_to_edge(const TerrainWorld *tw, int x, int y, SurfaceType s, int max_r) {
    for (int r = 1; r <= max_r; r++) {
        if (sample_surf(tw, x - r, y) != s || sample_surf(tw, x + r, y) != s ||
            sample_surf(tw, x, y - r) != s || sample_surf(tw, x, y + r) != s) {
            return r;
        }
        if (r >= 2) {
            int d = (r * 7) / 10;
            if (d < 1) d = 1;
            if (sample_surf(tw, x - d, y - d) != s || sample_surf(tw, x + d, y - d) != s ||
                sample_surf(tw, x - d, y + d) != s || sample_surf(tw, x + d, y + d) != s) {
                return r;
            }
        }
    }
    return max_r + 1;
}

static void mark_dirty(TerrainWorld *tw, int x0, int y0, int x1, int y1) {
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= tw->surf_w) x1 = tw->surf_w - 1;
    if (y1 >= tw->surf_h) y1 = tw->surf_h - 1;
    if (!tw->surf_dirty) {
        tw->surf_dirty = true;
        tw->dirty_x0 = x0; tw->dirty_y0 = y0;
        tw->dirty_x1 = x1; tw->dirty_y1 = y1;
    } else {
        if (x0 < tw->dirty_x0) tw->dirty_x0 = x0;
        if (y0 < tw->dirty_y0) tw->dirty_y0 = y0;
        if (x1 > tw->dirty_x1) tw->dirty_x1 = x1;
        if (y1 > tw->dirty_y1) tw->dirty_y1 = y1;
    }
}

// Re-bake only dirty bounding box into 3 crisp, HARD-EDGED GBA pixel-art frames!
// ZERO blurry alpha halos, ZERO zebra stripes, ZERO pizza-crust lava!
static void rebuild_dirty_surface(TerrainWorld *tw) {
    if (!tw->surf_dirty) return;
    int x0 = tw->dirty_x0 - 8; if (x0 < 0) x0 = 0;
    int y0 = tw->dirty_y0 - 8; if (y0 < 0) y0 = 0;
    int x1 = tw->dirty_x1 + 8; if (x1 >= tw->surf_w) x1 = tw->surf_w - 1;
    int y1 = tw->dirty_y1 + 8; if (y1 >= tw->surf_h) y1 = tw->surf_h - 1;

    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            SurfaceType s = (SurfaceType)tw->surface[y][x];
            int idx = y * SURF_W + x;

            if (s == SURF_NONE) {
                // Hard crisp 1px outer pixel borders only — ZERO fuzzy alpha halos!
                bool adj_water = (sample_surf(tw, x-1, y) == SURF_WATER || sample_surf(tw, x+1, y) == SURF_WATER ||
                                  sample_surf(tw, x, y-1) == SURF_WATER || sample_surf(tw, x, y+1) == SURF_WATER);
                bool adj_lava  = (sample_surf(tw, x-1, y) == SURF_LAVA  || sample_surf(tw, x+1, y) == SURF_LAVA  ||
                                  sample_surf(tw, x, y-1) == SURF_LAVA  || sample_surf(tw, x, y+1) == SURF_LAVA);
                // Seafoam Ice 3px vertical icy-blue shelf along bottom edge!
                bool ice_shelf1 = (sample_surf(tw, x, y-1) == SURF_ICE);
                bool ice_shelf2 = (sample_surf(tw, x, y-2) == SURF_ICE);
                bool ice_shelf3 = (sample_surf(tw, x, y-3) == SURF_ICE);

                Color c = BLANK;
                if (adj_lava) {
                    c = (Color){34, 24, 28, 255}; // Razor-sharp dark basalt outline (NO gray blur!)
                } else if (ice_shelf1) {
                    c = (Color){122, 186, 228, 255};
                } else if (ice_shelf2) {
                    c = (Color){96, 158, 206, 255};
                } else if (ice_shelf3) {
                    c = (Color){66, 118, 168, 255}; // Crisp bottom edge of elevated ice sheet!
                } else if (adj_water) {
                    // Crisp FireRed sandy shore lip (100% opaque, clean GBA pixel edge!)
                    c = ((x + y) & 1) ? (Color){194, 182, 144, 255} : (Color){210, 198, 158, 255};
                }
                tw->surf_pixels[0][idx] = c;
                tw->surf_pixels[1][idx] = c;
                tw->surf_pixels[2][idx] = c;
                continue;
            }

            if (s == SURF_WATER) {
                int ed = dist_to_edge(tw, x, y, SURF_WATER, 7);
                int north_d = 99;
                for (int ny = 1; ny <= 5; ny++) {
                    if (sample_surf(tw, x, y - ny) != SURF_WATER) { north_d = ny; break; }
                }
                float depth_n = fbm2(x * 0.05f, y * 0.05f);

                for (int f = 0; f < 3; f++) {
                    Color col;
                    if (north_d == 1) {
                        col = (Color){ 68, 102, 114, 255}; // Recessed FireRed shore overhang lip
                    } else if (north_d == 2 || (north_d == 3 && ((x + f) % 3 != 0))) {
                        col = (Color){ 32,  96, 168, 255}; // Deep north water shadow
                    } else if (ed == 1) {
                        col = (Color){ 44, 122, 194, 255};
                    } else if (ed == 2) {
                        // Crisp lapping pixel shoreline foam
                        float fw = sinf((x * 0.36f + y * 0.24f) + f * 2.094f);
                        col = (fw > 0.12f && north_d > 3) ? (Color){218, 246, 255, 255}
                                                          : (Color){ 88, 188, 248, 255};
                    } else if (ed <= 4) {
                        // FireRed bright shallow turquoise perimeter shelf
                        col = (Color){ 72, 172, 242, 255};
                    } else {
                        // Deeper rich Cerulean cobalt center with calm GBA wave-crest arcs!
                        col = (ed >= 7 && depth_n < 0.58f) ? (Color){ 44, 128, 210, 255}
                                                           : (Color){ 56, 148, 228, 255};
                        // Crisp 3-4px animated GBA wave-crest highlights
                        int gx_c = (x + f * 3) % 14;
                        int gy_c = (y + ((x / 14) * 5)) % 11;
                        if (gy_c == 3 && gx_c >= 3 && gx_c <= 6) {
                            col = (gx_c == 4 || gx_c == 5) ? (Color){166, 228, 255, 255} : (Color){116, 198, 248, 255};
                        } else if (gy_c == 8 && gx_c >= 9 && gx_c <= 11) {
                            col = (gx_c == 10) ? (Color){214, 244, 255, 255} : (Color){132, 208, 252, 255};
                        }
                    }
                    tw->surf_pixels[f][idx] = col;
                }
            } else if (s == SURF_ICE) {
                int ed = dist_to_edge(tw, x, y, SURF_ICE, 5);
                float n = fbm2(x * 0.06f + 5.0f, y * 0.06f + 2.0f);
                // Organic sparse specular crystal glints (KILL the repetitive 45-degree zebra stripes!)
                float sheen_coord = (x + y * 1.15f) * 0.045f + n * 0.9f;
                float sheen = sinf(sheen_coord * 6.283f);
                float crack = fabsf(vnoise(x * 0.14f + 21.0f, y * 0.14f - 9.0f) - 0.5f);

                Color col;
                if (ed == 1) {
                    col = (Color){ 88, 148, 198, 255}; // Crisp dark arctic pixel rim
                } else if (ed == 2) {
                    col = (Color){236, 252, 255, 255}; // Crisp frosted snow bevel
                } else {
                    col = (n > 0.54f) ? (Color){184, 232, 252, 255} : (Color){166, 222, 248, 255};
                    // Only 2-3 broad organic sunlit specular sheen bands across the whole sheet!
                    if (sheen > 0.88f && (x + y) % 52 < 18) {
                        col = (Color){238, 252, 255, 255};
                    } else if (sheen > 0.72f && (x + y) % 52 < 14) {
                        col = (Color){212, 244, 255, 255};
                    } else if (crack < 0.015f && ed >= 3) {
                        col = (Color){116, 178, 222, 255}; // Delicate ice crack vein
                    }
                }
                tw->surf_pixels[0][idx] = col;
                tw->surf_pixels[1][idx] = col;
                tw->surf_pixels[2][idx] = col;
            } else if (s == SURF_LAVA) {
                int ed = dist_to_edge(tw, x, y, SURF_LAVA, 6);
                // INVERTED VALUE RATIO: dark cooling basalt rock plates + glowing molten veins!
                float wx = x * 0.07f;
                float wy = y * 0.07f;
                float warp_x = fbm2(wx + 3.1f, wy + 7.4f) * 2.5f;
                float warp_y = fbm2(wx - 5.2f, wy + 2.8f) * 2.5f;

                for (int f = 0; f < 3; f++) {
                    Color col;
                    if (ed == 1) {
                        col = (Color){ 48,  32,  34, 255}; // Crisp charred basalt rock crust rim
                    } else if (ed == 2) {
                        col = ((x + y) & 1) ? (Color){74, 38, 34, 255} : (Color){116, 40, 24, 255};
                    } else {
                        float phase = f * 0.36f;
                        float flow = fbm2(wx + warp_x + phase, wy + warp_y - phase * 0.5f);
                        float vein = 1.0f - fabsf(flow - 0.50f) * 3.1f; // Focused fiery magma veins!
                        if (vein > 0.86f)       col = (Color){255, 232, 118, 255}; // Thin incandescent core
                        else if (vein > 0.62f)  col = (Color){250, 152,  32, 255}; // Glowing orange magma vein
                        else if (vein > 0.32f)  col = (Color){216,  66,  20, 255}; // Deep molten crimson
                        else if (flow > 0.30f)  col = (Color){138,  34,  22, 255}; // Cooling magma crust
                        else                    col = (Color){ 64,  34,  34, 255}; // Dark volcanic basalt plate!
                    }
                    tw->surf_pixels[f][idx] = col;
                }
            } else if (s == SURF_GRASS) {
                int ed = dist_to_edge(tw, x, y, SURF_GRASS, 5);
                float n = fbm2(x * 0.08f + 11.0f, y * 0.08f - 4.0f);
                // Crisp hard-edged GBA sunlit Viridian meadow patch (ZERO fuzzy alpha blur!)
                Color col;
                if (ed == 1) {
                    col = (Color){ 96, 156,  72, 255}; // Crisp leafy perimeter outline!
                } else if (ed == 2) {
                    col = (Color){154, 212, 108, 255}; // Bright sunlit meadow edge
                } else {
                    col = (n > 0.58f) ? (Color){146, 206, 102, 255}
                        : (n > 0.34f ? (Color){126, 190,  90, 255} : (Color){108, 172,  80, 255});
                    if ((hash2i(x, y) % 37) == 0) col = (Color){182, 228, 126, 255};
                }
                tw->surf_pixels[0][idx] = col;
                tw->surf_pixels[1][idx] = col;
                tw->surf_pixels[2][idx] = col;
            } else if (s == SURF_CHARRED) {
                int ed = dist_to_edge(tw, x, y, SURF_CHARRED, 4);
                float n = fbm2(x * 0.14f, y * 0.14f);
                Color col = (ed == 1) ? (Color){92, 84, 78, 255}
                          : ((n > 0.52f) ? (Color){74, 66, 62, 255} : (Color){54, 48, 46, 255});
                tw->surf_pixels[0][idx] = col;
                tw->surf_pixels[1][idx] = col;
                tw->surf_pixels[2][idx] = col;
            }
        }
    }

    for (int f = 0; f < 3; f++) {
        UpdateTexture(tw->surf_tex[f], tw->surf_pixels[f]);
    }
    tw->surf_dirty = false;
}

// ==================== LIFECYCLE & PAINTING ====================

void terrain_init(TerrainWorld *tw, int view_w, int view_h) {
    memset(tw, 0, sizeof(*tw));
    terrain_resize(tw, view_w, view_h);

    for (int f = 0; f < 3; f++) {
        tw->surf_pixels[f] = (Color *)calloc((size_t)(SURF_W * SURF_H), sizeof(Color));
        Image blank = GenImageColor(SURF_W, SURF_H, BLANK);
        tw->surf_tex[f] = LoadTextureFromImage(blank);
        SetTextureFilter(tw->surf_tex[f], TEXTURE_FILTER_POINT);
        UnloadImage(blank);
    }

    for (int v = 0; v < 3; v++) {
        tw->grass_tuft_tex[v] = make_grass_tuft_tex(v);
        tw->tree_tex[v]       = make_firered_tree(v, false);
        tw->rock_tex[v]       = make_firered_rock(v);
    }
    tw->tree_burnt_tex    = make_firered_tree(0, true);
    tw->berry_full_tex[0] = make_berry_bush(0, true);
    tw->berry_full_tex[1] = make_berry_bush(1, true);
    tw->berry_empty_tex   = make_berry_bush(0, false);
    tw->trap_tex          = make_trap_tex();

    tw->tool_icons[TERRAIN_TOOL_WALL]  = tw->rock_tex[0];
    tw->tool_icons[TERRAIN_TOOL_WATER] = make_surface_icon(SURF_WATER);
    tw->tool_icons[TERRAIN_TOOL_ICE]   = make_surface_icon(SURF_ICE);
    tw->tool_icons[TERRAIN_TOOL_LAVA]  = make_surface_icon(SURF_LAVA);
    tw->tool_icons[TERRAIN_TOOL_GRASS] = tw->grass_tuft_tex[2];
    tw->tool_icons[TERRAIN_TOOL_BERRY] = tw->berry_full_tex[0];
    tw->tool_icons[TERRAIN_TOOL_TRAP]  = tw->trap_tex;
    tw->tool_icons[TERRAIN_TOOL_TREE]  = tw->tree_tex[0];

    tw->textures_ready = true;
}

void terrain_resize(TerrainWorld *tw, int view_w, int view_h) {
    tw->view_w = view_w;
    tw->view_h = view_h;
    int sw = (view_w + SURF_PX_SCALE - 1) / SURF_PX_SCALE;
    int sh = (view_h + SURF_PX_SCALE - 1) / SURF_PX_SCALE;
    if (sw > SURF_W) sw = SURF_W;
    if (sh > SURF_H) sh = SURF_H;
    tw->surf_w = sw;
    tw->surf_h = sh;

    int gw = (view_w + BURN_CELL - 1) / BURN_CELL;
    int gh = (view_h + BURN_CELL - 1) / BURN_CELL;
    if (gw > MAX_BURN_W) gw = MAX_BURN_W;
    if (gh > MAX_BURN_H) gh = MAX_BURN_H;
    tw->grid_w = gw;
    tw->grid_h = gh;
}

void terrain_clear(TerrainWorld *tw) {
    memset(tw->surface, 0, sizeof(tw->surface));
    memset(tw->burn, 0, sizeof(tw->burn));
    memset(tw->steam, 0, sizeof(tw->steam));
    memset(tw->props, 0, sizeof(tw->props));
    memset(tw->tufts, 0, sizeof(tw->tufts));
    tw->prop_count = 0;
    tw->tuft_count = 0;
    for (int f = 0; f < 3; f++) {
        memset(tw->surf_pixels[f], 0, (size_t)(SURF_W * SURF_H) * sizeof(Color));
        UpdateTexture(tw->surf_tex[f], tw->surf_pixels[f]);
    }
    tw->surf_dirty = false;
}

void terrain_unload(TerrainWorld *tw) {
    if (!tw->textures_ready) return;
    for (int f = 0; f < 3; f++) {
        UnloadTexture(tw->surf_tex[f]);
        free(tw->surf_pixels[f]);
        tw->surf_pixels[f] = NULL;
    }
    for (int v = 0; v < 3; v++) {
        UnloadTexture(tw->grass_tuft_tex[v]);
        UnloadTexture(tw->tree_tex[v]);
        UnloadTexture(tw->rock_tex[v]);
    }
    UnloadTexture(tw->tree_burnt_tex);
    UnloadTexture(tw->berry_full_tex[0]);
    UnloadTexture(tw->berry_full_tex[1]);
    UnloadTexture(tw->berry_empty_tex);
    UnloadTexture(tw->trap_tex);
    UnloadTexture(tw->tool_icons[TERRAIN_TOOL_WATER]);
    UnloadTexture(tw->tool_icons[TERRAIN_TOOL_ICE]);
    UnloadTexture(tw->tool_icons[TERRAIN_TOOL_LAVA]);
    tw->textures_ready = false;
}

static bool prop_overlaps(const TerrainWorld *tw, float x, float y, float min_dist) {
    float md2 = min_dist * min_dist;
    for (int i = 0; i < MAX_PROPS; i++) {
        if (!tw->props[i].active) continue;
        float dx = tw->props[i].x - x, dy = tw->props[i].y - y;
        if (dx * dx + dy * dy < md2) return true;
    }
    return false;
}

static void add_prop(TerrainWorld *tw, PropType type, float x, float y) {
    int slot = -1;
    for (int i = 0; i < MAX_PROPS; i++) {
        if (!tw->props[i].active) { slot = i; break; }
    }
    if (slot < 0) return;

    TerrainProp *p = &tw->props[slot];
    memset(p, 0, sizeof(*p));
    p->active = true;
    p->type = type;
    p->x = x;
    p->y = y;
    unsigned int h = hash2i((int)(x * 3.0f), (int)(y * 5.0f));
    // Cycle rock/tree variants round-robin so painted forests & rock walls ALWAYS show rich variety!
    p->variant = tw->prop_count % 3;
    p->sway_phase = (float)(h % 628) * 0.01f;
    p->scale = 0.94f + (float)((h >> 8) % 14) * 0.01f;

    switch (type) {
        case PROP_WALL:
            p->radius = 17.0f;
            p->hp = p->max_hp = 140.0f;
            break;
        case PROP_TREE:
            p->radius = 17.0f;
            p->hp = p->max_hp = 115.0f;
            break;
        case PROP_BERRY:
            p->radius = 14.0f;
            p->hp = p->max_hp = 60.0f;
            p->variant = (int)(tw->prop_count % 2);
            p->berries_ready = true;
            break;
        case PROP_TRAP:
            p->radius = 11.0f;
            p->hp = p->max_hp = 20.0f;
            p->scale = 1.0f; // Consistent crisp sizing!
            p->armed = true;
            p->arm_timer = 0.25f;
            break;
        default: break;
    }
    tw->prop_count++;
}

static void scatter_grass_tufts(TerrainWorld *tw, float wx, float wy, float radius) {
    int tries = (int)(radius * 0.48f) + 4;
    for (int t = 0; t < tries; t++) {
        float ang = ((float)rand() / (float)RAND_MAX) * 6.283185f;
        float dist = sqrtf((float)rand() / (float)RAND_MAX) * (radius * 0.85f);
        float tx = wx + cosf(ang) * dist;
        float ty = wy + sinf(ang) * dist;
        if (terrain_surface_at(tw, tx, ty) != SURF_GRASS) continue;

        bool too_close = false;
        for (int i = 0; i < MAX_GRASS_TUFTS; i++) {
            if (!tw->tufts[i].active) continue;
            float dx = tw->tufts[i].x - tx, dy = tw->tufts[i].y - ty;
            if (dx * dx + dy * dy < 19.0f * 19.0f) { too_close = true; break; }
        }
        if (too_close) continue;

        for (int i = 0; i < MAX_GRASS_TUFTS; i++) {
            if (!tw->tufts[i].active) {
                GrassTuft *g = &tw->tufts[i];
                g->active = true;
                g->x = tx; g->y = ty;
                unsigned int h = hash2i((int)tx, (int)ty);
                g->variant = (int)(h % 3);
                g->phase = (float)(h % 628) * 0.01f;
                g->scale = 0.90f + (float)((h >> 6) % 22) * 0.01f;
                tw->tuft_count++;
                break;
            }
        }
    }
}

static void prune_orphan_tufts(TerrainWorld *tw) {
    for (int i = 0; i < MAX_GRASS_TUFTS; i++) {
        if (!tw->tufts[i].active) continue;
        if (terrain_surface_at(tw, tw->tufts[i].x, tw->tufts[i].y) != SURF_GRASS) {
            tw->tufts[i].active = false;
            tw->tuft_count--;
        }
    }
}

void terrain_paint(TerrainWorld *tw, TerrainTool tool, float wx, float wy, float brush_radius) {
    if (tool == TERRAIN_TOOL_WATER || tool == TERRAIN_TOOL_ICE ||
        tool == TERRAIN_TOOL_LAVA  || tool == TERRAIN_TOOL_GRASS) {
        SurfaceType s = SURF_WATER;
        if (tool == TERRAIN_TOOL_ICE)   s = SURF_ICE;
        if (tool == TERRAIN_TOOL_LAVA)  s = SURF_LAVA;
        if (tool == TERRAIN_TOOL_GRASS) s = SURF_GRASS;

        float r_px = fmaxf(brush_radius, 18.0f) / (float)SURF_PX_SCALE;
        float cx = wx / (float)SURF_PX_SCALE;
        float cy = wy / (float)SURF_PX_SCALE;

        int pad = (int)ceilf(r_px + 6.0f);
        int x0 = (int)floorf(cx) - pad, x1 = (int)ceilf(cx) + pad;
        int y0 = (int)floorf(cy) - pad, y1 = (int)ceilf(cy) + pad;
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= tw->surf_w) x1 = tw->surf_w - 1;
        if (y1 >= tw->surf_h) y1 = tw->surf_h - 1;

        for (int y = y0; y <= y1; y++) {
            for (int x = x0; x <= x1; x++) {
                float dx = x - cx, dy = y - cy;
                float d = sqrtf(dx * dx + dy * dy);
                float n = (fbm2(x * 0.085f + 7.1f, y * 0.085f - 3.4f) - 0.5f) * (r_px * 0.36f);
                if (d + n <= r_px) {
                    tw->surface[y][x] = (unsigned char)s;
                }
            }
        }
        mark_dirty(tw, x0, y0, x1, y1);

        if (s == SURF_GRASS) scatter_grass_tufts(tw, wx, wy, fmaxf(brush_radius, 22.0f));
        else prune_orphan_tufts(tw);
        return;
    }

    PropType pt = PROP_WALL;
    float spacing = 32.0f;
    if (tool == TERRAIN_TOOL_TREE)  { pt = PROP_TREE;  spacing = 42.0f; }
    if (tool == TERRAIN_TOOL_BERRY) { pt = PROP_BERRY; spacing = 34.0f; }
    if (tool == TERRAIN_TOOL_TRAP)  { pt = PROP_TRAP;  spacing = 28.0f; }

    int attempts = (brush_radius > 34.0f) ? 5 : 1;
    for (int a = 0; a < attempts; a++) {
        float px = wx, py = wy;
        if (a > 0 || brush_radius > 28.0f) {
            float ang = ((float)rand() / (float)RAND_MAX) * 6.283185f;
            float dist = sqrtf((float)rand() / (float)RAND_MAX) * fmaxf(0.0f, brush_radius - 10.0f);
            px = wx + cosf(ang) * dist;
            py = wy + sinf(ang) * dist;
        }
        if (px < 22 || py < 60 || px > tw->view_w - 22 || py > tw->view_h - 24) continue;
        SurfaceType s = terrain_surface_at(tw, px, py);
        if ((pt == PROP_TREE || pt == PROP_BERRY) && (s == SURF_WATER || s == SURF_LAVA)) continue;
        if (!prop_overlaps(tw, px, py, spacing)) {
            add_prop(tw, pt, px, py);
        }
    }
}

void terrain_erase(TerrainWorld *tw, float wx, float wy, float brush_radius) {
    float r = fmaxf(brush_radius, 20.0f);
    float r_px = r / (float)SURF_PX_SCALE;
    float cx = wx / (float)SURF_PX_SCALE;
    float cy = wy / (float)SURF_PX_SCALE;

    int pad = (int)ceilf(r_px + 2.0f);
    int x0 = (int)floorf(cx) - pad, x1 = (int)ceilf(cx) + pad;
    int y0 = (int)floorf(cy) - pad, y1 = (int)ceilf(cy) + pad;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= tw->surf_w) x1 = tw->surf_w - 1;
    if (y1 >= tw->surf_h) y1 = tw->surf_h - 1;

    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            float dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= r_px * r_px) tw->surface[y][x] = SURF_NONE;
        }
    }
    mark_dirty(tw, x0, y0, x1, y1);
    prune_orphan_tufts(tw);

    float pr2 = (r + 14.0f) * (r + 14.0f);
    for (int i = 0; i < MAX_PROPS; i++) {
        if (!tw->props[i].active) continue;
        float dx = tw->props[i].x - wx, dy = tw->props[i].y - wy;
        if (dx * dx + dy * dy <= pr2) {
            tw->props[i].active = false;
            tw->prop_count--;
        }
    }
}

SurfaceType terrain_surface_at(const TerrainWorld *tw, float wx, float wy) {
    int sx = (int)floorf(wx / (float)SURF_PX_SCALE);
    int sy = (int)floorf(wy / (float)SURF_PX_SCALE);
    if (sx < 0 || sy < 0 || sx >= tw->surf_w || sy >= tw->surf_h) return SURF_NONE;
    return (SurfaceType)tw->surface[sy][sx];
}

static void replace_surface_circle(TerrainWorld *tw, float wx, float wy, float radius,
                                   SurfaceType from_s, SurfaceType to_s) {
    float r_px = radius / (float)SURF_PX_SCALE;
    float cx = wx / (float)SURF_PX_SCALE;
    float cy = wy / (float)SURF_PX_SCALE;
    int pad = (int)ceilf(r_px + 2.0f);
    int x0 = (int)floorf(cx) - pad, x1 = (int)ceilf(cx) + pad;
    int y0 = (int)floorf(cy) - pad, y1 = (int)ceilf(cy) + pad;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= tw->surf_w) x1 = tw->surf_w - 1;
    if (y1 >= tw->surf_h) y1 = tw->surf_h - 1;

    bool changed = false;
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            float dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy <= r_px * r_px && tw->surface[y][x] == (unsigned char)from_s) {
                tw->surface[y][x] = (unsigned char)to_s;
                changed = true;
            }
        }
    }
    if (changed) {
        mark_dirty(tw, x0, y0, x1, y1);
        if (from_s == SURF_GRASS) prune_orphan_tufts(tw);
    }
}

void terrain_ignite_area(TerrainWorld *tw, float wx, float wy, float radius) {
    replace_surface_circle(tw, wx, wy, radius, SURF_ICE, SURF_WATER);

    int x0 = (int)floorf((wx - radius) / BURN_CELL);
    int x1 = (int)floorf((wx + radius) / BURN_CELL);
    int y0 = (int)floorf((wy - radius) / BURN_CELL);
    int y1 = (int)floorf((wy + radius) / BURN_CELL);
    for (int gy = y0; gy <= y1; gy++) {
        if (gy < 0 || gy >= tw->grid_h) continue;
        for (int gx = x0; gx <= x1; gx++) {
            if (gx < 0 || gx >= tw->grid_w) continue;
            float cx = (gx + 0.5f) * BURN_CELL, cy = (gy + 0.5f) * BURN_CELL;
            if ((cx - wx) * (cx - wx) + (cy - wy) * (cy - wy) <= radius * radius) {
                if (terrain_surface_at(tw, cx, cy) == SURF_GRASS && tw->burn[gy][gx] <= 0.0f) {
                    tw->burn[gy][gx] = 4.2f;
                }
            }
        }
    }

    float pr2 = (radius + 18.0f) * (radius + 18.0f);
    for (int i = 0; i < MAX_PROPS; i++) {
        TerrainProp *p = &tw->props[i];
        if (!p->active || p->type != PROP_TREE || p->charred) continue;
        float dx = p->x - wx, dy = p->y - wy;
        if (dx * dx + dy * dy <= pr2 && p->burn_timer <= 0.0f) {
            p->burn_timer = 4.8f;
        }
    }
}

void terrain_freeze_area(TerrainWorld *tw, float wx, float wy, float radius) {
    replace_surface_circle(tw, wx, wy, radius, SURF_WATER, SURF_ICE);
}

void terrain_cool_lava_area(TerrainWorld *tw, float wx, float wy, float radius) {
    replace_surface_circle(tw, wx, wy, radius, SURF_LAVA, SURF_CHARRED);
    int x0 = (int)floorf((wx - radius) / BURN_CELL);
    int x1 = (int)floorf((wx + radius) / BURN_CELL);
    int y0 = (int)floorf((wy - radius) / BURN_CELL);
    int y1 = (int)floorf((wy + radius) / BURN_CELL);
    for (int gy = y0; gy <= y1; gy++) {
        if (gy < 0 || gy >= tw->grid_h) continue;
        for (int gx = x0; gx <= x1; gx++) {
            if (gx < 0 || gx >= tw->grid_w) continue;
            tw->burn[gy][gx] = 0.0f;
        }
    }
}

void terrain_update(TerrainWorld *tw, float dt) {
    for (int gy = 0; gy < tw->grid_h; gy++) {
        for (int gx = 0; gx < tw->grid_w; gx++) {
            if (tw->burn[gy][gx] > 0.0f) {
                tw->burn[gy][gx] -= dt;
                if (tw->burn[gy][gx] > 1.2f && tw->burn[gy][gx] < 3.4f && (rand() % 100) < 3) {
                    const int dxs[4] = {1, -1, 0, 0}, dys[4] = {0, 0, 1, -1};
                    int d = rand() % 4;
                    int nx = gx + dxs[d], ny = gy + dys[d];
                    if (nx >= 0 && ny >= 0 && nx < tw->grid_w && ny < tw->grid_h) {
                        float cx = (nx + 0.5f) * BURN_CELL, cy = (ny + 0.5f) * BURN_CELL;
                        if (terrain_surface_at(tw, cx, cy) == SURF_GRASS && tw->burn[ny][nx] <= 0.0f) {
                            tw->burn[ny][nx] = 4.0f;
                        }
                    }
                }
                if (tw->burn[gy][gx] <= 0.0f) {
                    tw->burn[gy][gx] = 0.0f;
                    float cx = (gx + 0.5f) * BURN_CELL, cy = (gy + 0.5f) * BURN_CELL;
                    replace_surface_circle(tw, cx, cy, BURN_CELL * 0.85f, SURF_GRASS, SURF_CHARRED);
                }
            }
        }
    }

    for (int i = 0; i < MAX_PROPS; i++) {
        TerrainProp *p = &tw->props[i];
        if (!p->active) continue;
        if (p->hit_flash > 0.0f) p->hit_flash = fmaxf(0.0f, p->hit_flash - dt * 5.0f);
        if (p->shake > 0.0f)     p->shake = fmaxf(0.0f, p->shake - dt * 6.0f);
        if (p->arm_timer > 0.0f) p->arm_timer = fmaxf(0.0f, p->arm_timer - dt);
        if (p->type == PROP_BERRY && !p->berries_ready) {
            p->regrow_timer -= dt;
            if (p->regrow_timer <= 0.0f) p->berries_ready = true;
        }
        if (p->type == PROP_TREE && p->burn_timer > 0.0f && !p->charred) {
            p->burn_timer -= dt;
            p->hp -= dt * 16.0f;
            if (p->hp <= 0.0f || p->burn_timer <= 0.0f) {
                p->charred = true;
                p->burn_timer = 0.0f;
                p->hp = 45.0f;
            }
        }
    }
}

void terrain_draw_surfaces(TerrainWorld *tw, float time) {
    rebuild_dirty_surface(tw);

    int frame = ((int)(time * 2.2f)) % 3;
    Rectangle src = {0, 0, (float)tw->surf_w, (float)tw->surf_h};
    Rectangle dst = {0, 0, (float)(tw->surf_w * SURF_PX_SCALE), (float)(tw->surf_h * SURF_PX_SCALE)};
    DrawTexturePro(tw->surf_tex[frame], src, dst, (Vector2){0, 0}, 0.0f, WHITE);

    for (int i = 0; i < MAX_GRASS_TUFTS; i++) {
        const GrassTuft *g = &tw->tufts[i];
        if (!g->active) continue;
        Texture2D tex = tw->grass_tuft_tex[g->variant % 3];
        float sway = sinf(time * 2.2f + g->phase + g->x * 0.015f) * 1.1f;
        float dw = tex.width * 1.25f * g->scale;
        float dh = tex.height * 1.25f * g->scale;
        Rectangle gsrc = {0, 0, (float)tex.width, (float)tex.height};
        Rectangle gdst = {g->x + sway * 0.35f, g->y, dw, dh};
        DrawTexturePro(tex, gsrc, gdst, (Vector2){dw * 0.5f, dh - 2.0f}, sway * 0.7f, WHITE);
    }

    for (int gy = 0; gy < tw->grid_h; gy++) {
        for (int gx = 0; gx < tw->grid_w; gx++) {
            if (tw->burn[gy][gx] <= 0.0f) continue;
            float cx = (gx + 0.5f) * BURN_CELL;
            float cy = (gy + 0.5f) * BURN_CELL;
            int sz = 6 + (((int)(time * 10.0f + gx + gy)) % 3) * 2;
            DrawRectangle((int)cx - sz / 2, (int)cy - sz, sz, sz, (Color){248, 114, 22, 235});
            DrawRectangle((int)cx - sz / 4, (int)cy - sz + 2, sz / 2, sz / 2, (Color){255, 230, 96, 255});
        }
    }
}

void terrain_draw_prop(const TerrainWorld *tw, const TerrainProp *p, float time) {
    if (!p->active) return;

    float sx = (p->shake > 0.0f) ? sinf(time * 48.0f) * p->shake * 3.0f : 0.0f;
    SurfaceType under = terrain_surface_at(tw, p->x, p->y);
    Color sh_col = (under == SURF_GRASS) ? (Color){38, 86, 42, 74} : (Color){26, 30, 40, 44};

    if (p->type == PROP_TREE) {
        if (!p->charred) {
            draw_pixel_shadow(p->x + 3, p->y + 1, 24 * p->scale, 8 * p->scale, sh_col);
        }
        draw_pixel_shadow(p->x + 1, p->y + 1, 12 * p->scale, 4 * p->scale, (Color){sh_col.r, sh_col.g, sh_col.b, 56});

        Texture2D tex = p->charred ? tw->tree_burnt_tex : tw->tree_tex[p->variant % 3];
        float sway = p->charred ? 0.0f : sinf(time * 1.8f + p->sway_phase) * 1.0f;
        float draw_w = tex.width * 1.38f * p->scale;
        float draw_h = tex.height * 1.38f * p->scale;
        Rectangle src = {0, 0, (float)tex.width, (float)tex.height};
        Rectangle dst = {p->x + sx + sway * 0.3f, p->y + 4.0f, draw_w, draw_h};
        Vector2 origin = {draw_w * 0.5f, draw_h - 4.0f};
        Color tint = (p->hit_flash > 0.2f) ? (Color){255, 225, 200, 255} : WHITE;
        DrawTexturePro(tex, src, dst, origin, sway * 0.35f, tint);

        if (p->burn_timer > 0.0f) {
            int fsz = 8 + (((int)(time * 12.0f + p->sway_phase)) % 3) * 2;
            DrawRectangle((int)p->x - 10, (int)p->y - 36, fsz, fsz, (Color){248, 114, 22, 235});
            DrawRectangle((int)p->x + 4,  (int)p->y - 30, fsz, fsz, (Color){252, 154, 28, 235});
            DrawRectangle((int)p->x - 3,  (int)p->y - 42, fsz - 2, fsz - 2, (Color){255, 234, 108, 255});
        }
    } else if (p->type == PROP_WALL) {
        draw_pixel_shadow(p->x + 2, p->y + 1, 18 * p->scale, 6 * p->scale, sh_col);
        Texture2D tex = tw->rock_tex[p->variant % 3];
        float draw_w = tex.width * 1.32f * p->scale;
        float draw_h = tex.height * 1.32f * p->scale;
        Rectangle src = {0, 0, (float)tex.width, (float)tex.height};
        Rectangle dst = {p->x + sx, p->y + 3.0f, draw_w, draw_h};
        Vector2 origin = {draw_w * 0.5f, draw_h - 4.0f};
        Color tint = (p->hit_flash > 0.2f) ? (Color){255, 235, 220, 255} : WHITE;
        DrawTexturePro(tex, src, dst, origin, 0.0f, tint);

        if (p->hp < p->max_hp * 0.65f) {
            DrawRectangle((int)p->x - 4, (int)p->y - 18, 2, 6, (Color){44, 42, 48, 230});
            DrawRectangle((int)p->x - 2, (int)p->y - 14, 4, 2, (Color){44, 42, 48, 230});
            DrawRectangle((int)p->x + 2, (int)p->y - 16, 2, 4, (Color){44, 42, 48, 230});
        }
    } else if (p->type == PROP_BERRY) {
        draw_pixel_shadow(p->x + 1, p->y + 1, 16, 6, sh_col);
        Texture2D tex = p->berries_ready ? tw->berry_full_tex[p->variant % 2] : tw->berry_empty_tex;
        float draw_w = tex.width * 1.32f * p->scale;
        float draw_h = tex.height * 1.32f * p->scale;
        Rectangle src = {0, 0, (float)tex.width, (float)tex.height};
        Rectangle dst = {p->x + sx, p->y + 3.0f, draw_w, draw_h};
        Vector2 origin = {draw_w * 0.5f, draw_h - 4.0f};
        DrawTexturePro(tex, src, dst, origin, 0.0f, WHITE);
    } else if (p->type == PROP_TRAP) {
        draw_pixel_shadow(p->x + 1, p->y + 1, 10, 4, sh_col);
        Texture2D tex = tw->trap_tex;
        float draw_w = tex.width * 1.25f;
        float draw_h = tex.height * 1.25f;
        Rectangle src = {0, 0, (float)tex.width, (float)tex.height};
        Rectangle dst = {p->x + sx, p->y + 2.0f, draw_w, draw_h};
        Vector2 origin = {draw_w * 0.5f, draw_h - 3.0f};
        DrawTexturePro(tex, src, dst, origin, 0.0f, WHITE);
        // Subtle crisp pulsing red LED pixel on center Pokeball button (NO weird yellow halo!)
        if (sinf(time * 8.0f + p->sway_phase) > 0.45f) {
            DrawRectangle((int)p->x - 1, (int)p->y - 11, 3, 3, (Color){255, 66, 54, 255});
        }
    }
}

const char *terrain_tool_name(TerrainTool t) {
    switch (t) {
        case TERRAIN_TOOL_WALL:  return "Boulder";
        case TERRAIN_TOOL_WATER: return "Water";
        case TERRAIN_TOOL_ICE:   return "Ice";
        case TERRAIN_TOOL_LAVA:  return "Lava";
        case TERRAIN_TOOL_GRASS: return "Tall Grass";
        case TERRAIN_TOOL_BERRY: return "Berry Bush";
        case TERRAIN_TOOL_TRAP:  return "Voltorb Mine";
        case TERRAIN_TOOL_TREE:  return "Kanto Tree";
        default:                 return "";
    }
}

const char *terrain_tool_desc(TerrainTool t) {
    switch (t) {
        case TERRAIN_TOOL_WALL:  return "Blocks ground units & shots; smashable";
        case TERRAIN_TOOL_WATER: return "Boosts Water; hurts Fire; conducts Electric!";
        case TERRAIN_TOOL_ICE:   return "Slippery slide; Fire melts into Water";
        case TERRAIN_TOOL_LAVA:  return "Boosts Fire; burns others; Water cools";
        case TERRAIN_TOOL_GRASS: return "Heals Grass mons; Fire ignites wildfire!";
        case TERRAIN_TOOL_BERRY: return "Injured Pokemon eat berries to heal + XP";
        case TERRAIN_TOOL_TRAP:  return "Explosive Pokeball mine with chain blast";
        case TERRAIN_TOOL_TREE:  return "Kanto oak & pine cover; burns to charcoal";
        default:                 return "";
    }
}

Color terrain_tool_accent(TerrainTool t) {
    switch (t) {
        case TERRAIN_TOOL_WALL:  return (Color){132, 128, 136, 255};
        case TERRAIN_TOOL_WATER: return (Color){ 64, 152, 232, 255};
        case TERRAIN_TOOL_ICE:   return (Color){126, 206, 238, 255};
        case TERRAIN_TOOL_LAVA:  return (Color){236,  92,  32, 255};
        case TERRAIN_TOOL_GRASS: return (Color){ 78, 178,  72, 255};
        case TERRAIN_TOOL_BERRY: return (Color){ 72, 146, 240, 255};
        case TERRAIN_TOOL_TRAP:  return (Color){228,  64,  54, 255};
        case TERRAIN_TOOL_TREE:  return (Color){ 58, 148,  68, 255};
        default:                 return GRAY;
    }
}
