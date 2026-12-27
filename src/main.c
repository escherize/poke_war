#include "raylib.h"
#include "sim.h"
#include "ui.h"
#include "audio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#endif

static BattleSim g_sim;
static UiState g_ui;
static bool g_dragging = false;
static Vector2 g_last_paint_pos = {0};

// Optional automated verification / visual capture mode (native only)
static bool g_capture_mode = false;
static int g_capture_step = 0;
static const char *g_capture_dir = NULL;

static void paint_at(Vector2 pos, bool right_drag) {
    if (right_drag || g_ui.eraser_mode) {
        sim_erase(&g_sim, pos.x, pos.y, g_ui.brush_radius);
    } else if (g_ui.active_tab == TAB_TERRAIN) {
        terrain_paint(&g_sim.terrain, g_ui.selected_terrain, pos.x, pos.y, g_ui.brush_radius);
        audio_play(SFX_PLACE, 0.10f);
    } else {
        sim_paint_units(&g_sim, g_ui.selected_species, pos.x, pos.y, g_ui.brush_radius);
    }
}

static void setup_showcase_scene(BattleSim *sim, UiState *ui) {
    sim_clear(sim);
    sim->paused = true;
    sim->team_battle = false;

    // 1. Paint a rich scenic Kanto pond with Viridian Oak Trees, Tall Grass, Boulders, Ice, Lava, Berries & Traps!
    // Cerulean Water Pond (center-top)
    terrain_paint(&sim->terrain, TERRAIN_TOOL_WATER, 690, 250, 68);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_WATER, 745, 275, 58);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_WATER, 645, 285, 52);

    // Viridian Tall Grass & Oak Tree Grove (left-bottom)
    terrain_paint(&sim->terrain, TERRAIN_TOOL_GRASS, 310, 560, 74);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_GRASS, 385, 590, 64);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TREE,  265, 515, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TREE,  325, 485, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TREE,  405, 520, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TREE,  295, 610, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_BERRY, 445, 565, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_BERRY, 775, 360, 16);

    // Seafoam Ice Patch & Mt. Ember Lava Pool (right-top & center-bottom)
    terrain_paint(&sim->terrain, TERRAIN_TOOL_ICE,   980, 235, 56);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_ICE,  1045, 255, 48);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_LAVA,  820, 560, 54);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_LAVA,  875, 580, 44);

    // Kanto Boulders & Voltorb Mines
    terrain_paint(&sim->terrain, TERRAIN_TOOL_WALL,  560, 380, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_WALL,  560, 422, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_WALL,  565, 464, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TRAP,  650, 440, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TRAP,  695, 455, 16);

    // 2. Paint organic staggered Kanto formations (hand-drawn clusters, NOT Excel grids!)
    // Fire squad on left: Charmanders + Charizards
    for (int i = 0; i < 16; i++) {
        float jx = ((float)(rand() % 21) - 10.0f);
        float jy = ((float)(rand() % 19) - 9.0f);
        float x = 225.0f + (i % 4) * 36.0f + ((i / 4) & 1) * 14.0f + jx;
        float y = 252.0f + (i / 4) * 38.0f + jy;
        int idx = sim_spawn_unit(sim, 0, x, y, TEAM_NONE); // Charmander
        if (idx >= 0) sim->units[idx].facing_x = 1.0f;
    }
    sim_spawn_unit(sim, 1, 385, 305, TEAM_NONE); // Charizard
    sim_spawn_unit(sim, 1, 365, 375, TEAM_NONE); // Charizard

    // Water & Ice squad near pond: Squirtles + Blastoise + Lapras
    for (int i = 0; i < 12; i++) {
        float jx = ((float)(rand() % 19) - 9.0f);
        float jy = ((float)(rand() % 17) - 8.0f);
        float x = 648.0f + (i % 4) * 36.0f + ((i / 4) & 1) * 12.0f + jx;
        float y = 212.0f + (i / 4) * 35.0f + jy;
        int idx = sim_spawn_unit(sim, 2, x, y, TEAM_NONE); // Squirtle
        if (idx >= 0) sim->units[idx].facing_x = (i % 3 == 0) ? 1.0f : -1.0f;
    }
    sim_spawn_unit(sim, 3, 768, 298, TEAM_NONE);  // Blastoise
    sim_spawn_unit(sim, 18, 692, 276, TEAM_NONE); // Lapras in water!

    // Electric & Psychic squad on right: Pikachus + Alakazam + Mewtwo
    for (int i = 0; i < 12; i++) {
        float jx = ((float)(rand() % 21) - 10.0f);
        float jy = ((float)(rand() % 19) - 9.0f);
        float x = 1005.0f + (i % 4) * 38.0f + ((i / 4) & 1) * 14.0f + jx;
        float y = 392.0f + (i / 4) * 38.0f + jy;
        int idx = sim_spawn_unit(sim, 6, x, y, TEAM_NONE); // Pikachu
        if (idx >= 0) sim->units[idx].facing_x = -1.0f;
    }
    sim_spawn_unit(sim, 16, 1068, 255, TEAM_NONE); // Alakazam on Ice
    sim_spawn_unit(sim, 27, 1142, 312, TEAM_NONE); // Mewtwo
    sim_spawn_unit(sim, 17, 938,  498, TEAM_NONE); // Gengar

    // Grass & Fighting squad near Viridian grove: Bulbasaurs + Venusaur + Machamp
    for (int i = 0; i < 10; i++) {
        float jx = ((float)(rand() % 19) - 9.0f);
        float jy = ((float)(rand() % 17) - 8.0f);
        float x = 432.0f + (i % 5) * 34.0f + ((i / 5) & 1) * 12.0f + jx;
        float y = 548.0f + (i / 5) * 36.0f + jy;
        int idx = sim_spawn_unit(sim, 4, x, y, TEAM_NONE); // Bulbasaur
        if (idx >= 0) sim->units[idx].facing_x = 1.0f;
    }
    sim_spawn_unit(sim, 5, 495, 515, TEAM_NONE);  // Venusaur
    sim_spawn_unit(sim, 11, 740, 560, TEAM_NONE); // Machamp

    // Give a few veterans XP so we can verify XP stars & FireRed signature moves immediately!
    for (int i = 0; i < MAX_UNITS; i++) {
        if (!sim->units[i].active) continue;
        if (i % 5 == 0) {
            sim->units[i].xp = 95.0f;
            sim->units[i].level = 3;
        }
        if (i % 13 == 0) {
            sim->units[i].xp = 185.0f;
            sim->units[i].level = 5;
        }
    }

    ui->active_tab = TAB_STARTERS;
    ui->selected_species = 0;
    memset(sim->particles, 0, sizeof(sim->particles));
    sim_rebuild_roster(sim);
}

