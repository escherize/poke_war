#include "ui.h"
#include "audio.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

Vector2 ui_get_mouse(void) {
#if defined(PLATFORM_WEB)
    float mx = (float)EM_ASM_DOUBLE({ return window.__pwMouseX; });
    float my = (float)EM_ASM_DOUBLE({ return window.__pwMouseY; });
    if (mx > -500.0f && my > -500.0f) return (Vector2){mx, my};
    return (Vector2){-1000.0f, -1000.0f};
#else
    return GetMousePosition();
#endif
}

static void draw_floating_card(Rectangle r, float roundness, Color fill, Color border) {
    Rectangle s1 = {r.x, r.y + 4, r.width, r.height};
    Rectangle s2 = {r.x, r.y + 2, r.width, r.height};
    DrawRectangleRounded(s1, roundness, 12, (Color){18, 24, 38, 13});
    DrawRectangleRounded(s2, roundness, 12, (Color){18, 24, 38, 16});
    DrawRectangleRounded(r, roundness, 12, fill);
    DrawRectangleRoundedLinesEx(r, roundness, 12, 1.2f, border);
}

static void draw_floating_circle_btn(Vector2 c, float radius, bool active, bool hovered) {
    DrawCircle((int)c.x, (int)(c.y + 3.5f), radius + 1.0f, (Color){18, 24, 38, 14});
    DrawCircle((int)c.x, (int)(c.y + 1.5f), radius + 0.5f, (Color){18, 24, 38, 16});
    Color fill = active ? (Color){236, 241, 249, 255}
               : (hovered ? (Color){248, 250, 253, 255} : WHITE);
    Color border = active ? (Color){166, 178, 198, 255}
                 : (hovered ? (Color){196, 204, 218, 255} : (Color){228, 232, 238, 255});
    DrawCircleV(c, radius, fill);
    DrawRing(c, radius - 1.25f, radius, 0, 360, 36, border);
}

// Harmonized 2.2px icon stroke weights across all 4 top-right Battle Draw buttons!
static void draw_icon_eraser(Vector2 c, Color col) {
    Vector2 pts[4] = {
        {c.x - 8, c.y + 2}, {c.x + 1, c.y - 7},
        {c.x + 8, c.y},     {c.x - 1, c.y + 9}
    };
    DrawLineEx(pts[0], pts[1], 2.2f, col);
    DrawLineEx(pts[1], pts[2], 2.2f, col);
    DrawLineEx(pts[2], pts[3], 2.2f, col);
    DrawLineEx(pts[3], pts[0], 2.2f, col);
    DrawLineEx((Vector2){c.x - 3.5f, c.y - 2.5f}, (Vector2){c.x + 3.5f, c.y + 4.5f}, 2.0f, col);
    DrawLineEx((Vector2){c.x - 6, c.y + 9}, (Vector2){c.x + 8, c.y + 9}, 2.2f, col);
}

static void draw_icon_broom(Vector2 c, Color col) {
    DrawLineEx((Vector2){c.x + 7.5f, c.y - 8.0f}, (Vector2){c.x - 0.5f, c.y}, 2.4f, col);
    DrawLineEx((Vector2){c.x - 0.5f, c.y - 1.0f}, (Vector2){c.x - 8.5f, c.y + 4.5f}, 2.2f, col);
    DrawLineEx((Vector2){c.x - 8.5f, c.y + 4.5f}, (Vector2){c.x + 2.5f, c.y + 9.0f}, 2.2f, col);
    DrawLineEx((Vector2){c.x + 2.5f, c.y + 9.0f}, (Vector2){c.x - 0.5f, c.y - 1.0f}, 2.2f, col);
    DrawLineEx((Vector2){c.x - 4.5f, c.y + 2.0f}, (Vector2){c.x + 1.0f, c.y + 4.8f}, 2.0f, col);
    DrawLineEx((Vector2){c.x - 5.5f, c.y + 6.0f}, (Vector2){c.x - 2.5f, c.y + 3.2f}, 1.9f, col);
    DrawLineEx((Vector2){c.x - 1.8f, c.y + 7.8f}, (Vector2){c.x + 0.5f, c.y + 4.5f}, 1.9f, col);
}

static void draw_icon_play_pause(Vector2 c, bool paused, Color col) {
    if (paused) {
        Vector2 p1 = {c.x - 5, c.y - 8};
        Vector2 p2 = {c.x - 5, c.y + 8};
        Vector2 p3 = {c.x + 8, c.y};
        DrawLineEx(p1, p2, 2.3f, col);
        DrawLineEx(p2, p3, 2.3f, col);
        DrawLineEx(p3, p1, 2.3f, col);
    } else {
        DrawRectangleRounded((Rectangle){c.x - 6, c.y - 7.5f, 4.4f, 15.0f}, 0.35f, 4, col);
        DrawRectangleRounded((Rectangle){c.x + 1.8f, c.y - 7.5f, 4.4f, 15.0f}, 0.35f, 4, col);
    }
}

static void draw_icon_sound(Vector2 c, bool muted, Color col) {
    DrawRectangleRounded((Rectangle){c.x - 8, c.y - 3.5f, 4.5f, 7.0f}, 0.25f, 4, col);
    DrawLineEx((Vector2){c.x - 3.5f, c.y - 3.5f}, (Vector2){c.x + 1.5f, c.y - 7.5f}, 2.2f, col);
    DrawLineEx((Vector2){c.x + 1.5f, c.y - 7.5f}, (Vector2){c.x + 1.5f, c.y + 7.5f}, 2.2f, col);
    DrawLineEx((Vector2){c.x + 1.5f, c.y + 7.5f}, (Vector2){c.x - 3.5f, c.y + 3.5f}, 2.2f, col);
    if (!muted) {
        DrawRing((Vector2){c.x + 2.5f, c.y}, 3.6f, 5.4f, -48, 48, 12, col);
        DrawRing((Vector2){c.x + 2.5f, c.y}, 6.8f, 8.6f, -52, 52, 12, col);
    } else {
        DrawLineEx((Vector2){c.x + 4, c.y - 4}, (Vector2){c.x + 10, c.y + 4}, 2.2f, (Color){226, 68, 58, 255});
        DrawLineEx((Vector2){c.x + 10, c.y - 4}, (Vector2){c.x + 4, c.y + 4}, 2.2f, (Color){226, 68, 58, 255});
    }
}

static void draw_mini_pokeball(Vector2 c, float r) {
    DrawCircleSector(c, r, 180, 360, 24, (Color){236, 64, 52, 255});
    DrawCircleSector(c, r, 0, 180, 24, WHITE);
    // Subtle specular sheen on upper red dome
    DrawCircle((int)(c.x - r * 0.35f), (int)(c.y - r * 0.42f), r * 0.20f, (Color){255, 168, 152, 210});
    DrawRing(c, r - 2.4f, r + 0.6f, 0, 360, 28, (Color){28, 30, 38, 255});
    DrawRectangle((int)(c.x - r), (int)(c.y - 2.0f), (int)(r * 2.0f), 4, (Color){28, 30, 38, 255});
    DrawCircleV(c, r * 0.36f, (Color){28, 30, 38, 255});
    DrawCircleV(c, r * 0.21f, WHITE);
}

// Draw chunky outlined display text (matching neal.fun/battle-draw title & victory headers!)
static void draw_outlined_display(Font f, const char *text, Vector2 pos, float sz, float spacing,
                                  Color fill, Color outline, float stroke) {
    const float offs[8][2] = {
        {-stroke, 0}, {stroke, 0}, {0, -stroke}, {0, stroke},
        {-stroke * 0.72f, -stroke * 0.72f}, {stroke * 0.72f, -stroke * 0.72f},
        {-stroke * 0.72f,  stroke * 0.72f}, {stroke * 0.72f,  stroke * 0.72f}
    };
    for (int k = 0; k < 8; k++) {
        DrawTextEx(f, text, (Vector2){pos.x + offs[k][0], pos.y + offs[k][1]}, sz, spacing, outline);
    }
    DrawTextEx(f, text, (Vector2){pos.x, pos.y + stroke * 1.15f}, sz, spacing, outline);
    DrawTextEx(f, text, pos, sz, spacing, fill);
}

static void draw_type_pill(Font f, PokeType t, float x, float y, float *width_out) {
    const char *label = poke_type_short(t);
    Color bg = poke_type_color(t);
    Color bd = poke_type_dark_color(t);
    float w = 38.0f, h = 18.0f;
    Rectangle r = {x, y, w, h};
    DrawRectangleRounded(r, 0.45f, 6, bg);
    DrawRectangleRoundedLinesEx(r, 0.45f, 6, 1.0f, bd);
    Vector2 sz = MeasureTextEx(f, label, 11.0f, 0.5f);
    DrawTextEx(f, label, (Vector2){x + (w - sz.x) * 0.5f, y + (h - sz.y) * 0.5f}, 11.0f, 0.5f, WHITE);
    if (width_out) *width_out = w;
}

