#ifndef POKE_SIM_H
#define POKE_SIM_H

#include "species.h"
#include "terrain.h"
#include "raylib.h"
#include <stdbool.h>
#include <stdint.h>

// Heckswarm-scale capacities (16,384 simultaneous Pokemon!)
#define MAX_UNITS 16384
#define MAX_PROJ 2048
#define MAX_BEAMS 256
#define MAX_RINGS 256
#define MAX_PARTICLES 6000
#define MAX_FLOATERS 160
#define MAX_HISTORY 256

// Linked-list Spatial Hash Grid (32px cells over 3072x1920 world)
#define HASH_CELL 32
#define HASH_W (WORLD_W / HASH_CELL)
#define HASH_H (WORLD_H / HASH_CELL)
#define HASH_CELLS (HASH_W * HASH_H)

// Causal Macro Sectors (192px sectors: 16x10 = 160 sectors)
#define SECTOR_SIZE 192
#define SECTOR_W (WORLD_W / SECTOR_SIZE)
#define SECTOR_H (WORLD_H / SECTOR_SIZE)
#define SECTOR_COUNT (SECTOR_W * SECTOR_H)
#define SECTOR_FLOW 0
#define SECTOR_ACTIVE 1

typedef enum {
    TEAM_NONE = 0,
    TEAM_RED  = 1,
    TEAM_BLUE = 2
} TeamId;

typedef struct {
    bool fainting;
    bool launched;         // Heckswarm STATE_LAUNCHED: tumbling domino bowling projectile!
    bool is_ditto_copy;
    uint8_t species_id;    // Original species (roster count)
    uint8_t display_species;
    uint8_t team;
    uint8_t status;
    uint8_t level;
    int8_t flank_dir;      // +1 / -1 macro flow pincer swirl

    float x, y;
    float vx, vy;
    float kb_vx, kb_vy;
    float lunge_x, lunge_y;
    float facing_x;
    float hop_phase;
    float spin_angle;      // Tumbling spin during STATE_LAUNCHED domino bowling!

    float hp, max_hp;
    float xp;
    float attack_cd;
    float hit_flash;
    float faint_timer;
    float nap_timer;
    float ripple_timer;
    float status_timer;
    float status_tick;
    float launch_timer;

    int32_t launch_attacker;
    uint32_t bowl_hit_tick;
} Unit;

typedef struct {
    bool active;
    int owner_idx;
    int owner_species;
    TeamId owner_team;
    PokeType type;
    MoveStyle style;
    bool is_fire_blast;

    float x, y;
    float vx, vy;
    float power;
    float radius;
    float knockback;
    float life, max_life;
    StatusEffect status;
    float status_chance;
    float spin;
    bool piercing;
} Projectile;

typedef struct {
    bool active;
    float x0, y0, x1, y1;
    PokeType type;
    float width;
    float life, max_life;
    bool is_lightning;
    int seed;
} BeamVfx;

typedef struct {
    bool active;
    float x, y;
    float radius, max_radius;
    PokeType type;
    float life, max_life;
    bool filled;
} RingVfx;

typedef struct {
    bool active;
    float x, y;
    float vx, vy;
    float size;
    float life, max_life;
    Color col;
    float gravity;
    bool is_ring;
} Particle;

typedef struct {
    bool active;
    float x, y;
    float vy;
    float life, max_life;
    char text[28];
    Color col;
    float scale;
} Floater;

typedef struct {
    int species_id;
    int count;
    int red_count;
    int blue_count;
} RosterEntry;

typedef struct {
    int view_w, view_h;
    float time;
    uint32_t tick_id;
    bool paused;
    bool team_battle;

    // Tactical Camera (Pan + Smooth Zoom like Heckswarm!)
    float cam_x, cam_y;
    float cam_zoom;
    float target_zoom;
    float screen_shake;
    float floater_cd;

    TerrainWorld terrain;

    // Compact SoA-friendly active unit pool [0 .. unit_count - 1]
    Unit units[MAX_UNITS];
    int unit_count;

    // O(1) Linked-List Spatial Hash (zero bucket overflow!)
    int32_t grid_head[HASH_CELLS];
    int32_t grid_next[MAX_UNITS];

    // Causal Macro Sectors (Flow vs Active Combat + Faction Centroids)
    uint8_t sector_mode[SECTOR_COUNT];
    uint8_t sector_launched[SECTOR_COUNT];
    uint32_t sector_species_mask[SECTOR_COUNT];
    int32_t sector_count[SECTOR_COUNT];
    int32_t sector_red[SECTOR_COUNT];
    int32_t sector_blue[SECTOR_COUNT];
    float sector_cx[SECTOR_COUNT];
    float sector_cy[SECTOR_COUNT];
    int active_sectors;

    // Live Heckswarm-style Domino Bowling & Scale Telemetry
    int bowling_kills;
    int bowling_combo;
    float bowling_combo_timer;
    int peak_units;
    int worker_threads;

    Projectile projs[MAX_PROJ];
    int proj_cursor;
    BeamVfx beams[MAX_BEAMS];
    RingVfx rings[MAX_RINGS];
    Particle particles[MAX_PARTICLES];
    int particle_cursor;
    Floater floaters[MAX_FLOATERS];

    RosterEntry roster[MAX_SPECIES];
    int roster_len;
    int total_red;
    int total_blue;
    int total_ko;

    // Team Battle live stats & Victory Modal history
    bool tb_running;
    float tb_elapsed;
    float tb_sample_timer;
    int tb_start_red[MAX_SPECIES];
    int tb_start_blue[MAX_SPECIES];
    int tb_start_total_red;
    int tb_start_total_blue;
    float tb_hist_t[MAX_HISTORY];
    int tb_hist_red[MAX_HISTORY];
    int tb_hist_blue[MAX_HISTORY];
    int tb_hist_len;
    TeamId tb_winner;
    bool tb_victory_open;
    float tb_victory_delay;
    int tb_mvp_species;
    int tb_mvp_level;
} BattleSim;

void sim_init(BattleSim *sim, int view_w, int view_h);
void sim_resize(BattleSim *sim, int view_w, int view_h);
void sim_clear(BattleSim *sim);
void sim_shutdown(BattleSim *sim);

Camera2D sim_get_camera(const BattleSim *sim);
Vector2 sim_screen_to_world(const BattleSim *sim, Vector2 screen_pos);
void sim_set_zoom(BattleSim *sim, float new_zoom);
void sim_pan_camera(BattleSim *sim, float dx_world, float dy_world);
void sim_reset_camera(BattleSim *sim);

int sim_spawn_unit(BattleSim *sim, int species_id, float x, float y, TeamId team);
void sim_paint_units(BattleSim *sim, int species_id, float wx, float wy, float brush_radius);
void sim_erase(BattleSim *sim, float wx, float wy, float brush_radius);
void sim_swarm_surge(BattleSim *sim, int count);

void sim_update(BattleSim *sim, float dt);
void sim_render(BattleSim *sim, Font ui_font);

void sim_rebuild_roster(BattleSim *sim);
void sim_set_team_battle(BattleSim *sim, bool enabled);
void sim_toggle_pause(BattleSim *sim);

#endif