static void update_and_draw_frame(void) {
    int cur_w = GetScreenWidth();
    int cur_h = GetScreenHeight();
    if (cur_w != g_sim.view_w || cur_h != g_sim.view_h) {
        sim_resize(&g_sim, cur_w, cur_h);
    }

    // Automated visual capture harness (renders crisp reference frames + back-to-back motion frames!)
    if (g_capture_mode) {
        g_ui.hide_cursor = true;
        char path[512];
        if (g_capture_step == 0) {
            setup_showcase_scene(&g_sim, &g_ui);
            g_sim.paused = true;
            g_ui.active_tab = TAB_TERRAIN;
        } else if (g_capture_step == 2) {
            snprintf(path, sizeof(path), "%s/01_paused_terrain_tab.png", g_capture_dir);
            TakeScreenshot(path);
            g_ui.active_tab = TAB_STARTERS;
            g_ui.hovered_slot = 1; // Show Charizard FireRed tooltip!
        } else if (g_capture_step == 4) {
            snprintf(path, sizeof(path), "%s/02_paused_tooltip.png", g_capture_dir);
            TakeScreenshot(path);
            g_ui.hovered_slot = -1;
            g_sim.paused = false; // Unpause and let the FireRed war erupt!
        } else if (g_capture_step >= 5 && g_capture_step <= 95) {
            // Advance real simulation steps cleanly at 60Hz
            sim_update(&g_sim, 1.0f / 60.0f);
            if (g_capture_step == 35) {
                snprintf(path, sizeof(path), "%s/03_battle_mid.png", g_capture_dir);
                TakeScreenshot(path);
            }
            if (g_capture_step == 55) {
                snprintf(path, sizeof(path), "%s/04_battle_frameA.png", g_capture_dir);
                TakeScreenshot(path);
            }
            if (g_capture_step == 56) {
                snprintf(path, sizeof(path), "%s/05_battle_frameB.png", g_capture_dir);
                TakeScreenshot(path);
            }
            if (g_capture_step == 57) {
                snprintf(path, sizeof(path), "%s/06_battle_frameC.png", g_capture_dir);
                TakeScreenshot(path);
            }
            if (g_capture_step == 85) {
                snprintf(path, sizeof(path), "%s/07_battle_intense.png", g_capture_dir);
                TakeScreenshot(path);
            }
        } else if (g_capture_step == 96) {
            // Capture Team Battle mode!
            sim_set_team_battle(&g_sim, true);
            g_ui.team_toggle_anim = 1.0f;
        } else if (g_capture_step == 98) {
            snprintf(path, sizeof(path), "%s/08_team_battle.png", g_capture_dir);
            TakeScreenshot(path);
            g_ui.show_type_chart = true;
        } else if (g_capture_step == 100) {
            snprintf(path, sizeof(path), "%s/09_type_chart.png", g_capture_dir);
            TakeScreenshot(path);
            g_ui.show_type_chart = false;
            // Also populate a realistic Team Battle Victory Modal showcase frame!
            g_sim.tb_elapsed = 14.0f;
            g_sim.tb_winner = TEAM_BLUE;
            g_sim.tb_victory_open = true;
            g_sim.tb_start_total_red = 18;
            g_sim.tb_start_total_blue = 26;
            memset(g_sim.tb_start_red, 0, sizeof(g_sim.tb_start_red));
            memset(g_sim.tb_start_blue, 0, sizeof(g_sim.tb_start_blue));
            g_sim.tb_start_red[0] = 16; g_sim.tb_start_red[1] = 2;
            g_sim.tb_start_blue[2] = 12; g_sim.tb_start_blue[6] = 12; g_sim.tb_start_blue[3] = 1; g_sim.tb_start_blue[27] = 1;
            const int hr[12] = {18, 18, 17, 16, 14, 12, 10, 8, 5, 3, 1, 0};
            const int hb[12] = {26, 26, 25, 24, 22, 20, 19, 18, 16, 15, 14, 14};
            g_sim.tb_hist_len = 12;
            for (int k = 0; k < 12; k++) {
                g_sim.tb_hist_t[k] = (float)k * (14.0f / 11.0f);
                g_sim.tb_hist_red[k] = hr[k];
                g_sim.tb_hist_blue[k] = hb[k];
            }
            g_sim.total_red = 0;
            g_sim.total_blue = 14;
            g_sim.tb_mvp_species = 27; // Mewtwo
            g_sim.tb_mvp_level = 6;
            g_sim.total_ko = 30;
        } else if (g_capture_step == 102) {
            snprintf(path, sizeof(path), "%s/10_victory_modal.png", g_capture_dir);
            TakeScreenshot(path);
            g_capture_step = 9999;
        }
        g_capture_step++;
    } else {
        // Normal interactive update
        ui_update_and_handle(&g_ui, &g_sim);

        Vector2 mp = GetMousePosition();
        bool ldown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        bool rdown = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);

        if ((IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) && !g_ui.mouse_over_ui) {
            g_dragging = true;
            g_last_paint_pos = mp;
            paint_at(mp, rdown);
        } else if ((ldown || rdown) && g_dragging && !g_ui.mouse_over_ui) {
            float dx = mp.x - g_last_paint_pos.x;
            float dy = mp.y - g_last_paint_pos.y;
            float dist = sqrtf(dx * dx + dy * dy);
            float step = fmaxf(12.0f, g_ui.brush_radius * 0.45f);
            if (dist >= step) {
                int steps = (int)(dist / step);
                if (steps > 8) steps = 8;
                for (int s = 1; s <= steps; s++) {
                    float t = (float)s / (float)steps;
                    Vector2 p = {g_last_paint_pos.x + dx * t, g_last_paint_pos.y + dy * t};
                    paint_at(p, rdown);
                }
                g_last_paint_pos = mp;
            }
        }
        if (!ldown && !rdown) g_dragging = false;

        sim_update(&g_sim, GetFrameTime());
    }

    // ==================== RENDER FRAME ====================
    BeginDrawing();
    // Ultra-clean Battle Draw bright warm-white sandbox paper canvas!
    ClearBackground((Color){252, 252, 250, 255});

    // Subtle micro screen-shake camera transform on big FireRed impacts/explosions
    Camera2D cam = {0};
    cam.zoom = 1.0f;
    if (g_sim.screen_shake > 0.1f && !g_sim.paused) {
        cam.offset.x = ((float)(rand() % 100) / 50.0f - 1.0f) * g_sim.screen_shake;
        cam.offset.y = ((float)(rand() % 100) / 50.0f - 1.0f) * g_sim.screen_shake;
    }

    BeginMode2D(cam);
    sim_render(&g_sim, g_ui.font_bold);
    EndMode2D();

    ui_draw(&g_ui, &g_sim);
    EndDrawing();
}

