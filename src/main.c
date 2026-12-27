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
static bool g_panning = false;
static Vector2 g_last_paint_world = {0};
static Vector2 g_last_pan_screen = {0};
static float g_dpr = 1.0f;
#if defined(PLATFORM_WEB)
static int g_phys_w = 0;
static int g_phys_h = 0;
#endif

static bool g_capture_mode = false;
static int g_capture_step = 0;
static const char *g_capture_dir = NULL;

static void sync_viewport_and_dpr(void) {
#if defined(PLATFORM_WEB)
    int css_w = EM_ASM_INT({ return Math.max(320, window.innerWidth | 0); });
    int css_h = EM_ASM_INT({ return Math.max(240, window.innerHeight | 0); });
    float dpr = (float)EM_ASM_DOUBLE({ return Math.min(Math.max(window.devicePixelRatio || 1, 1), 2); });
    int phys_w = (int)roundf((float)css_w * dpr);
    int phys_h = (int)roundf((float)css_h * dpr);
    if (phys_w != g_phys_w || phys_h != g_phys_h || css_w != g_sim.view_w || css_h != g_sim.view_h) {
        if (phys_w != g_phys_w || phys_h != g_phys_h) {
            SetWindowSize(phys_w, phys_h);
            g_phys_w = phys_w;
            g_phys_h = phys_h;
        }
        EM_ASM({
            var c = document.getElementById('canvas');
            if (c) {
                c.style.width = $0 + 'px';
                c.style.height = $1 + 'px';
            }
        }, css_w, css_h);
    }
    g_dpr = dpr;
    if (css_w != g_sim.view_w || css_h != g_sim.view_h) {
        sim_resize(&g_sim, css_w, css_h);
    }
#else
    g_dpr = 1.0f;
    int cur_w = GetScreenWidth();
    int cur_h = GetScreenHeight();
    if (cur_w != g_sim.view_w || cur_h != g_sim.view_h) {
        sim_resize(&g_sim, cur_w, cur_h);
    }
#endif
}

static void paint_at_world(Vector2 wpos, bool right_drag) {
    float world_r = g_ui.brush_radius / fmaxf(g_sim.cam_zoom, 0.35f);
    if (right_drag || g_ui.eraser_mode) {
        sim_erase(&g_sim, wpos.x, wpos.y, world_r);
    } else if (g_ui.active_tab == TAB_TERRAIN) {
        terrain_paint(&g_sim.terrain, g_ui.selected_terrain, wpos.x, wpos.y, world_r);
        audio_play(SFX_PLACE, 0.10f);
    } else {
        sim_paint_units(&g_sim, g_ui.selected_species, wpos.x, wpos.y, world_r);
    }
}