void ui_init(UiState *ui, const char *font_dir) {
    memset(ui, 0, sizeof(*ui));
    ui->active_tab = TAB_STARTERS;
    ui->selected_species = 0;
    ui->selected_terrain = TERRAIN_TOOL_WATER;
    ui->brush_radius = 28.0f;
    ui->hovered_tab = -1;
    ui->hovered_slot = -1;
    ui->hovered_btn = -1;

    char p_ui[256], p_bold[256], p_title[256];
    snprintf(p_ui,    sizeof(p_ui),    "%s/Nunito-SemiBold.ttf", font_dir);
    snprintf(p_bold,  sizeof(p_bold),  "%s/Nunito-ExtraBold.ttf", font_dir);
    snprintf(p_title, sizeof(p_title), "%s/Bungee-Regular.ttf", font_dir);

    ui->font_ui    = FileExists(p_ui)    ? LoadFontEx(p_ui,    48, NULL, 0) : GetFontDefault();
    ui->font_bold  = FileExists(p_bold)  ? LoadFontEx(p_bold,  48, NULL, 0) : GetFontDefault();
    ui->font_title = FileExists(p_title) ? LoadFontEx(p_title, 64, NULL, 0) : GetFontDefault();

    // Pure BILINEAR (NO WebGL1 GRAY_ALPHA mipmaps which fade thin text on web!)
    if (ui->font_ui.texture.id > 0)    SetTextureFilter(ui->font_ui.texture, TEXTURE_FILTER_BILINEAR);
    if (ui->font_bold.texture.id > 0)  SetTextureFilter(ui->font_bold.texture, TEXTURE_FILTER_BILINEAR);
    if (ui->font_title.texture.id > 0) SetTextureFilter(ui->font_title.texture, TEXTURE_FILTER_BILINEAR);
    ui->fonts_loaded = true;
}

void ui_unload(UiState *ui) {
    if (!ui->fonts_loaded) return;
    if (ui->font_ui.texture.id != GetFontDefault().texture.id) UnloadFont(ui->font_ui);
    if (ui->font_bold.texture.id != GetFontDefault().texture.id) UnloadFont(ui->font_bold);
    if (ui->font_title.texture.id != GetFontDefault().texture.id) UnloadFont(ui->font_title);
    ui->fonts_loaded = false;
}

static void compute_dock_layout(int vw, int vh, Rectangle *dock_rect, Rectangle *tabs_box,
                                Rectangle tab_rects[TAB_COUNT], Rectangle slot_rects[8]) {
    float slot_sz = 56.0f;
    float gap = 8.0f;
    float pad_x = 12.0f;
    float pad_y = 10.0f;
    float dock_w = pad_x * 2.0f + 8 * slot_sz + 7 * gap;
    float dock_h = slot_sz + pad_y * 2.0f;
    float dock_x = (vw - dock_w) * 0.5f;
    float dock_y = vh - dock_h - 18.0f;
    *dock_rect = (Rectangle){dock_x, dock_y, dock_w, dock_h};

    float tab_h = 35.0f;
    float tab_widths[TAB_COUNT] = {86.0f, 68.0f, 78.0f, 78.0f, 80.0f};
    float total_tw = 16.0f; // Clean symmetrical 8px padding left & right!
    for (int i = 0; i < TAB_COUNT; i++) total_tw += tab_widths[i];
    *tabs_box = (Rectangle){dock_x + 4.0f, dock_y - tab_h + 6.0f, total_tw, tab_h};

    float tx = tabs_box->x + 8.0f;
    for (int i = 0; i < TAB_COUNT; i++) {
        tab_rects[i] = (Rectangle){tx, tabs_box->y + 4.0f, tab_widths[i], tab_h - 9.0f};
        tx += tab_widths[i];
    }

    for (int i = 0; i < 8; i++) {
        slot_rects[i] = (Rectangle){
            dock_x + pad_x + i * (slot_sz + gap),
            dock_y + pad_y,
            slot_sz, slot_sz
        };
    }
}