int main(int argc, char **argv) {
    srand((unsigned int)time(NULL));

    int win_w = 1440;
    int win_h = 900;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--capture") == 0 && i + 1 < argc) {
            g_capture_mode = true;
            g_capture_dir = argv[++i];
            srand(42); // Deterministic capture for clean A/B visual iteration!
        }
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(win_w, win_h, "POKE WAR — FireRed Battle Draw");
    SetTargetFPS(60);

    if (!g_capture_mode) {
        audio_init();
    }

    species_load_sprites("assets/sprites");
    sim_init(&g_sim, GetScreenWidth(), GetScreenHeight());
    ui_init(&g_ui, "assets/fonts");

    // Pre-populate a small welcoming starter duel on first load?
    // Wait: Battle Draw opens to a clean canvas OR a fun starter preview!
    // Let's open to a crisp clean canvas (just like neil.fun/battle-draw) with a subtle gentle prompt
    // ONLY when 0 units are placed: "Click & drag to paint Pokemon, then press Space or Play!"
    // (Wait: let's add that subtle empty-canvas hint in ui.c if unit_count == 0 & prop_count == 0!)

#if defined(PLATFORM_WEB)
    emscripten_set_main_loop(update_and_draw_frame, 0, 1);
#else
    while (!WindowShouldClose()) {
        update_and_draw_frame();
        if (g_capture_mode && g_capture_step > 500) break;
    }
#endif

    ui_unload(&g_ui);
    sim_shutdown(&g_sim);
    species_unload_sprites();
    if (!g_capture_mode) audio_shutdown();
    CloseWindow();
    return 0;
}