static void setup_showcase_scene(BattleSim *sim, UiState *ui) {
    sim_clear(sim);
    sim_reset_camera(sim);
    sim->paused = true;
    sim->team_battle = false;

    // Offset around center of the expanded 3072x1920 Kanto arena so 1.0x view matches cleanly!
    float ox = WORLD_W * 0.5f - 720.0f;
    float oy = WORLD_H * 0.5f - 450.0f;

    // 1. Scenic Kanto terrain
    terrain_paint(&sim->terrain, TERRAIN_TOOL_WATER, ox + 690, oy + 250, 68);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_WATER, ox + 745, oy + 275, 58);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_WATER, ox + 645, oy + 285, 52);

    terrain_paint(&sim->terrain, TERRAIN_TOOL_GRASS, ox + 310, oy + 560, 74);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_GRASS, ox + 385, oy + 590, 64);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TREE,  ox + 265, oy + 515, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TREE,  ox + 325, oy + 485, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TREE,  ox + 405, oy + 520, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TREE,  ox + 295, oy + 610, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_BERRY, ox + 445, oy + 565, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_BERRY, ox + 775, oy + 360, 16);

    terrain_paint(&sim->terrain, TERRAIN_TOOL_ICE,   ox + 980, oy + 235, 56);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_ICE,   ox + 1045,oy + 255, 48);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_LAVA,  ox + 820, oy + 560, 54);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_LAVA,  ox + 875, oy + 580, 44);

    terrain_paint(&sim->terrain, TERRAIN_TOOL_WALL,  ox + 560, oy + 380, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_WALL,  ox + 560, oy + 422, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_WALL,  ox + 565, oy + 464, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TRAP,  ox + 650, oy + 440, 16);
    terrain_paint(&sim->terrain, TERRAIN_TOOL_TRAP,  ox + 695, oy + 455, 16);

    // 2. Organic staggered Kanto formations
    for (int i = 0; i < 16; i++) {
        float jx = ((float)(rand() % 21) - 10.0f);
        float jy = ((float)(rand() % 19) - 9.0f);
        int idx = sim_spawn_unit(sim, 0, ox + 225.0f + (i % 4) * 36.0f + ((i / 4) & 1) * 14.0f + jx,
                                         oy + 252.0f + (i / 4) * 38.0f + jy, TEAM_NONE);
        if (idx >= 0) sim->units[idx].facing_x = 1.0f;
    }
    sim_spawn_unit(sim, 1, ox + 385, oy + 305, TEAM_NONE);
    sim_spawn_unit(sim, 1, ox + 365, oy + 375, TEAM_NONE);

    for (int i = 0; i < 12; i++) {
        float jx = ((float)(rand() % 19) - 9.0f);
        float jy = ((float)(rand() % 17) - 8.0f);
        int idx = sim_spawn_unit(sim, 2, ox + 648.0f + (i % 4) * 36.0f + ((i / 4) & 1) * 12.0f + jx,
                                         oy + 212.0f + (i / 4) * 35.0f + jy, TEAM_NONE);
        if (idx >= 0) sim->units[idx].facing_x = (i % 3 == 0) ? 1.0f : -1.0f;
    }
    sim_spawn_unit(sim, 3,  ox + 768, oy + 298, TEAM_NONE);
    sim_spawn_unit(sim, 18, ox + 692, oy + 276, TEAM_NONE);

    for (int i = 0; i < 12; i++) {
        float jx = ((float)(rand() % 21) - 10.0f);
        float jy = ((float)(rand() % 19) - 9.0f);
        int idx = sim_spawn_unit(sim, 6, ox + 1005.0f + (i % 4) * 38.0f + ((i / 4) & 1) * 14.0f + jx,
                                         oy + 392.0f + (i / 4) * 38.0f + jy, TEAM_NONE);
        if (idx >= 0) sim->units[idx].facing_x = -1.0f;
    }
    sim_spawn_unit(sim, 16, ox + 1068, oy + 255, TEAM_NONE);
    sim_spawn_unit(sim, 27, ox + 1142, oy + 312, TEAM_NONE);
    sim_spawn_unit(sim, 17, ox + 938,  oy + 498, TEAM_NONE);

    for (int i = 0; i < 10; i++) {
        float jx = ((float)(rand() % 19) - 9.0f);
        float jy = ((float)(rand() % 17) - 8.0f);
        int idx = sim_spawn_unit(sim, 4, ox + 432.0f + (i % 5) * 34.0f + ((i / 5) & 1) * 12.0f + jx,
                                         oy + 548.0f + (i / 5) * 36.0f + jy, TEAM_NONE);
        if (idx >= 0) sim->units[idx].facing_x = 1.0f;
    }
    sim_spawn_unit(sim, 5,  ox + 495, oy + 515, TEAM_NONE);
    sim_spawn_unit(sim, 11, ox + 740, oy + 560, TEAM_NONE);

    for (int i = 0; i < sim->unit_count; i++) {
        if (i % 5 == 0)  { sim->units[i].xp = 95.0f;  sim->units[i].level = 3; }
        if (i % 13 == 0) { sim->units[i].xp = 185.0f; sim->units[i].level = 5; }
    }

    ui->active_tab = TAB_STARTERS;
    ui->selected_species = 0;
    memset(sim->particles, 0, sizeof(sim->particles));
    sim_rebuild_roster(sim);
}