void ui_update_and_handle(UiState *ui, BattleSim *sim) {
    float dt = GetFrameTime();
    if (dt > 0.05f) dt = 0.05f;

    float target_anim = sim->team_battle ? 1.0f : 0.0f;
    ui->team_toggle_anim += (target_anim - ui->team_toggle_anim) * fminf(1.0f, dt * 14.0f);

    if (IsKeyPressed(KEY_SPACE) && !sim->tb_victory_open) {
        sim_toggle_pause(sim);
        audio_play(SFX_UI_CLICK, 0.05f);
    }
    if (IsKeyPressed(KEY_C)) {
        sim_clear(sim);
        audio_play(SFX_CLEAR, 0.05f);
    }
    if (IsKeyPressed(KEY_E)) {
        ui->eraser_mode = !ui->eraser_mode;
        audio_play(SFX_UI_CLICK, 0.05f);
    }
    if (IsKeyPressed(KEY_M)) {
        audio_set_muted(!audio_is_muted());
    }
    if (IsKeyPressed(KEY_TAB)) {
        ui->ui_hidden = !ui->ui_hidden;
    }
    if (IsKeyPressed(KEY_T)) {
        ui->show_type_chart = !ui->show_type_chart;
        audio_play(SFX_UI_CLICK, 0.05f);
    }
    if (IsKeyPressed(KEY_Z)) {
        // Heckswarm-style Tactical Zoom toggle (1.0x <-> 0.48x Satellite Battle View!)
        sim_set_zoom(sim, (sim->target_zoom > 0.72f) ? 0.48f : 1.0f);
        audio_play(SFX_UI_CLICK, 0.05f);
    }
    if (IsKeyPressed(KEY_H)) {
        // Heckswarm Swarm Surge: instant +1,000 Pokemon Mega-Clash!
        sim_swarm_surge(sim, 1000);
    }
    if (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD)) {
        sim_set_zoom(sim, sim->target_zoom * 1.18f);
    }
    if (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT)) {
        sim_set_zoom(sim, sim->target_zoom * 0.85f);
    }
    if (IsKeyPressed(KEY_ZERO)) {
        sim_reset_camera(sim);
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (sim->tb_victory_open) sim->tb_victory_open = false;
        else if (ui->show_type_chart) ui->show_type_chart = false;
    }

    // Smooth WASD / Arrow camera pan across the 3072x1920 Kanto battlefield
    float pan_spd = (540.0f / fmaxf(sim->cam_zoom, 0.35f)) * dt;
    float pan_x = 0.0f, pan_y = 0.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  pan_x -= pan_spd;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) pan_x += pan_spd;
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    pan_y -= pan_spd;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  pan_y += pan_spd;
    if (pan_x != 0.0f || pan_y != 0.0f) {
        sim_pan_camera(sim, pan_x, pan_y);
    }

    float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) {
        if (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT) || IsKeyDown(KEY_LEFT_CONTROL)) {
            sim_set_zoom(sim, sim->target_zoom * (1.0f + wheel * 0.12f));
        } else {
            ui->brush_radius += wheel * 6.0f;
        }
    }
    if (IsKeyPressed(KEY_RIGHT_BRACKET)) ui->brush_radius += 12.0f;
    if (IsKeyPressed(KEY_LEFT_BRACKET))  ui->brush_radius -= 12.0f;
    if (ui->brush_radius < 12.0f) ui->brush_radius = 12.0f;
    if (ui->brush_radius > 160.0f) ui->brush_radius = 160.0f;

    Vector2 mp = ui_get_mouse();
    int vw = sim->view_w, vh = sim->view_h;
    ui->mouse_over_ui = false;
    ui->hovered_tab = -1;
    ui->hovered_slot = -1;
    ui->hovered_btn = -1;

    // Team Battle Victory Modal interaction
    if (sim->tb_victory_open) {
        ui->mouse_over_ui = true;
        Rectangle modal = {vw * 0.5f - 330.0f, vh * 0.5f - 280.0f, 660.0f, 560.0f};
        Vector2 close_c = {modal.x + modal.width - 34.0f, modal.y + 34.0f};
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (!CheckCollisionPointRec(mp, modal) || CheckCollisionPointCircle(mp, close_c, 22.0f)) {
                sim->tb_victory_open = false;
                audio_play(SFX_UI_CLICK, 0.05f);
            }
        }
        return;
    }

    // Type Chart Modal interaction
    if (ui->show_type_chart) {
        ui->mouse_over_ui = true;
        Rectangle modal = {vw * 0.5f - 335.0f, vh * 0.5f - 258.0f, 670.0f, 516.0f};
        Rectangle close_btn = {modal.x + modal.width - 36.0f, modal.y + 12.0f, 26.0f, 26.0f};
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (!CheckCollisionPointRec(mp, modal) || CheckCollisionPointRec(mp, close_btn)) {
                ui->show_type_chart = false;
                audio_play(SFX_UI_CLICK, 0.05f);
            }
        }
        return;
    }

    if (ui->ui_hidden) return;

    // 1. Top-Right 4 Circular Buttons
    float btn_r = 22.0f;
    float btn_y = 40.0f;
    float btn_gap = 56.0f;
    float right_x = vw - 42.0f;
    Vector2 btns[4] = {
        {right_x - btn_gap * 3.0f, btn_y},
        {right_x - btn_gap * 2.0f, btn_y},
        {right_x - btn_gap * 1.0f, btn_y},
        {right_x,                  btn_y}
    };
    for (int i = 0; i < 4; i++) {
        if (CheckCollisionPointCircle(mp, btns[i], btn_r + 3.0f)) {
            ui->mouse_over_ui = true;
            ui->hovered_btn = i;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if (i == 0) { ui->eraser_mode = !ui->eraser_mode; audio_play(SFX_UI_CLICK, 0.05f); }
                if (i == 1) { sim_clear(sim); audio_play(SFX_CLEAR, 0.05f); }
                if (i == 2) { sim_toggle_pause(sim); audio_play(SFX_UI_CLICK, 0.05f); }
                if (i == 3) { audio_set_muted(!audio_is_muted()); }
            }
        }
    }

    // Center PAUSED / START BATTLE pill
    Rectangle status_pill = {vw * 0.5f - 76.0f, 64.0f, 152.0f, 30.0f};
    if (CheckCollisionPointRec(mp, status_pill)) {
        ui->mouse_over_ui = true;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            sim_toggle_pause(sim);
            audio_play(SFX_UI_CLICK, 0.05f);
        }
    }

    // 2. Bottom-Center Tabbed Palette Dock
    Rectangle dock_rect, tabs_box, tab_rects[TAB_COUNT], slot_rects[8];
    compute_dock_layout(vw, vh, &dock_rect, &tabs_box, tab_rects, slot_rects);

    if (CheckCollisionPointRec(mp, dock_rect) || CheckCollisionPointRec(mp, tabs_box)) {
        ui->mouse_over_ui = true;
    }
    for (int i = 0; i < TAB_COUNT; i++) {
        if (CheckCollisionPointRec(mp, tab_rects[i])) {
            ui->hovered_tab = i;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                ui->active_tab = (PaletteTab)i;
                ui->eraser_mode = false;
                if (ui->active_tab != TAB_TERRAIN) {
                    int idx = species_index_in_tab(ui->active_tab, 0);
                    if (idx >= 0) ui->selected_species = idx;
                }
                audio_play(SFX_UI_CLICK, 0.06f);
            }
        }
    }
    for (int i = 0; i < 8; i++) {
        if (CheckCollisionPointRec(mp, slot_rects[i])) {
            ui->hovered_slot = i;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                ui->eraser_mode = false;
                if (ui->active_tab == TAB_TERRAIN) {
                    ui->selected_terrain = (TerrainTool)i;
                } else {
                    int idx = species_index_in_tab(ui->active_tab, i);
                    if (idx >= 0) ui->selected_species = idx;
                }
                audio_play(SFX_UI_CLICK, 0.08f);
            }
        }
    }

    // 3. Bottom-Right Team Battle Pill + Type Chart 2x Button
    Rectangle team_pill = {(float)vw - 178.0f, (float)vh - 60.0f, 158.0f, 40.0f};
    if (CheckCollisionPointRec(mp, team_pill)) {
        ui->mouse_over_ui = true;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            sim_set_team_battle(sim, !sim->team_battle);
            audio_play(SFX_UI_CLICK, 0.06f);
        }
    }

    Vector2 chart_btn = {(float)vw - 208.0f, (float)vh - 40.0f};
    if (CheckCollisionPointCircle(mp, chart_btn, 19.0f)) {
        ui->mouse_over_ui = true;
        ui->hovered_btn = 4;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            ui->show_type_chart = !ui->show_type_chart;
            audio_play(SFX_UI_CLICK, 0.05f);
        }
    }

    Vector2 zoom_btn = {(float)vw - 252.0f, (float)vh - 40.0f};
    if (CheckCollisionPointCircle(mp, zoom_btn, 19.0f)) {
        ui->mouse_over_ui = true;
        ui->hovered_btn = 5;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            sim_set_zoom(sim, (sim->target_zoom > 0.72f) ? 0.48f : 1.0f);
            audio_play(SFX_UI_CLICK, 0.05f);
        }
    }

    // 4. Bottom-Left Roster Card collision guard
    if (sim->roster_len > 0) {
        int rows = sim->roster_len > 8 ? 8 : sim->roster_len;
        float rh = 20.0f + rows * 30.0f + (sim->roster_len > 8 ? 18.0f : 0.0f);
        Rectangle roster_r = {20.0f, (float)vh - rh - 18.0f, 194.0f, rh};
        if (CheckCollisionPointRec(mp, roster_r)) {
            ui->mouse_over_ui = true;
        }
    }
}

// ==================== TYPE CHART MODAL WITH HOVER CROSSHAIR ====================

static void draw_type_chart_modal(const UiState *ui, int vw, int vh) {
    DrawRectangle(0, 0, vw, vh, (Color){20, 24, 34, 115});
    Rectangle modal = {vw * 0.5f - 335.0f, vh * 0.5f - 258.0f, 670.0f, 516.0f};
    draw_floating_card(modal, 0.04f, WHITE, (Color){222, 226, 236, 255});

    // Title with crisp acute accent on E ("POKÉMON")
    DrawTextEx(ui->font_bold, "POKEMON FIRERED TYPE CHART (GEN III)",
               (Vector2){modal.x + 22, modal.y + 16}, 18.0f, 0.5f, (Color){34, 38, 48, 255});
    DrawLineEx((Vector2){modal.x + 61.5f, modal.y + 15.0f}, (Vector2){modal.x + 66.0f, modal.y + 12.2f}, 2.0f, (Color){34, 38, 48, 255});

    DrawTextEx(ui->font_ui, "Rows = Attacking Type   |   Cols = Defending Type   |   STAB = 1.5x",
               (Vector2){modal.x + 22, modal.y + 40}, 13.0f, 0.3f, (Color){112, 120, 136, 255});

    Rectangle close_btn = {modal.x + modal.width - 38.0f, modal.y + 14.0f, 26.0f, 26.0f};
    DrawRectangleRounded(close_btn, 0.5f, 8, (Color){242, 244, 248, 255});
    DrawTextEx(ui->font_bold, "X", (Vector2){close_btn.x + 8, close_btn.y + 5}, 15.0f, 0.5f, (Color){78, 84, 98, 255});

    float gx = modal.x + 64.0f;
    float gy = modal.y + 88.0f;
    float cell = 34.0f;
    float ch = 22.0f;

    // Detect mouse hover row & col for instant crosshair tracing!
    Vector2 mp = ui_get_mouse();
    int hov_r = -1, hov_c = -1;
    if (mp.x >= gx && mp.x < gx + TYPE_COUNT * cell && mp.y >= gy && mp.y < gy + TYPE_COUNT * ch) {
        hov_c = (int)((mp.x - gx) / cell);
        hov_r = (int)((mp.y - gy) / ch);
    }

    for (int c = 0; c < TYPE_COUNT; c++) {
        float x = gx + c * cell;
        Color tc = poke_type_color((PokeType)c);
        DrawRectangleRounded((Rectangle){x + 1, gy - 21, cell - 2, 18}, 0.35f, 4, tc);
        if (c == hov_c) {
            DrawRectangleRoundedLinesEx((Rectangle){x + 1, gy - 21, cell - 2, 18}, 0.35f, 4, 2.0f, (Color){32, 36, 46, 255});
        }
        Vector2 sz = MeasureTextEx(ui->font_bold, poke_type_short((PokeType)c), 10.5f, 0.2f);
        DrawTextEx(ui->font_bold, poke_type_short((PokeType)c), (Vector2){x + (cell - sz.x) * 0.5f, gy - 17.5f}, 10.5f, 0.2f, WHITE);
    }

    for (int r = 0; r < TYPE_COUNT; r++) {
        float y = gy + r * ch;
        Color tc = poke_type_color((PokeType)r);
        DrawRectangleRounded((Rectangle){modal.x + 18, y + 1, 42, ch - 2}, 0.35f, 4, tc);
        if (r == hov_r) {
            DrawRectangleRoundedLinesEx((Rectangle){modal.x + 18, y + 1, 42, ch - 2}, 0.35f, 4, 2.0f, (Color){32, 36, 46, 255});
        }
        Vector2 rsz = MeasureTextEx(ui->font_bold, poke_type_short((PokeType)r), 10.5f, 0.2f);
        DrawTextEx(ui->font_bold, poke_type_short((PokeType)r), (Vector2){modal.x + 18 + (42 - rsz.x) * 0.5f, y + 5}, 10.5f, 0.2f, WHITE);

        for (int c = 0; c < TYPE_COUNT; c++) {
            float x = gx + c * cell;
            float m = poke_type_single_multiplier((PokeType)r, (PokeType)c);
            bool in_cross = (r == hov_r || c == hov_c);
            Color bg = in_cross ? (Color){236, 241, 250, 255} : (Color){250, 251, 253, 255};
            Color fg = (Color){180, 186, 198, 255};
            const char *txt = "";
            if (m > 1.5f) {
                bg = (Color){220, 248, 224, 255};
                fg = (Color){28, 142, 50, 255};
                txt = "2x";
            } else if (m < 0.1f) {
                bg = (Color){40, 44, 54, 255};
                fg = (Color){240, 244, 252, 255};
                txt = "0";
            } else if (m < 0.9f) {
                bg = (Color){254, 232, 232, 255};
                fg = (Color){204, 58, 54, 255};
                txt = "1/2";
            }
            Rectangle cr = {x + 1, y + 1, cell - 2, ch - 2};
            DrawRectangleRounded(cr, 0.22f, 4, bg);
            DrawRectangleRoundedLinesEx(cr, 0.22f, 4, (r == hov_r && c == hov_c) ? 1.8f : 0.8f,
                                        (r == hov_r && c == hov_c) ? (Color){52, 62, 82, 255} : (Color){236, 240, 246, 255});
            if (txt[0]) {
                Vector2 sz = MeasureTextEx(ui->font_bold, txt, 11.0f, 0.2f);
                DrawTextEx(ui->font_bold, txt, (Vector2){x + (cell - sz.x) * 0.5f, y + (ch - sz.y) * 0.5f}, 11.0f, 0.2f, fg);
            }
        }
    }
    DrawTextEx(ui->font_ui, "Green 2x = Super Effective   |   Red 1/2 = Not Very Effective   |   Dark 0 = Immune   |   Press T or click outside to close",
               (Vector2){modal.x + 22, modal.y + modal.height - 28}, 12.0f, 0.2f, (Color){110, 118, 132, 255});
}

