#ifndef POKE_SIM_H
#define POKE_SIM_H

#include "species.h"
#include "terrain.h"
#include "raylib.h"
#include <stdbool.h>

#define MAX_UNITS 600
#define MAX_PROJ 640
#define MAX_BEAMS 96
#define MAX_RINGS 96
#define MAX_PARTICLES 2400
#define MAX_FLOATERS 128

typedef enum {
    TEAM_NONE = 0, // Free-for-all (same species cooperate, different species fight)
    TEAM_RED  = 1,
    TEAM_BLUE = 2
} TeamId;

typedef struct {
    bool active;
    bool fainting;
    int species_id;        // Original species (used for roster count)
    int display_species;   // May differ for transformed Ditto!
    bool is_ditto_copy;
    TeamId team;

    float x, y;
    float vx, vy;
    float kb_vx, kb_vy;    // Knockback velocity
    float lunge_x, lunge_y;
    float facing_x;        // +1 right, -1 left
    float hop_phase;
    float anim_timer;

    float hp, max_hp;
    float xp;
    int level;
    float attack_cd;
    float hit_flash;
    float faint_timer;
    float nap_timer;       // Snorlax idle nap heal
    float ripple_timer;

    StatusEffect status;
    float status_timer;
    float status_tick;

    int last_move_idx;
    float move_banner_timer;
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
    int hit_mask_seed;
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

#define MAX_HISTORY 256

typedef struct {
    int view_w, view_h;
    float time;
    bool paused;
    bool team_battle;

    float screen_shake;
    float floater_cd;

    TerrainWorld terrain;
    Unit units[MAX_UNITS];
    int unit_count;

    Projectile projs[MAX_PROJ];
    BeamVfx beams[MAX_BEAMS];
    RingVfx rings[MAX_RINGS];
    Particle particles[MAX_PARTICLES];
    Floater floaters[MAX_FLOATERS];

    // Live roster stats sorted by count descending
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

int sim_spawn_unit(BattleSim *sim, int species_id, float x, float y, TeamId team);
void sim_paint_units(BattleSim *sim, int species_id, float wx, float wy, float brush_radius);
void sim_erase(BattleSim *sim, float wx, float wy, float brush_radius);

void sim_update(BattleSim *sim, float dt);
void sim_render(BattleSim *sim, Font ui_font);

void sim_rebuild_roster(BattleSim *sim);
void sim_set_team_battle(BattleSim *sim, bool enabled);
void sim_toggle_pause(BattleSim *sim);

#endif