static void update_and_draw_frame(void) {
    sync_viewport_and_dpr();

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
            g_sim.paused = false;
        } else if (g_capture_step >= 3 && g_capture_step <= 45) {
            sim_update(&g_sim, 1.0f / 60.0f);
            if (g_capture_step == 35) {
                snprintf(path, sizeof(path), "%s/02_standard_battle.png", g_capture_dir);
                TakeScreenshot(path);
            }
        } else if (g_capture_step == 46) {
            // HECKSWARM MEGA-SWARM STRESS TEST & VISUAL CAPTURE: 2,500+ Pokemon Domino Bowling Battle!
            sim_clear(&g_sim);
            sim_set_team_battle(&g_sim, true);
            g_ui.team_toggle_anim = 1.0f;
            // Paint central terrain features across the wide arena
            terrain_paint(&g_sim.terrain, TERRAIN_TOOL_WATER, WORLD_W * 0.5f, WORLD_H * 0.5f - 280, 140);
            terrain_paint(&g_sim.terrain, TERRAIN_TOOL_LAVA,  WORLD_W * 0.5f, WORLD_H * 0.5f + 290, 125);
            terrain_paint(&g_sim.terrain, TERRAIN_TOOL_GRASS, WORLD_W * 0.5f - 480, WORLD_H * 0.5f + 160, 160);
            terrain_paint(&g_sim.terrain, TERRAIN_TOOL_ICE,   WORLD_W * 0.5f + 480, WORLD_H * 0.5f - 180, 140);
            for (int t = 0; t < 10; t++) {
                terrain_paint(&g_sim.terrain, TERRAIN_TOOL_TREE, WORLD_W * 0.5f - 540 + (t % 5) * 65,
                              WORLD_H * 0.5f + 120 + (t / 5) * 90, 16);
                terrain_paint(&g_sim.terrain, TERRAIN_TOOL_TRAP, WORLD_W * 0.5f + ((t % 2) ? 45 : -45),
                              WORLD_H * 0.5f - 150 + t * 34, 16);
            }
            sim_swarm_surge(&g_sim, 2400);
            g_sim.cam_zoom = 0.50f;
            g_sim.target_zoom = 0.50f;
            sim_toggle_pause(&g_sim); // Start massive Team Battle!
        } else if (g_capture_step >= 47 && g_capture_step <= 115) {
            double t0 = GetTime();
            sim_update(&g_sim, 1.0f / 60.0f);
            double ms = (GetTime() - t0) * 1000.0;
            if (g_capture_step == 90) {
                printf("BENCHMARK: %d units | %d active sectors | %d workers | %.2f ms/step | Domino KOs: %d\n",
                       g_sim.unit_count, g_sim.active_sectors, g_sim.worker_threads, ms, g_sim.bowling_kills);
                snprintf(path, sizeof(path), "%s/03_heckswarm_2400_frameA.png", g_capture_dir);
                TakeScreenshot(path);
            }
            if (g_capture_step == 91) {
                snprintf(path, sizeof(path), "%s/04_heckswarm_2400_frameB.png", g_capture_dir);
                TakeScreenshot(path);
            }
            if (g_capture_step == 112) {
                printf("BENCHMARK_LATE: %d units | Domino KOs: %d | Total KOs: %d | %.2f ms/step\n",
                       g_sim.unit_count, g_sim.bowling_kills, g_sim.total_ko, ms);
                snprintf(path, sizeof(path), "%s/05_heckswarm_domino_clash.png", g_capture_dir);
                TakeScreenshot(path);
                g_capture_step = 9999;
            }
        }
        g_capture_step++;
    } else {
        ui_update_and_handle(&g_ui, &g_sim);

        Vector2 mp = ui_get_mouse();
        Vector2 wmp = sim_screen_to_world(&g_sim, mp);

        // Middle-mouse drag camera panning!
        if (IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE)) {
            g_panning = true;
            g_last_pan_screen = mp;
        } else if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE) && g_panning) {
            float dx = (g_last_pan_screen.x - mp.x) / fmaxf(g_sim.cam_zoom, 0.25f);
            float dy = (g_last_pan_screen.y - mp.y) / fmaxf(g_sim.cam_zoom, 0.25f);
            sim_pan_camera(&g_sim, dx, dy);
            g_last_pan_screen = mp;
        }
        if (!IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) g_panning = false;

        bool ldown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        bool rdown = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);

        if ((IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) && !g_ui.mouse_over_ui) {
            g_dragging = true;
            g_last_paint_world = wmp;
            paint_at_world(wmp, rdown);
        } else if ((ldown || rdown) && g_dragging && !g_ui.mouse_over_ui) {
            float dx = wmp.x - g_last_paint_world.x;
            float dy = wmp.y - g_last_paint_world.y;
            float dist = sqrtf(dx * dx + dy * dy);
            float world_r = g_ui.brush_radius / fmaxf(g_sim.cam_zoom, 0.35f);
            float step = fmaxf(12.0f, world_r * 0.45f);
            if (dist >= step) {
                int steps = (int)(dist / step);
                if (steps > 10) steps = 10;
                for (int s = 1; s <= steps; s++) {
                    float t = (float)s / (float)steps;
                    Vector2 p = {g_last_paint_world.x + dx * t, g_last_paint_world.y + dy * t};
                    paint_at_world(p, rdown);
                }
                g_last_paint_world = wmp;
            }
        }
        if (!ldown && !rdown) g_dragging = false;

        sim_update(&g_sim, GetFrameTime());
    }

    BeginDrawing();
    ClearBackground((Color){252, 252, 250, 255});

    Camera2D cam = sim_get_camera(&g_sim);
    cam.offset.x *= g_dpr;
    cam.offset.y *= g_dpr;
    cam.zoom *= g_dpr;
    if (g_sim.screen_shake > 0.1f && !g_sim.paused) {
        cam.offset.x += ((float)(rand() % 100) / 50.0f - 1.0f) * g_sim.screen_shake * g_dpr;
        cam.offset.y += ((float)(rand() % 100) / 50.0f - 1.0f) * g_sim.screen_shake * g_dpr;
    }

    BeginMode2D(cam);
    sim_render(&g_sim, g_ui.font_bold);
    EndMode2D();

    if (g_dpr > 1.01f) {
        Camera2D ui_cam = {0};
        ui_cam.zoom = g_dpr;
        BeginMode2D(ui_cam);
        ui_draw(&g_ui, &g_sim);
        EndMode2D();
    } else {
        ui_draw(&g_ui, &g_sim);
    }
    EndDrawing();
}