// ==================== TEAM BATTLE VICTORY MODAL (MATCHING BATTLE DRAW!) ====================

static void draw_team_card(const UiState *ui, const BattleSim *sim, Rectangle r,
                           TeamId team, bool is_winner) {
    Color win_bg = (team == TEAM_RED) ? (Color){236, 68, 60, 255} : (Color){56, 112, 242, 255};
    Color bg     = is_winner ? win_bg : WHITE;
    Color bd     = is_winner ? win_bg : (Color){230, 234, 242, 255};
    Color title_c= is_winner ? WHITE  : (Color){36, 40, 50, 255};
    Color muted_c= is_winner ? (Color){235, 242, 255, 225} : (Color){114, 122, 138, 255};

    draw_floating_card(r, 0.08f, bg, bd);

    const char *hdr = (team == TEAM_RED) ? "RED TEAM" : "BLUE TEAM";
    DrawTextEx(ui->font_bold, hdr, (Vector2){r.x + 18, r.y + 16}, 14.0f, 0.8f, title_c);

    if (is_winner) {
        Rectangle wp = {r.x + r.width - 86.0f, r.y + 13.0f, 68.0f, 22.0f};
        DrawRectangleRounded(wp, 0.9f, 8, WHITE);
        Vector2 wsz = MeasureTextEx(ui->font_bold, "WINNER", 11.5f, 0.7f);
        DrawTextEx(ui->font_bold, "WINNER", (Vector2){wp.x + (wp.width - wsz.x) * 0.5f, wp.y + (wp.height - wsz.y) * 0.5f},
                   11.5f, 0.7f, win_bg);
    }

    // Current living counts per species for this team
    int cur[MAX_SPECIES] = {0};
    for (int i = 0; i < sim->unit_count; i++) {
        if (sim->units[i].fainting) continue;
        if (sim->units[i].team == team) cur[sim->units[i].species_id]++;
    }

    const int *start_arr = (team == TEAM_RED) ? sim->tb_start_red : sim->tb_start_blue;
    float row_y = r.y + 42.0f;
    int shown = 0;
    for (int s = 0; s < MAX_SPECIES && shown < 4; s++) {
        if (start_arr[s] == 0 && cur[s] == 0) continue;
        const SpeciesDef *sp = &SPECIES[s];
        const SpeciesSprite *spr = &SPECIES_SPRITES[s];
        if (spr->loaded) {
            float fit = 20.0f;
            float sc = fminf(fit / (float)spr->trim_w, fit / (float)spr->trim_h);
            float dw = roundf(spr->trim_w * sc), dh = roundf(spr->trim_h * sc);
            Rectangle src = {(float)spr->trim_x, (float)spr->trim_y, (float)spr->trim_w, (float)spr->trim_h};
            Rectangle dst = {floorf(r.x + 16.0f + (fit - dw) * 0.5f), floorf(row_y + (22.0f - dh) * 0.5f), dw, dh};
            DrawTexturePro(spr->tex, src, dst, (Vector2){0, 0}, 0.0f, WHITE);
        }
        DrawTextEx(ui->font_ui, sp->name, (Vector2){r.x + 44.0f, row_y + 3.0f}, 14.5f, 0.3f, title_c);

        char nbuf[32];
        snprintf(nbuf, sizeof(nbuf), "%d -> %d", start_arr[s], cur[s]);
        Vector2 nsz = MeasureTextEx(ui->font_bold, nbuf, 14.5f, 0.3f);
        DrawTextEx(ui->font_bold, nbuf, (Vector2){r.x + r.width - nsz.x - 18.0f, row_y + 3.0f}, 14.5f, 0.3f, title_c);

        row_y += 24.5f;
        shown++;
    }

    // Divider & Total line cleanly spaced below all 4 species rows!
    float div_y = r.y + r.height - 38.0f;
    DrawLineEx((Vector2){r.x + 16, div_y}, (Vector2){r.x + r.width - 16, div_y}, 1.0f,
               is_winner ? (Color){255, 255, 255, 80} : (Color){230, 234, 242, 255});

    int st_tot = (team == TEAM_RED) ? sim->tb_start_total_red : sim->tb_start_total_blue;
    int en_tot = (team == TEAM_RED) ? sim->total_red : sim->total_blue;
    DrawTextEx(ui->font_bold, "Total", (Vector2){r.x + 46.0f, div_y + 11.0f}, 15.0f, 0.3f, muted_c);
    char tbuf[32];
    snprintf(tbuf, sizeof(tbuf), "%d -> %d", st_tot, en_tot);
    Vector2 tsz = MeasureTextEx(ui->font_bold, tbuf, 15.5f, 0.3f);
    DrawTextEx(ui->font_bold, tbuf, (Vector2){r.x + r.width - tsz.x - 18.0f, div_y + 11.0f}, 15.5f, 0.3f, title_c);
}