int main(int argc, char **argv) {
    srand((unsigned int)time(NULL));

    int win_w = 1440;
    int win_h = 900;
    int init_w = win_w;
    int init_h = win_h;

#if defined(PLATFORM_WEB)
    win_w = EM_ASM_INT({ return Math.max(320, window.innerWidth | 0); });
    win_h = EM_ASM_INT({ return Math.max(240, window.innerHeight | 0); });
    g_dpr = (float)EM_ASM_DOUBLE({ return Math.min(Math.max(window.devicePixelRatio || 1, 1), 2); });
    init_w = (int)roundf((float)win_w * g_dpr);
    init_h = (int)roundf((float)win_h * g_dpr);
#endif

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--capture") == 0 && i + 1 < argc) {
            g_capture_mode = true;
            g_capture_dir = argv[++i];
            srand(42);
        }
    }

#if defined(PLATFORM_WEB)
    // On Web, we manage Retina DPR & window resizing explicitly in sync_viewport_and_dpr().
    // Leaving FLAG_WINDOW_RESIZABLE / FLAG_WINDOW_HIGHDPI off avoids rcore_web.c overriding
    // SetupViewport() or halving CORE.Window.screen.width to a 1x quadrant.
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(init_w, init_h, "POKE WAR — FireRed Battle Draw");
    g_phys_w = init_w;
    g_phys_h = init_h;
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIGHDPI);
    InitWindow(init_w, init_h, "POKE WAR — FireRed Battle Draw");
#endif
    SetTargetFPS(60);

#if defined(PLATFORM_WEB)
    EM_ASM({
        var c = document.getElementById('canvas');
        if (c) {
            c.style.width = $0 + 'px';
            c.style.height = $1 + 'px';
        }
    }, win_w, win_h);
#endif

    if (!g_capture_mode) {
        audio_init();
    }

    species_load_sprites("assets/sprites");
    sim_init(&g_sim, win_w, win_h);
    ui_init(&g_ui, "assets/fonts");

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