static void draw_victory_modal(const UiState *ui, const BattleSim *sim, int vw, int vh) {
    DrawRectangle(0, 0, vw, vh, (Color){18, 22, 32, 108});
    Rectangle modal = {vw * 0.5f - 330.0f, vh * 0.5f - 280.0f, 660.0f, 560.0f};
    draw_floating_card(modal, 0.045f, (Color){252, 252, 254, 255}, (Color){226, 230, 238, 255});

    bool red_wins = (sim->tb_winner == TEAM_RED);
    const char *wtitle = red_wins ? "RED TEAM WINS" : "BLUE TEAM WINS";
    Color wcol = red_wins ? (Color){236, 68, 60, 255} : (Color){68, 126, 248, 255};
    draw_outlined_display(ui->font_title, wtitle, (Vector2){modal.x + 28.0f, modal.y + 22.0f},
                          32.0f, 1.4f, wcol, (Color){26, 28, 36, 255}, 2.4f);

    char sub[64];
    int secs = (int)roundf(sim->tb_elapsed);
    if (secs < 1) secs = 1;
    snprintf(sub, sizeof(sub), "Victory in %d second%s", secs, secs == 1 ? "" : "s");
    DrawTextEx(ui->font_ui, sub, (Vector2){modal.x + 30.0f, modal.y + 62.0f}, 16.5f, 0.3f, (Color){96, 104, 118, 255});

    // Circular top-right X close button
    Vector2 cc = {modal.x + modal.width - 36.0f, modal.y + 36.0f};
    draw_floating_circle_btn(cc, 19.0f, false, false);
    DrawLineEx((Vector2){cc.x - 5.5f, cc.y - 5.5f}, (Vector2){cc.x + 5.5f, cc.y + 5.5f}, 2.2f, (Color){54, 60, 74, 255});
    DrawLineEx((Vector2){cc.x + 5.5f, cc.y - 5.5f}, (Vector2){cc.x - 5.5f, cc.y + 5.5f}, 2.2f, (Color){54, 60, 74, 255});

    // ==================== UNITS STANDING STEPPED GRAPH CARD ====================
    Rectangle graph_card = {modal.x + 26.0f, modal.y + 98.0f, modal.width - 52.0f, 224.0f};
    draw_floating_card(graph_card, 0.08f, WHITE, (Color){232, 236, 244, 255});

    DrawTextEx(ui->font_bold, "UNITS STANDING", (Vector2){graph_card.x + 20, graph_card.y + 16}, 13.5f, 0.8f, (Color){38, 42, 52, 255});

    // Legend top-right of chart
    float lx = graph_card.x + graph_card.width - 196.0f;
    float ly = graph_card.y + 22.0f;
    DrawLineEx((Vector2){lx, ly}, (Vector2){lx + 14, ly}, 3.2f, (Color){236, 68, 60, 255});
    DrawTextEx(ui->font_ui, "Red team", (Vector2){lx + 20, ly - 7}, 13.5f, 0.2f, (Color){82, 88, 104, 255});
    DrawLineEx((Vector2){lx + 96, ly}, (Vector2){lx + 110, ly}, 3.2f, (Color){56, 112, 242, 255});
    DrawTextEx(ui->font_ui, "Blue team", (Vector2){lx + 116, ly - 7}, 13.5f, 0.2f, (Color){82, 88, 104, 255});

    // Plot area
    Rectangle plot = {graph_card.x + 54.0f, graph_card.y + 48.0f, graph_card.width - 96.0f, 138.0f};
    int max_y = 10;
    for (int i = 0; i < sim->tb_hist_len; i++) {
        if (sim->tb_hist_red[i] > max_y) max_y = sim->tb_hist_red[i];
        if (sim->tb_hist_blue[i] > max_y) max_y = sim->tb_hist_blue[i];
    }
    int step_y = (max_y <= 15) ? 5 : (max_y <= 35 ? 10 : 20);
    int top_y = ((max_y + step_y - 1) / step_y) * step_y;
    if (top_y < step_y) top_y = step_y;

    for (int yv = 0; yv <= top_y; yv += step_y) {
        float py = plot.y + plot.height - ((float)yv / (float)top_y) * plot.height;
        DrawLineEx((Vector2){plot.x, py}, (Vector2){plot.x + plot.width, py}, 1.0f, (Color){238, 241, 248, 255});
        char ylbl[12];
        snprintf(ylbl, sizeof(ylbl), "%d", yv);
        Vector2 ysz = MeasureTextEx(ui->font_ui, ylbl, 12.0f, 0.2f);
        DrawTextEx(ui->font_ui, ylbl, (Vector2){plot.x - ysz.x - 10.0f, py - 6.0f}, 12.0f, 0.2f, (Color){126, 134, 150, 255});
    }

    float max_t = fmaxf(sim->tb_elapsed, 1.0f);
    for (int k = 0; k <= 3; k++) {
        float tv = max_t * ((float)k / 3.0f);
        float px = plot.x + plot.width * ((float)k / 3.0f);
        char xlbl[16];
        snprintf(xlbl, sizeof(xlbl), "%ds", (int)roundf(tv));
        Vector2 xsz = MeasureTextEx(ui->font_ui, xlbl, 12.0f, 0.2f);
        DrawTextEx(ui->font_ui, xlbl, (Vector2){px - xsz.x * 0.5f, plot.y + plot.height + 8.0f}, 12.0f, 0.2f, (Color){126, 134, 150, 255});
    }

    // Stepped Red & Blue curves (matching Battle Draw's exact stepped chart!)
    if (sim->tb_hist_len >= 2) {
        for (int pass = 0; pass < 2; pass++) {
            Color lc = (pass == 0) ? (Color){236, 68, 60, 255} : (Color){56, 112, 242, 255};
            const int *arr = (pass == 0) ? sim->tb_hist_red : sim->tb_hist_blue;
            float prev_x = plot.x;
            float prev_y = plot.y + plot.height - ((float)arr[0] / (float)top_y) * plot.height;
            for (int i = 1; i < sim->tb_hist_len; i++) {
                float cx = plot.x + (sim->tb_hist_t[i] / max_t) * plot.width;
                float cy = plot.y + plot.height - ((float)arr[i] / (float)top_y) * plot.height;
                // Horizontal step, then vertical drop/rise!
                DrawLineEx((Vector2){prev_x, prev_y}, (Vector2){cx, prev_y}, 2.4f, lc);
                DrawLineEx((Vector2){cx, prev_y}, (Vector2){cx, cy}, 2.4f, lc);
                prev_x = cx;
                prev_y = cy;
            }
            // End dot + bold final surviving count
            DrawCircleV((Vector2){prev_x, prev_y}, 4.5f, lc);
            char fbuf[12];
            snprintf(fbuf, sizeof(fbuf), "%d", arr[sim->tb_hist_len - 1]);
            DrawTextEx(ui->font_bold, fbuf, (Vector2){prev_x + 10.0f, prev_y - 7.5f}, 14.0f, 0.3f, (Color){36, 40, 50, 255});
        }
    }

    // ==================== SIDE-BY-SIDE RED & BLUE TEAM CARDS ====================
    float card_w = (modal.width - 52.0f - 16.0f) * 0.5f;
    Rectangle red_card  = {modal.x + 26.0f,               modal.y + 332.0f, card_w, 192.0f};
    Rectangle blue_card = {modal.x + 26.0f + card_w + 16, modal.y + 332.0f, card_w, 192.0f};
    draw_team_card(ui, sim, red_card,  TEAM_RED,  red_wins);
    draw_team_card(ui, sim, blue_card, TEAM_BLUE, !red_wins);

    // Subtle MVP XP Veteran & Domino Bowling footer
    if (sim->tb_mvp_species >= 0 && sim->tb_mvp_species < MAX_SPECIES) {
        char mvp[128];
        snprintf(mvp, sizeof(mvp), "Battle MVP: %s (Lv.%d)  |  Total KOs: %d  |  Domino KOs: %d",
                 SPECIES[sim->tb_mvp_species].name, sim->tb_mvp_level, sim->total_ko, sim->bowling_kills);
        Vector2 msz = MeasureTextEx(ui->font_ui, mvp, 12.5f, 0.3f);
        DrawTextEx(ui->font_ui, mvp, (Vector2){modal.x + (modal.width - msz.x) * 0.5f, modal.y + modal.height - 26.0f},
                   12.5f, 0.3f, (Color){114, 122, 138, 255});
    }
}

void ui_draw(const UiState *ui, const BattleSim *sim) {
    int vw = sim->view_w, vh = sim->view_h;
    Vector2 mp = ui_get_mouse();

    // Paint Brush Cursor Ring on canvas (scales cleanly with Tactical Zoom!)
    if (!ui->hide_cursor && !ui->mouse_over_ui && !ui->show_type_chart && !sim->tb_victory_open &&
        (mp.x > 2.0f || mp.y > 2.0f)) {
        Vector2 wmp = sim_screen_to_world(sim, mp);
        Color cursor_col;
        if (ui->eraser_mode || IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
            cursor_col = (Color){226, 76, 68, 200};
        } else if (ui->active_tab == TAB_TERRAIN) {
            cursor_col = terrain_tool_accent(ui->selected_terrain);
            cursor_col.a = 200;
        } else if (sim->team_battle) {
            cursor_col = (wmp.x < WORLD_W * 0.5f) ? (Color){236, 64, 58, 215} : (Color){44, 118, 240, 215};
        } else {
            cursor_col = SPECIES[ui->selected_species].accent;
            cursor_col.a = 195;
        }
        float screen_r = ui->brush_radius;
        DrawRing(mp, screen_r - 1.9f, screen_r, 0, 360, 40, cursor_col);
        DrawCircleV(mp, screen_r, (Color){cursor_col.r, cursor_col.g, cursor_col.b, 14});
    }

    if (ui->ui_hidden) return;

    // Gentle empty-canvas prompt (clean ASCII dividers, crisp contrast — vanishes the instant you draw!)
    if (sim->unit_count == 0 && sim->terrain.prop_count == 0) {
        const char *hint = "Drag to paint  |  Right-drag to erase  |  Space to fight  |  Z zoom  |  H +1,000 Swarm Surge";
        Vector2 hsz = MeasureTextEx(ui->font_ui, hint, 15.0f, 0.3f);
        DrawTextEx(ui->font_ui, hint, (Vector2){(vw - hsz.x) * 0.5f, vh * 0.47f}, 15.0f, 0.3f, (Color){118, 126, 142, 255});
    }

    // ==================== 1. TOP-LEFT BRAND MARK + LIVE SWARM TELEMETRY ====================
    DrawTextEx(ui->font_title, "FIRERED", (Vector2){24.0f, 18.0f}, 26.0f, 1.2f, (Color){28, 30, 38, 255});
    DrawRectangleRounded((Rectangle){25.0f, 47.0f, 34.0f, 3.0f}, 0.9f, 4, (Color){236, 68, 54, 255});
    DrawTextEx(ui->font_bold, "KANTO", (Vector2){66.0f, 42.5f}, 11.5f, 1.4f, (Color){132, 138, 152, 255});

    // Subtle Heckswarm-style live telemetry pill when in large battles or zoomed out!
    if (sim->unit_count >= 120 || sim->bowling_kills > 0 || sim->cam_zoom < 0.85f) {
        char tbuf[96];
        snprintf(tbuf, sizeof(tbuf), "%d MONS  |  DOMINO: %d  |  ZOOM %.0f%%",
                 sim->unit_count, sim->bowling_kills, sim->cam_zoom * 100.0f);
        Vector2 tsz_m = MeasureTextEx(ui->font_bold, tbuf, 11.5f, 0.4f);
        Rectangle pill_t = {24.0f, 60.0f, tsz_m.x + 20.0f, 22.0f};
        draw_floating_card(pill_t, 0.9f, WHITE, (Color){228, 232, 240, 255});
        DrawTextEx(ui->font_bold, tbuf, (Vector2){pill_t.x + 10.0f, pill_t.y + 4.5f}, 11.5f, 0.4f, (Color){62, 68, 84, 255});
    }

    // Subtle screen-space RED TEAM / BLUE TEAM headers in Team Battle mode
    if (sim->team_battle) {
        float mid_s = vw * 0.5f;
        DrawTextEx(ui->font_bold, "RED TEAM",  (Vector2){mid_s * 0.5f - 36.0f, 98.0f}, 13.0f, 1.4f, (Color){224, 62, 56, 175});
        DrawTextEx(ui->font_bold, "BLUE TEAM", (Vector2){mid_s + mid_s * 0.5f - 40.0f, 98.0f}, 13.0f, 1.4f, (Color){46, 116, 232, 175});
    }

    // ==================== 2. TOP-CENTER CHUNKY "POKÉ WAR" LOGO & FULL-PILL BADGE ====================
    const char *title = "POKE WAR";
    float tsz = 42.0f;
    Vector2 tdim = MeasureTextEx(ui->font_title, title, tsz, 2.0f);
    float tx = (vw - tdim.x) * 0.5f + 16.0f;
    float ty = 13.0f;

    // Bold Pokeball emblem harmonized with logo stroke weight
    draw_mini_pokeball((Vector2){tx - 24.0f, ty + 20.0f}, 15.5f);

    // Chunky outlined POKÉ WAR logo with subtle warm FireRed top sheen
    draw_outlined_display(ui->font_title, title, (Vector2){tx, ty}, tsz, 2.0f, WHITE, (Color){26, 28, 36, 255}, 2.6f);

    // Crisp acute accent mark on É (measured dynamically after "POK"!)
    Vector2 pok_w = MeasureTextEx(ui->font_title, "POK", tsz, 2.0f);
    Vector2 e_w   = MeasureTextEx(ui->font_title, "E",   tsz, 2.0f);
    float ex = tx + pok_w.x + e_w.x * 0.52f;
    float ey = ty - 2.0f;
    DrawLineEx((Vector2){ex - 4.0f, ey + 2.5f}, (Vector2){ex + 5.0f, ey - 3.0f}, 6.2f, (Color){26, 28, 36, 255});
    DrawLineEx((Vector2){ex - 3.5f, ey + 2.2f}, (Vector2){ex + 4.5f, ey - 2.6f}, 2.6f, (Color){248, 112, 48, 255});

    // Full-Pill Status Badge directly beneath title (matching neal.fun's sleek pill!)
    if (sim->paused) {
        const char *st = sim->team_battle ? "START BATTLE" : "PAUSED";
        Color pill_bg = sim->team_battle ? (Color){228, 58, 48, 255} : (Color){30, 32, 38, 255};
        float pw = sim->team_battle ? 148.0f : 104.0f;
        float ph = 28.0f;
        Rectangle pill = {vw * 0.5f - pw * 0.5f, 65.0f, pw, ph};
        if (sim->team_battle) {
            // Tactile bottom depth shadow so START BATTLE reads unmistakably clickable!
            DrawRectangleRounded((Rectangle){pill.x, pill.y + 3.0f, pill.width, pill.height}, 1.0f, 16, (Color){166, 36, 30, 255});
        }
        DrawRectangleRounded(pill, 1.0f, 16, pill_bg);
        Vector2 sdim = MeasureTextEx(ui->font_bold, st, 12.5f, 1.8f);
        DrawTextEx(ui->font_bold, st, (Vector2){pill.x + (pill.width - sdim.x) * 0.5f, pill.y + (pill.height - sdim.y) * 0.5f},
                   12.5f, 1.8f, WHITE);
    } else if (sim->team_battle) {
        Rectangle pill = {vw * 0.5f - 88.0f, 65.0f, 176.0f, 28.0f};
        draw_floating_card(pill, 1.0f, WHITE, (Color){226, 230, 238, 255});
        char rbuf[16], bbuf[16];
        snprintf(rbuf, sizeof(rbuf), "RED %d", sim->total_red);
        snprintf(bbuf, sizeof(bbuf), "%d BLUE", sim->total_blue);
        DrawTextEx(ui->font_bold, rbuf, (Vector2){pill.x + 16, pill.y + 7}, 13.0f, 0.6f, (Color){226, 58, 52, 255});
        DrawTextEx(ui->font_bold, "vs", (Vector2){pill.x + 80, pill.y + 7}, 12.0f, 0.4f, (Color){148, 154, 168, 255});
        Vector2 bsz = MeasureTextEx(ui->font_bold, bbuf, 13.0f, 0.6f);
        DrawTextEx(ui->font_bold, bbuf, (Vector2){pill.x + pill.width - bsz.x - 16, pill.y + 7}, 13.0f, 0.6f, (Color){46, 122, 234, 255});
    }

    // ==================== 3. TOP-RIGHT 4 CIRCULAR BUTTONS ====================
    float btn_r = 22.0f;
    float btn_y = 40.0f;
    float btn_gap = 56.0f;
    float right_x = vw - 42.0f;
    Vector2 btns[4] = {
        {right_x - btn_gap * 3.0f, btn_y},
        {right_x - btn_gap * 2.0f, btn_y},
        {right_x - btn_gap * 1.0f, btn_y},
        {right_x,                  btn_y}
    };
    Color icon_col = {40, 44, 54, 255};
    draw_floating_circle_btn(btns[0], btn_r, ui->eraser_mode, ui->hovered_btn == 0);
    draw_icon_eraser(btns[0], ui->eraser_mode ? (Color){216, 58, 52, 255} : icon_col);

    draw_floating_circle_btn(btns[1], btn_r, false, ui->hovered_btn == 1);
    draw_icon_broom(btns[1], icon_col);

    draw_floating_circle_btn(btns[2], btn_r, !sim->paused, ui->hovered_btn == 2);
    draw_icon_play_pause(btns[2], sim->paused, icon_col);

    draw_floating_circle_btn(btns[3], btn_r, false, ui->hovered_btn == 3);
    draw_icon_sound(btns[3], audio_is_muted(), icon_col);

    if (ui->hovered_btn >= 0 && ui->hovered_btn < 4) {
        const char *tips[4] = {"Eraser (E / Right-drag)", "Clear Field (C)", sim->paused ? "Play (Space)" : "Pause (Space)", audio_is_muted() ? "Unmute (M)" : "Mute (M)"};
        const char *tip = tips[ui->hovered_btn];
        Vector2 sz = MeasureTextEx(ui->font_ui, tip, 12.0f, 0.3f);
        Rectangle tr = {btns[ui->hovered_btn].x - sz.x * 0.5f - 8, btn_y + 28, sz.x + 16, 22};
        if (tr.x + tr.width > vw - 10) tr.x = vw - 10 - tr.width;
        DrawRectangleRounded(tr, 0.4f, 6, (Color){32, 36, 44, 230});
        DrawTextEx(ui->font_ui, tip, (Vector2){tr.x + 8, tr.y + 4}, 12.0f, 0.3f, WHITE);
    }

    // ==================== 4. BOTTOM-LEFT LIVE ROSTER CARD (TIGHT & CRISP!) ====================
    if (sim->roster_len > 0) {
        int show_rows = sim->roster_len > 8 ? 8 : sim->roster_len;
        bool has_more = sim->roster_len > 8;
        float row_h = 30.0f;
        float card_w = sim->team_battle ? 204.0f : 186.0f;
        float card_h = 20.0f + show_rows * row_h + (has_more ? 20.0f : 0.0f);
        Rectangle card = {20.0f, (float)vh - card_h - 18.0f, card_w, card_h};
        draw_floating_card(card, 0.14f, WHITE, (Color){230, 234, 240, 255});

        for (int i = 0; i < show_rows; i++) {
            const RosterEntry *e = &sim->roster[i];
            const SpeciesDef *sp = &SPECIES[e->species_id];
            const SpeciesSprite *spr = &SPECIES_SPRITES[e->species_id];
            float ry = card.y + 10.0f + i * row_h;

            if (spr->loaded) {
                float fit = 24.0f;
                float s = fminf(fit / (float)spr->trim_w, fit / (float)spr->trim_h);
                float dw = roundf(spr->trim_w * s), dh = roundf(spr->trim_h * s);
                Rectangle src = {(float)spr->trim_x, (float)spr->trim_y, (float)spr->trim_w, (float)spr->trim_h};
                Rectangle dst = {floorf(card.x + 12.0f + (fit - dw) * 0.5f), floorf(ry + (row_h - dh) * 0.5f), dw, dh};
                DrawTexturePro(spr->tex, src, dst, (Vector2){0, 0}, 0.0f, WHITE);
            }

            char cbuf[16];
            snprintf(cbuf, sizeof(cbuf), "%d", e->count);
            DrawTextEx(ui->font_bold, cbuf, (Vector2){card.x + 42.0f, ry + 6.5f}, 16.0f, 0.4f, (Color){32, 36, 44, 255});
            DrawTextEx(ui->font_ui, sp->name, (Vector2){card.x + 72.0f, ry + 6.5f}, 15.0f, 0.3f, (Color){102, 108, 124, 255});

            if (sim->team_battle) {
                // Crisp Red/Blue mini team dots right on roster row!
                float dx = card.x + card.width - 14.0f;
                if (e->blue_count > 0) {
                    DrawCircle((int)dx, (int)(ry + row_h * 0.5f), 4.0f, (Color){46, 118, 238, 255});
                    dx -= 11.0f;
                }
                if (e->red_count > 0) {
                    DrawCircle((int)dx, (int)(ry + row_h * 0.5f), 4.0f, (Color){236, 62, 56, 255});
                }
            }
        }
        if (has_more) {
            char mbuf[32];
            snprintf(mbuf, sizeof(mbuf), "+ %d more species", sim->roster_len - 8);
            DrawTextEx(ui->font_ui, mbuf, (Vector2){card.x + 14.0f, card.y + card.height - 21.0f}, 12.5f, 0.2f, (Color){132, 138, 152, 255});
        }
    }

    // ==================== 5. BOTTOM-CENTER TABBED PALETTE DOCK ====================
    Rectangle dock_rect, tabs_box, tab_rects[TAB_COUNT], slot_rects[8];
    compute_dock_layout(vw, vh, &dock_rect, &tabs_box, tab_rects, slot_rects);

    draw_floating_card(tabs_box, 0.34f, WHITE, (Color){228, 232, 240, 255});
    draw_floating_card(dock_rect, 0.24f, WHITE, (Color){228, 232, 240, 255});
    DrawRectangle((int)(tabs_box.x + 2), (int)(dock_rect.y - 2), (int)(tabs_box.width - 4), 10, WHITE);

    for (int i = 0; i < TAB_COUNT; i++) {
        bool is_act = (ui->active_tab == (PaletteTab)i);
        bool is_hov = (ui->hovered_tab == i);
        if (is_act) {
            DrawRectangleRounded(tab_rects[i], 0.45f, 8, (Color){238, 242, 249, 255});
        } else if (is_hov) {
            DrawRectangleRounded(tab_rects[i], 0.45f, 8, (Color){246, 248, 252, 255});
        }
        const char *tn = palette_tab_name((PaletteTab)i);
        Vector2 tsz_v = MeasureTextEx(is_act ? ui->font_bold : ui->font_ui, tn, 14.5f, 0.3f);
        Color tc = is_act ? (Color){28, 32, 42, 255} : (Color){92, 100, 116, 255};
        DrawTextEx(is_act ? ui->font_bold : ui->font_ui, tn,
                   (Vector2){tab_rects[i].x + (tab_rects[i].width - tsz_v.x) * 0.5f,
                             tab_rects[i].y + (tab_rects[i].height - tsz_v.y) * 0.5f + 0.5f},
                   14.5f, 0.3f, tc);
    }

    for (int i = 0; i < 8; i++) {
        Rectangle sr = slot_rects[i];
        bool is_sel = false;
        if (!ui->eraser_mode) {
            if (ui->active_tab == TAB_TERRAIN) {
                is_sel = (ui->selected_terrain == (TerrainTool)i);
            } else {
                int sidx = species_index_in_tab(ui->active_tab, i);
                is_sel = (sidx >= 0 && ui->selected_species == sidx);
            }
        }
        bool is_hov = (ui->hovered_slot == i);

        if (is_sel) {
            DrawRectangleRounded(sr, 0.22f, 8, (Color){230, 238, 248, 255});
            DrawRectangleRoundedLinesEx(sr, 0.22f, 8, 2.0f, (Color){114, 138, 174, 255});
        } else if (is_hov) {
            DrawRectangleRounded(sr, 0.22f, 8, (Color){246, 248, 252, 255});
            DrawRectangleRoundedLinesEx(sr, 0.22f, 8, 1.2f, (Color){218, 224, 234, 255});
        }

        if (ui->active_tab == TAB_TERRAIN) {
            Texture2D icon = sim->terrain.tool_icons[i];
            float pad = 9.0f;
            float avail = sr.width - pad * 2.0f;
            float sc = fminf(avail / (float)icon.width, avail / (float)icon.height);
            float dw = roundf(icon.width * sc), dh = roundf(icon.height * sc);
            Rectangle src = {0, 0, (float)icon.width, (float)icon.height};
            Rectangle dst = {floorf(sr.x + (sr.width - dw) * 0.5f), floorf(sr.y + (sr.height - dh) * 0.5f), dw, dh};
            DrawTexturePro(icon, src, dst, (Vector2){0, 0}, 0.0f, WHITE);
        } else {
            int sidx = species_index_in_tab(ui->active_tab, i);
            if (sidx >= 0 && SPECIES_SPRITES[sidx].loaded) {
                const SpeciesSprite *spr = &SPECIES_SPRITES[sidx];
                float avail = sr.width - 10.0f;
                float sc = fminf(avail / (float)spr->trim_w, avail / (float)spr->trim_h);
                if (sc > 1.25f) sc = 1.25f;
                float dw = roundf(spr->trim_w * sc), dh = roundf(spr->trim_h * sc);
                Rectangle src = {(float)spr->trim_x, (float)spr->trim_y, (float)spr->trim_w, (float)spr->trim_h};
                Rectangle dst = {floorf(sr.x + (sr.width - dw) * 0.5f), floorf(sr.y + (sr.height - dh) * 0.5f), dw, dh};
                DrawTexturePro(spr->tex, src, dst, (Vector2){0, 0}, 0.0f, WHITE);
            }
        }
    }

    // ==================== 6. UPGRADED FIRERED TOOLTIP WITH STAT PILLS & XP MOVE CHIPS ====================
    if (ui->hovered_slot >= 0 && ui->hovered_slot < 8) {
        Rectangle sr = slot_rects[ui->hovered_slot];
        if (ui->active_tab == TAB_TERRAIN) {
            TerrainTool tt = (TerrainTool)ui->hovered_slot;
            const char *name = terrain_tool_name(tt);
            const char *desc = terrain_tool_desc(tt);
            float tw = 266.0f, th = 56.0f;
            Rectangle tip = {sr.x + sr.width * 0.5f - tw * 0.5f, dock_rect.y - 46.0f - th, tw, th};
            if (tip.x < 16) tip.x = 16;
            if (tip.x + tw > vw - 16) tip.x = vw - 16 - tw;
            draw_floating_card(tip, 0.22f, WHITE, (Color){222, 226, 236, 255});
            DrawTextEx(ui->font_bold, name, (Vector2){tip.x + 12, tip.y + 8}, 15.0f, 0.3f, (Color){32, 36, 46, 255});
            DrawTextEx(ui->font_ui, desc, (Vector2){tip.x + 12, tip.y + 29}, 12.0f, 0.2f, (Color){108, 116, 132, 255});
        } else {
            int sidx = species_index_in_tab(ui->active_tab, ui->hovered_slot);
            if (sidx >= 0) {
                const SpeciesDef *sp = &SPECIES[sidx];
                float tw = 296.0f, th = 92.0f;
                Rectangle tip = {sr.x + sr.width * 0.5f - tw * 0.5f, dock_rect.y - 46.0f - th, tw, th};
                if (tip.x < 16) tip.x = 16;
                if (tip.x + tw > vw - 16) tip.x = vw - 16 - tw;
                draw_floating_card(tip, 0.16f, WHITE, (Color){222, 226, 236, 255});

                DrawTextEx(ui->font_bold, sp->name, (Vector2){tip.x + 12, tip.y + 9}, 16.0f, 0.3f, (Color){32, 36, 46, 255});
                float px = tip.x + tip.width - 12.0f;
                if (sp->type2 != TYPE_NONE) {
                    px -= 38.0f;
                    draw_type_pill(ui->font_bold, sp->type2, px, tip.y + 9, NULL);
                    px -= 5.0f;
                }
                px -= 38.0f;
                draw_type_pill(ui->font_bold, sp->type1, px, tip.y + 9, NULL);

                // Clean mini stat pills (NO ugly pipe-separated debug text!)
                const char *slabels[3] = {"HP", "ATK", "SPD"};
                int svals[3] = {(int)sp->max_hp, (int)sp->attack, (int)sp->speed};
                float sx = tip.x + 12.0f;
                for (int k = 0; k < 3; k++) {
                    Rectangle pr = {sx, tip.y + 34.0f, 84.0f, 20.0f};
                    DrawRectangleRounded(pr, 0.45f, 6, (Color){244, 246, 251, 255});
                    DrawTextEx(ui->font_ui, slabels[k], (Vector2){pr.x + 8, pr.y + 3.5f}, 11.5f, 0.3f, (Color){126, 134, 150, 255});
                    char vbuf[12];
                    snprintf(vbuf, sizeof(vbuf), "%d", svals[k]);
                    DrawTextEx(ui->font_bold, vbuf, (Vector2){pr.x + 42, pr.y + 3.0f}, 12.5f, 0.3f, (Color){38, 42, 54, 255});
                    sx += 90.0f;
                }

                // Styled XP Move progression chips colored by each move's FireRed type!
                float mx = tip.x + 12.0f;
                float my = tip.y + 62.0f;
                DrawTextEx(ui->font_bold, "XP:", (Vector2){mx, my + 2.5f}, 11.0f, 0.3f, (Color){188, 128, 14, 255});
                mx += 24.0f;
                for (int k = 1; k < 4; k++) {
                    const char *mn = sp->moves[k].name;
                    Vector2 msz = MeasureTextEx(ui->font_bold, mn, 10.5f, 0.2f);
                    float cw = msz.x + 12.0f;
                    if (mx + cw > tip.x + tip.width - 8.0f) break;
                    Color mc = poke_type_color(sp->moves[k].type);
                    DrawRectangleRounded((Rectangle){mx, my, cw, 19.0f}, 0.45f, 6, (Color){mc.r, mc.g, mc.b, 32});
                    DrawRectangleRoundedLinesEx((Rectangle){mx, my, cw, 19.0f}, 0.45f, 6, 1.0f, (Color){mc.r, mc.g, mc.b, 130});
                    DrawTextEx(ui->font_bold, mn, (Vector2){mx + 6.0f, my + 3.5f}, 10.5f, 0.2f, poke_type_dark_color(sp->moves[k].type));
                    mx += cw + 5.0f;
                }
            }
        }
    }

    // ==================== 7. BOTTOM-RIGHT ZOOM, "2x" TYPE CHART & TEAM BATTLE TOGGLE ====================
    Vector2 zoom_btn = {(float)vw - 252.0f, (float)vh - 40.0f};
    bool zoomed_out = (sim->target_zoom < 0.72f);
    draw_floating_circle_btn(zoom_btn, 19.0f, zoomed_out, ui->hovered_btn == 5);
    const char *zlbl = zoomed_out ? "1x" : "Z";
    Vector2 zsz = MeasureTextEx(ui->font_bold, zlbl, 14.0f, 0.2f);
    DrawTextEx(ui->font_bold, zlbl, (Vector2){zoom_btn.x - zsz.x * 0.5f, zoom_btn.y - zsz.y * 0.5f}, 14.0f, 0.2f,
               zoomed_out ? (Color){44, 114, 232, 255} : (Color){74, 82, 98, 255});
    if (ui->hovered_btn == 5) {
        const char *ztip = "Tactical Zoom (Z) / Surge (H)";
        Vector2 zts = MeasureTextEx(ui->font_ui, ztip, 12.0f, 0.3f);
        Rectangle zr = {zoom_btn.x - zts.x * 0.5f - 8, zoom_btn.y - 45, zts.x + 16, 22};
        DrawRectangleRounded(zr, 0.4f, 6, (Color){32, 36, 44, 230});
        DrawTextEx(ui->font_ui, ztip, (Vector2){zr.x + 8, zr.y + 4}, 12.0f, 0.3f, WHITE);
    }

    Vector2 chart_btn = {(float)vw - 208.0f, (float)vh - 40.0f};
    draw_floating_circle_btn(chart_btn, 19.0f, ui->show_type_chart, ui->hovered_btn == 4);
    Vector2 c2x = MeasureTextEx(ui->font_bold, "2x", 14.5f, 0.2f);
    DrawTextEx(ui->font_bold, "2x", (Vector2){chart_btn.x - c2x.x * 0.5f, chart_btn.y - c2x.y * 0.5f}, 14.5f, 0.2f, (Color){44, 138, 66, 255});
    if (ui->hovered_btn == 4) {
        const char *ctip = "FireRed Type Chart (T)";
        Vector2 csz = MeasureTextEx(ui->font_ui, ctip, 12.0f, 0.3f);
        Rectangle cr = {chart_btn.x - csz.x * 0.5f - 8, chart_btn.y - 45, csz.x + 16, 22};
        DrawRectangleRounded(cr, 0.4f, 6, (Color){32, 36, 44, 230});
        DrawTextEx(ui->font_ui, ctip, (Vector2){cr.x + 8, cr.y + 4}, 12.0f, 0.3f, WHITE);
    }

    Rectangle team_pill = {(float)vw - 178.0f, (float)vh - 60.0f, 158.0f, 40.0f};
    draw_floating_card(team_pill, 1.0f, WHITE, (Color){228, 232, 240, 255});

    Rectangle sw_track = {team_pill.x + 12.0f, team_pill.y + 10.5f, 34.0f, 19.0f};
    Color track_col = sim->team_battle ? (Color){232, 68, 56, 255} : (Color){216, 220, 228, 255};
    DrawRectangleRounded(sw_track, 1.0f, 10, track_col);
    float knob_x = sw_track.x + 9.5f + ui->team_toggle_anim * 15.0f;
    DrawCircle((int)knob_x, (int)(sw_track.y + 9.5f), 7.5f, WHITE);

    DrawTextEx(ui->font_ui, "Team battle", (Vector2){team_pill.x + 54.0f, team_pill.y + 11.0f}, 15.0f, 0.3f,
               sim->team_battle ? (Color){32, 36, 46, 255} : (Color){100, 108, 124, 255});

    // ==================== 8. MODALS (TYPE CHART & TEAM BATTLE VICTORY) ====================
    if (ui->show_type_chart) {
        draw_type_chart_modal(ui, vw, vh);
    }
    if (sim->tb_victory_open) {
        draw_victory_modal(ui, sim, vw, vh);
    }
}
