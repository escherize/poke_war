#include "sim.h"
#include "audio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(PLATFORM_WEB)
#include <pthread.h>
#define USE_PTHREADS 1
#define MAX_WORKERS 6
#else
#define USE_PTHREADS 0
#define MAX_WORKERS 1
#endif

// Fast thread-local xorshift32 RNG (non-deterministic speedup, zero lock contention!)
static inline uint32_t xorshift32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static inline float rng01(uint32_t *s) {
    return (float)(xorshift32(s) & 0xFFFFu) * (1.0f / 65535.0f);
}

static inline float frand01(void) {
    return (float)rand() / (float)RAND_MAX;
}

static inline float frand_range(float a, float b) {
    return a + (b - a) * frand01();
}

static inline float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static inline int clampi(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

// ==================== CAMERA HELPERS ====================

Camera2D sim_get_camera(const BattleSim *sim) {
    Camera2D cam = {0};
    cam.offset = (Vector2){sim->view_w * 0.5f, sim->view_h * 0.5f};
    cam.target = (Vector2){sim->cam_x, sim->cam_y};
    cam.zoom = sim->cam_zoom;
    return cam;
}

Vector2 sim_screen_to_world(const BattleSim *sim, Vector2 screen_pos) {
    float z = fmaxf(sim->cam_zoom, 0.1f);
    return (Vector2){
        (screen_pos.x - sim->view_w * 0.5f) / z + sim->cam_x,
        (screen_pos.y - sim->view_h * 0.5f) / z + sim->cam_y
    };
}

void sim_set_zoom(BattleSim *sim, float new_zoom) {
    sim->target_zoom = clampf(new_zoom, 0.36f, 1.55f);
}

void sim_pan_camera(BattleSim *sim, float dx_world, float dy_world) {
    sim->cam_x = clampf(sim->cam_x + dx_world, 180.0f, (float)WORLD_W - 180.0f);
    sim->cam_y = clampf(sim->cam_y + dy_world, 140.0f, (float)WORLD_H - 140.0f);
}

void sim_reset_camera(BattleSim *sim) {
    sim->cam_x = WORLD_W * 0.5f;
    sim->cam_y = WORLD_H * 0.5f;
    sim->cam_zoom = 1.0f;
    sim->target_zoom = 1.0f;
}

// ==================== VFX SPAWNERS ====================

static void spawn_particle(BattleSim *sim, float x, float y, float vx, float vy,
                           float size, float life, Color col, float gravity, bool is_ring) {
    int idx = sim->particle_cursor;
    sim->particle_cursor = (sim->particle_cursor + 1) % MAX_PARTICLES;
    Particle *p = &sim->particles[idx];
    p->active = true;
    p->x = x; p->y = y;
    p->vx = vx; p->vy = vy;
    p->size = size;
    p->life = life; p->max_life = life;
    p->col = col;
    p->gravity = gravity;
    p->is_ring = is_ring;
}

static void spawn_burst(BattleSim *sim, float x, float y, Color col, int count, float speed, float size) {
    // Gracefully scale particle bursts during 5,000+ Pokemon megawars so frame rate stays locked at 60!
    if (sim->unit_count > 3000 && count > 4) count = (count + 1) / 2;
    for (int i = 0; i < count; i++) {
        float ang = frand_range(0.0f, 6.283185f);
        float sp = frand_range(speed * 0.35f, speed);
        spawn_particle(sim, x, y, cosf(ang) * sp, sinf(ang) * sp - 18.0f,
                       frand_range(size * 0.65f, size * 1.25f),
                       frand_range(0.20f, 0.48f), col, 90.0f, false);
    }
}

static void spawn_ring(BattleSim *sim, float x, float y, float max_r, PokeType type, float life, bool filled) {
    for (int i = 0; i < MAX_RINGS; i++) {
        if (!sim->rings[i].active) {
            RingVfx *r = &sim->rings[i];
            r->active = true;
            r->x = x; r->y = y;
            r->radius = 6.0f;
            r->max_radius = max_r;
            r->type = type;
            r->life = life; r->max_life = life;
            r->filled = filled;
            return;
        }
    }
}

static void spawn_beam(BattleSim *sim, float x0, float y0, float x1, float y1,
                       PokeType type, float width, float life, bool is_lightning) {
    for (int i = 0; i < MAX_BEAMS; i++) {
        if (!sim->beams[i].active) {
            BeamVfx *b = &sim->beams[i];
            b->active = true;
            b->x0 = x0; b->y0 = y0;
            b->x1 = x1; b->y1 = y1;
            b->type = type;
            b->width = width;
            b->life = life; b->max_life = life;
            b->is_lightning = is_lightning;
            b->seed = rand();
            return;
        }
    }
}

static void spawn_floater(BattleSim *sim, float x, float y, const char *text, Color col, float scale, bool priority) {
    if (!priority && sim->floater_cd > 0.0f) return;
    if (!priority) sim->floater_cd = (sim->unit_count > 1000) ? 0.14f : 0.08f;

    for (int i = 0; i < MAX_FLOATERS; i++) {
        if (!sim->floaters[i].active) {
            Floater *f = &sim->floaters[i];
            f->active = true;
            f->x = x + frand_range(-10.0f, 10.0f);
            f->y = y;
            f->vy = -34.0f;
            f->life = 0.85f;
            f->max_life = 0.85f;
            snprintf(f->text, sizeof(f->text), "%s", text);
            f->col = col;
            f->scale = scale;
            return;
        }
    }
}

static inline bool are_enemies(const BattleSim *sim, const Unit *a, const Unit *b) {
    if (sim->team_battle) return a->team != b->team;
    return a->species_id != b->species_id;
}

// ==================== XP, DAMAGE & DOMINO BOWLING ====================

static void grant_xp(BattleSim *sim, Unit *u, float amount) {
    if (!u || u->fainting || amount <= 0.0f) return;
    u->xp += amount;
    int new_lv = 1;
    if (u->xp >= 400) new_lv = 8;
    else if (u->xp >= 300) new_lv = 7;
    else if (u->xp >= 220) new_lv = 6;
    else if (u->xp >= 160) new_lv = 5;
    else if (u->xp >= 120) new_lv = 4;
    else if (u->xp >= 75)  new_lv = 3;
    else if (u->xp >= 25)  new_lv = 2;

    if (new_lv > (int)u->level) {
        u->level = (uint8_t)new_lv;
        const SpeciesDef *sp = &SPECIES[u->display_species];
        float new_max = sp->max_hp * (1.0f + (u->level - 1) * 0.08f);
        u->hp += (new_max - u->max_hp) + sp->max_hp * 0.08f;
        u->max_hp = new_max;
        if (u->hp > u->max_hp) u->hp = u->max_hp;

        spawn_burst(sim, u->x, u->y - 20.0f, (Color){255, 214, 52, 255}, 7, 85.0f, 3.8f);
        char buf[16];
        snprintf(buf, sizeof(buf), "LV %d!", u->level);
        spawn_floater(sim, u->x, u->y - 36.0f, buf, (Color){212, 128, 10, 255}, 1.05f, false);
        audio_play(SFX_LEVEL_UP, 0.06f);
    }
}

static void launch_unit_bowling(BattleSim *sim, Unit *v, int attacker_idx, float vx, float vy) {
    v->launched = true;
    v->launch_timer = 0.68f;
    v->launch_attacker = attacker_idx;
    v->kb_vx = vx;
    v->kb_vy = vy;
    // Mark sector as carrying an active domino wave so Causal Scheduler keeps it ACTIVE!
    int sx = clampi((int)(v->x / SECTOR_SIZE), 0, SECTOR_W - 1);
    int sy = clampi((int)(v->y / SECTOR_SIZE), 0, SECTOR_H - 1);
    sim->sector_launched[sy * SECTOR_W + sx] = 1;
}

static void apply_damage(BattleSim *sim, int attacker_idx, int victim_idx,
                         PokeType move_type, float move_power, float knockback,
                         float dir_x, float dir_y, StatusEffect status, float status_chance) {
    if (victim_idx < 0 || victim_idx >= sim->unit_count) return;
    Unit *v = &sim->units[victim_idx];
    if (v->fainting) return;

    Unit *a = (attacker_idx >= 0 && attacker_idx < sim->unit_count) ? &sim->units[attacker_idx] : NULL;
    const SpeciesDef *vsp = &SPECIES[v->display_species];
    const SpeciesDef *asp = a ? &SPECIES[a->display_species] : NULL;

    // 1. Authentic Gen-III Pokemon FireRed Element Chart Multiplier!
    float mult = poke_type_multiplier(move_type, vsp->type1, vsp->type2);
    if (mult <= 0.001f) {
        spawn_ring(sim, v->x, v->y - 16.0f, 22.0f, TYPE_NORMAL, 0.25f, false);
        spawn_floater(sim, v->x, v->y - 34.0f, "IMMUNE", (Color){128, 136, 152, 255}, 0.9f, false);
        audio_play(SFX_HIT_IMMUNE, 0.08f);
        return;
    }

    // 2. STAB (1.5x) & Terrain Synergy
    float stab = (asp && (move_type == asp->type1 || move_type == asp->type2)) ? 1.5f : 1.0f;
    float terrain_mult = 1.0f;
    if (a) {
        SurfaceType asurf = terrain_surface_at(&sim->terrain, a->x, a->y);
        if (asurf == SURF_WATER && move_type == TYPE_WATER) terrain_mult = 1.25f;
        if (asurf == SURF_LAVA  && move_type == TYPE_FIRE)  terrain_mult = 1.28f;
        if (asurf == SURF_GRASS && move_type == TYPE_GRASS) terrain_mult = 1.20f;
        if (asurf == SURF_ICE   && move_type == TYPE_ICE)   terrain_mult = 1.22f;
    }
    if (terrain_surface_at(&sim->terrain, v->x, v->y) == SURF_WATER && move_type == TYPE_ELECTRIC) {
        terrain_mult *= 1.35f;
    }

    float atk = asp ? asp->attack * (1.0f + (a->level - 1) * 0.07f) : 22.0f;
    float def = vsp->defense * (1.0f + (v->level - 1) * 0.05f);
    if (a && a->status == STATUS_BURN) atk *= 0.80f;

    float ratio = powf(atk / fmaxf(def, 6.0f), 0.62f);
    float dmg = move_power * ratio * stab * mult * terrain_mult * frand_range(0.92f, 1.08f);
    bool crit = (frand01() < 0.06f);
    if (crit) dmg *= 1.55f;
    if (dmg < 1.5f) dmg = 1.5f;

    v->hp -= dmg;
    v->hit_flash = 1.0f;
    v->nap_timer = 0.0f;

    // Knockback + HECKSWARM DOMINO BOWLING LAUNCH!
    float kb_scale = (mult >= 2.0f) ? 1.42f : (mult < 1.0f ? 0.65f : 1.0f);
    float kb = (knockback * kb_scale) / fmaxf(vsp->mass, 0.6f);
    v->kb_vx += dir_x * kb;
    v->kb_vy += dir_y * kb;

    // Heavy blows & Super-Effective slams launch the Pokemon tumbling backward as a Domino Bowling ball!
    float kb_spd2 = v->kb_vx * v->kb_vx + v->kb_vy * v->kb_vy;
    if (kb_spd2 > 225.0f * 225.0f) {
        launch_unit_bowling(sim, v, attacker_idx, v->kb_vx * 1.25f, v->kb_vy * 1.25f);
    }

    // Status infliction with FireRed immunities
    if (status != STATUS_NONE && status_chance > 0.0f && v->status == STATUS_NONE) {
        bool status_immune =
            (status == STATUS_BURN && (vsp->type1 == TYPE_FIRE || vsp->type2 == TYPE_FIRE)) ||
            (status == STATUS_FREEZE && (vsp->type1 == TYPE_ICE || vsp->type2 == TYPE_ICE)) ||
            (status == STATUS_PARALYZE && (vsp->type1 == TYPE_ELECTRIC || vsp->type2 == TYPE_ELECTRIC)) ||
            (status == STATUS_POISON && (vsp->type1 == TYPE_POISON || vsp->type2 == TYPE_POISON ||
                                         vsp->type1 == TYPE_STEEL || vsp->type2 == TYPE_STEEL));
        if (!status_immune && frand01() < status_chance) {
            v->status = (uint8_t)status;
            v->status_timer = (status == STATUS_FREEZE) ? 2.6f : 4.5f;
            v->status_tick = 0.5f;
        }
    }
    if (move_type == TYPE_FIRE && v->status == STATUS_FREEZE) {
        v->status = STATUS_NONE;
        v->status_timer = 0.0f;
    }

    Color tcol = poke_type_color(move_type);
    if (mult >= 2.0f) {
        spawn_burst(sim, v->x, v->y - 16.0f, (Color){255, 200, 48, 255}, 7, 130.0f, 4.2f);
        if (mult >= 3.9f) spawn_floater(sim, v->x, v->y - 36.0f, "4x SUPER!", (Color){236, 72, 32, 255}, 1.12f, false);
        else              spawn_floater(sim, v->x, v->y - 34.0f, "2x SUPER!", (Color){238, 126, 22, 255}, 1.0f, false);
        audio_play(SFX_HIT_SUPER, 0.06f);
        sim->screen_shake = fmaxf(sim->screen_shake, 2.0f);
    } else if (mult < 1.0f) {
        spawn_burst(sim, v->x, v->y - 14.0f, (Color){168, 178, 194, 220}, 3, 55.0f, 2.5f);
        audio_play(SFX_HIT_RESIST, 0.08f);
    } else {
        spawn_burst(sim, v->x, v->y - 16.0f, tcol, 5, 88.0f, 3.2f);
        if (crit) spawn_floater(sim, v->x, v->y - 34.0f, "CRIT!", (Color){226, 56, 56, 255}, 1.0f, false);
        audio_play(SFX_HIT_NORMAL, 0.12f);
    }

    if (a) {
        float xp_gain = 3.5f + (move_power * 0.08f);
        if (mult >= 2.0f) xp_gain *= 1.5f;
        if (v->hp <= 0.0f) xp_gain += 28.0f + (v->level * 6.0f);
        grant_xp(sim, a, xp_gain);
    }

    if (v->hp <= 0.0f) {
        v->hp = 0.0f;
        v->fainting = true;
        v->faint_timer = 0.36f;
        sim->total_ko++;
        spawn_burst(sim, v->x, v->y - 14.0f, (Color){245, 245, 250, 230}, 7, 95.0f, 4.0f);
        audio_play(SFX_FAINT, 0.10f);
    }
}

// Spatial-hash accelerated radial AoE query (O(local cells), NEVER scans all 16,384 units!)
static void query_hash_circle(const BattleSim *sim, float cx, float cy, float radius,
                              int *out_ids, int *out_count, int max_out) {
    int x0 = clampi((int)floorf((cx - radius) / HASH_CELL), 0, HASH_W - 1);
    int x1 = clampi((int)floorf((cx + radius) / HASH_CELL), 0, HASH_W - 1);
    int y0 = clampi((int)floorf((cy - radius) / HASH_CELL), 0, HASH_H - 1);
    int y1 = clampi((int)floorf((cy + radius) / HASH_CELL), 0, HASH_H - 1);
    int cnt = 0;
    float r2 = radius * radius;
    for (int gy = y0; gy <= y1 && cnt < max_out; gy++) {
        int row = gy * HASH_W;
        for (int gx = x0; gx <= x1 && cnt < max_out; gx++) {
            int cur = sim->grid_head[row + gx];
            while (cur >= 0 && cnt < max_out) {
                const Unit *u = &sim->units[cur];
                if (!u->fainting) {
                    float dx = u->x - cx, dy = u->y - cy;
                    if (dx * dx + dy * dy <= r2) {
                        out_ids[cnt++] = cur;
                    }
                }
                cur = sim->grid_next[cur];
            }
        }
    }
    *out_count = cnt;
}

static void detonate_explosion(BattleSim *sim, int attacker_idx, float x, float y,
                               float radius, float power, float knockback, PokeType type) {
    spawn_ring(sim, x, y, radius, type, 0.42f, true);
    spawn_ring(sim, x, y, radius * 0.72f, TYPE_FIRE, 0.30f, false);
    spawn_burst(sim, x, y, (Color){255, 134, 34, 255}, 18, 220.0f, 6.0f);
    spawn_burst(sim, x, y, (Color){255, 232, 118, 255}, 12, 150.0f, 4.5f);
    spawn_burst(sim, x, y, (Color){92, 86, 88, 210}, 10, 115.0f, 5.5f);
    sim->screen_shake = fmaxf(sim->screen_shake, 7.0f);
    audio_play(SFX_EXPLOSION, 0.08f);

    terrain_ignite_area(&sim->terrain, x, y, radius * 0.85f);

    int hits[256];
    int n_hits = 0;
    query_hash_circle(sim, x, y, radius + 24.0f, hits, &n_hits, 256);

    for (int h = 0; h < n_hits; h++) {
        int i = hits[h];
        if (i == attacker_idx) continue;
        Unit *u = &sim->units[i];
        if (attacker_idx >= 0 && attacker_idx < sim->unit_count && !are_enemies(sim, &sim->units[attacker_idx], u)) continue;
        float dx = u->x - x, dy = u->y - y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d <= radius + SPECIES[u->display_species].radius) {
            float falloff = 1.0f - 0.42f * clampf(d / radius, 0.0f, 1.0f);
            float nx = (d > 1.0f) ? dx / d : 1.0f;
            float ny = (d > 1.0f) ? dy / d : 0.0f;
            // Big Heckswarm radial launch!
            apply_damage(sim, attacker_idx, i, type, power * falloff, knockback * falloff * 1.45f,
                         nx, ny, STATUS_BURN, 0.25f);
        }
    }

    for (int i = 0; i < MAX_PROPS; i++) {
        TerrainProp *p = &sim->terrain.props[i];
        if (!p->active) continue;
        float dx = p->x - x, dy = p->y - y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d <= radius + p->radius) {
            if (p->type == PROP_TRAP && p->armed) {
                p->armed = false;
                p->active = false;
                sim->terrain.prop_count--;
                detonate_explosion(sim, attacker_idx, p->x, p->y, 102.0f, 72.0f, 420.0f, TYPE_ELECTRIC);
            } else if (p->type == PROP_WALL || p->type == PROP_TREE) {
                p->hp -= power * 0.9f;
                p->hit_flash = 1.0f;
                p->shake = 1.0f;
                if (p->hp <= 0.0f) {
                    p->active = false;
                    sim->terrain.prop_count--;
                    spawn_burst(sim, p->x, p->y - 14.0f,
                                (p->type == PROP_TREE) ? (Color){78, 162, 72, 255} : (Color){142, 138, 144, 255},
                                10, 130.0f, 4.5f);
                }
            }
        }
    }
}

static void conduct_water_lightning(BattleSim *sim, int attacker_idx, float sx, float sy, float power) {
    if (terrain_surface_at(&sim->terrain, sx, sy) != SURF_WATER) return;
    int near[64];
    int n_near = 0;
    query_hash_circle(sim, sx, sy, 165.0f, near, &n_near, 64);
    int chains = 0;
    for (int k = 0; k < n_near && chains < 5; k++) {
        int i = near[k];
        if (i == attacker_idx) continue;
        Unit *u = &sim->units[i];
        if (attacker_idx >= 0 && attacker_idx < sim->unit_count && !are_enemies(sim, &sim->units[attacker_idx], u)) continue;
        if (terrain_surface_at(&sim->terrain, u->x, u->y) != SURF_WATER) continue;
        float dx = u->x - sx, dy = u->y - sy;
        float d = sqrtf(dx * dx + dy * dy);
        if (d > 12.0f) {
            spawn_beam(sim, sx, sy - 8.0f, u->x, u->y - 12.0f, TYPE_ELECTRIC, 3.2f, 0.24f, true);
            apply_damage(sim, attacker_idx, i, TYPE_ELECTRIC, power * 0.65f, 95.0f,
                         dx / d, dy / d, STATUS_PARALYZE, 0.35f);
            chains++;
        }
    }
}

static void spawn_proj(BattleSim *sim, int owner_idx, const MoveDef *mv,
                       float x, float y, float vx, float vy, bool is_fire_blast) {
    int idx = sim->proj_cursor;
    for (int k = 0; k < 16; k++) {
        int cand = (idx + k) % MAX_PROJ;
        if (!sim->projs[cand].active) { idx = cand; break; }
    }
    sim->proj_cursor = (idx + 1) % MAX_PROJ;

    Projectile *pr = &sim->projs[idx];
    Unit *u = &sim->units[owner_idx];
    pr->active = true;
    pr->owner_idx = owner_idx;
    pr->owner_species = u->species_id;
    pr->owner_team = (TeamId)u->team;
    pr->type = mv->type;
    pr->style = mv->style;
    pr->is_fire_blast = is_fire_blast;
    pr->x = x; pr->y = y;
    pr->vx = vx; pr->vy = vy;
    pr->power = mv->power;
    pr->radius = mv->radius;
    pr->knockback = mv->knockback;
    pr->life = clampf((mv->range * 1.25f) / fmaxf(mv->speed, 120.0f), 0.35f, 1.45f);
    pr->max_life = pr->life;
    pr->status = mv->status;
    pr->status_chance = mv->status_chance;
    pr->spin = frand_range(0.0f, 6.28f);
    pr->piercing = (mv->style == MOVE_STYLE_STREAM);
}

static int choose_move_by_xp(const Unit *u, const Unit *target, float dist_to_target) {
    const SpeciesDef *sp = &SPECIES[u->display_species];
    const SpeciesDef *tsp = &SPECIES[target->display_species];

    if (sp->moves[0].style == MOVE_STYLE_TRANSFORM) return 0;

    float roll = frand01();
    int pick = 0;

    if (u->xp >= 160.0f) {
        if (roll < 0.34f) pick = 3;
        else if (roll < 0.74f) pick = 2;
        else if (roll < 0.90f) pick = 1;
        else pick = 0;
    } else if (u->xp >= 75.0f) {
        if (roll < 0.14f) pick = 3;
        else if (roll < 0.58f) pick = 2;
        else if (roll < 0.82f) pick = 1;
        else pick = 0;
    } else if (u->xp >= 25.0f) {
        if (roll < 0.16f) pick = 2;
        else if (roll < 0.66f) pick = 1;
        else pick = 0;
    } else {
        if (roll < 0.24f) pick = 1;
        else pick = 0;
    }

    if (poke_type_multiplier(sp->moves[pick].type, tsp->type1, tsp->type2) <= 0.001f) {
        for (int k = 1; k < MOVES_PER_SPECIES; k++) {
            if (u->xp >= sp->moves[k].min_xp * 0.4f || k == 1) {
                if (poke_type_multiplier(sp->moves[k].type, tsp->type1, tsp->type2) > 0.01f) {
                    pick = k;
                    break;
                }
            }
        }
    }

    if (dist_to_target > sp->moves[pick].range) {
        for (int k = 3; k >= 0; k--) {
            if ((u->xp >= sp->moves[k].min_xp * 0.5f || k <= 1) && dist_to_target <= sp->moves[k].range) {
                if (poke_type_multiplier(sp->moves[k].type, tsp->type1, tsp->type2) > 0.01f) {
                    return k;
                }
            }
        }
    }
    return pick;
}

static void execute_move(BattleSim *sim, int uidx, int tidx, int move_idx) {
    if (uidx < 0 || uidx >= sim->unit_count || tidx < 0 || tidx >= sim->unit_count) return;
    Unit *u = &sim->units[uidx];
    Unit *t = &sim->units[tidx];
    if (u->fainting || t->fainting) return;

    const SpeciesDef *sp = &SPECIES[u->display_species];
    MoveDef mv = sp->moves[move_idx];

    float dx = t->x - u->x;
    float dy = t->y - u->y;
    float dist = sqrtf(dx * dx + dy * dy);
    float nx = (dist > 0.5f) ? dx / dist : u->facing_x;
    float ny = (dist > 0.5f) ? dy / dist : 0.0f;

    u->facing_x = (nx >= 0.0f) ? 1.0f : -1.0f;
    u->attack_cd = mv.cooldown * frand_range(0.88f, 1.14f);
    if (u->status == STATUS_PARALYZE) u->attack_cd *= 1.38f;

    if (move_idx == 3 && mv.style != MOVE_STYLE_TRANSFORM) {
        spawn_floater(sim, u->x, u->y - 42.0f, mv.name, poke_type_color(mv.type), 0.96f, false);
    }

    if (mv.style == MOVE_STYLE_METRONOME) {
        static const MoveDef METRO_POOL[6] = {
            {"Fire Blast",  TYPE_FIRE,     MOVE_STYLE_PROJECTILE, 46, 260, 1.8f, 320, 28, 280, STATUS_BURN,     0.5f, 1, 0},
            {"Thunder",     TYPE_ELECTRIC, MOVE_STYLE_LIGHTNING,  48, 260, 1.8f, 480, 44, 240, STATUS_PARALYZE, 0.5f, 1, 0},
            {"Blizzard",    TYPE_ICE,      MOVE_STYLE_AOE_RING,   44, 180, 1.8f, 280,120, 250, STATUS_FREEZE,   0.5f, 1, 0},
            {"Hydro Pump",  TYPE_WATER,    MOVE_STYLE_STREAM,     44, 240, 1.8f, 420, 18, 300, STATUS_NONE,     0.0f, 6, 0},
            {"Hyper Beam",  TYPE_NORMAL,   MOVE_STYLE_BEAM,       56, 280, 2.0f, 540, 24, 340, STATUS_NONE,     0.0f, 1, 0},
            {"Shadow Ball", TYPE_GHOST,    MOVE_STYLE_PROJECTILE, 42, 250, 1.5f, 350, 22, 230, STATUS_NONE,     0.0f, 1, 0}
        };
        mv = METRO_POOL[rand() % 6];
        spawn_floater(sim, u->x, u->y - 42.0f, mv.name, poke_type_color(mv.type), 0.92f, false);
    }

    if (mv.type == TYPE_FIRE)          audio_play(SFX_FIRE, 0.12f);
    else if (mv.type == TYPE_WATER)    audio_play(SFX_WATER, 0.12f);
    else if (mv.type == TYPE_ELECTRIC) audio_play(SFX_ELECTRIC, 0.12f);
    else if (mv.type == TYPE_ICE)      audio_play(SFX_ICE, 0.12f);
    else if (mv.type == TYPE_PSYCHIC || mv.type == TYPE_GHOST) audio_play(SFX_PSYCHIC, 0.12f);

    float mouth_h = (SPECIES_SPRITES[u->display_species].loaded)
                    ? (SPECIES_SPRITES[u->display_species].trim_h * 0.65f * sp->scale)
                    : 24.0f;
    float cast_x = u->x + nx * (sp->radius * 0.78f);
    float cast_y = u->y - mouth_h + ny * (sp->radius * 0.25f);

    switch (mv.style) {
        case MOVE_STYLE_TRANSFORM: {
            u->display_species = t->display_species;
            u->is_ditto_copy = true;
            const SpeciesDef *copied = &SPECIES[u->display_species];
            u->max_hp = copied->max_hp * 0.82f;
            u->hp = u->max_hp;
            spawn_burst(sim, u->x, u->y - 16.0f, (Color){242, 152, 222, 255}, 12, 110.0f, 4.5f);
            spawn_ring(sim, u->x, u->y - 14.0f, 34.0f, TYPE_PSYCHIC, 0.35f, false);
            spawn_floater(sim, u->x, u->y - 38.0f, "TRANSFORM!", (Color){216, 98, 192, 255}, 0.95f, false);
            audio_play(SFX_PSYCHIC, 0.10f);
            break;
        }
        case MOVE_STYLE_MELEE: {
            u->lunge_x = nx * 13.0f;
            u->lunge_y = ny * 11.0f;
            apply_damage(sim, uidx, tidx, mv.type, mv.power, mv.knockback,
                         nx, ny, mv.status, mv.status_chance);
            if (mv.radius >= 20.0f) {
                spawn_ring(sim, t->x, t->y - 14.0f, mv.radius * 1.4f, mv.type, 0.22f, false);
            }
            break;
        }
        case MOVE_STYLE_DASH: {
            u->kb_vx += nx * (mv.speed * 0.58f);
            u->kb_vy += ny * (mv.speed * 0.58f);
            u->lunge_x = nx * 16.0f;
            u->lunge_y = ny * 12.0f;
            spawn_burst(sim, u->x, u->y - 12.0f, poke_type_color(mv.type), 6, 80.0f, 3.5f);
            if (dist <= mv.range + 18.0f) {
                apply_damage(sim, uidx, tidx, mv.type, mv.power, mv.knockback,
                             nx, ny, mv.status, mv.status_chance);
            }
            if (mv.type == TYPE_FIRE) terrain_ignite_area(&sim->terrain, t->x, t->y, 34.0f);
            break;
        }
        case MOVE_STYLE_PROJECTILE: {
            u->lunge_x = nx * 7.0f;
            u->lunge_y = ny * 6.0f;
            bool is_fb = (strcmp(mv.name, "Fire Blast") == 0);
            spawn_proj(sim, uidx, &mv, cast_x, cast_y, nx * mv.speed, ny * mv.speed, is_fb);
            break;
        }
        case MOVE_STYLE_SPREAD: {
            u->lunge_x = nx * 7.0f;
            u->lunge_y = ny * 6.0f;
            int cnt = (mv.count > 1) ? mv.count : 3;
            float base_ang = atan2f(ny, nx);
            float spread = 0.42f;
            MoveDef sub = mv;
            sub.power = mv.power / powf((float)cnt, 0.55f);
            for (int k = 0; k < cnt; k++) {
                float frac = (cnt > 1) ? ((float)k / (float)(cnt - 1) - 0.5f) : 0.0f;
                float a = base_ang + frac * spread + frand_range(-0.04f, 0.04f);
                float spd = mv.speed * frand_range(0.92f, 1.08f);
                spawn_proj(sim, uidx, &sub, cast_x, cast_y, cosf(a) * spd, sinf(a) * spd, false);
            }
            break;
        }
        case MOVE_STYLE_STREAM: {
            u->lunge_x = nx * 6.0f;
            u->lunge_y = ny * 5.0f;
            int cnt = (mv.count > 2) ? mv.count : 5;
            float base_ang = atan2f(ny, nx);
            MoveDef sub = mv;
            sub.power = mv.power / (cnt * 0.55f);
            for (int k = 0; k < cnt; k++) {
                float a = base_ang + frand_range(-0.14f, 0.14f);
                float spd = mv.speed * (0.72f + 0.08f * k);
                spawn_proj(sim, uidx, &sub,
                           cast_x + nx * (k * 5.0f), cast_y + ny * (k * 5.0f),
                           cosf(a) * spd, sinf(a) * spd, false);
            }
            break;
        }
        case MOVE_STYLE_BEAM: {
            float beam_len = mv.range * 1.12f;
            float ex = cast_x + nx * beam_len;
            float ey = cast_y + ny * beam_len;
            u->lunge_x = -nx * 7.0f;
            u->lunge_y = -ny * 5.0f;
            spawn_beam(sim, cast_x, cast_y, ex, ey, mv.type, mv.radius * 0.75f, 0.34f, false);
            sim->screen_shake = fmaxf(sim->screen_shake, 3.6f);

            // Spatial-hash query along beam midpoint!
            int near[160];
            int n_near = 0;
            query_hash_circle(sim, (cast_x + ex) * 0.5f, (cast_y + ey) * 0.5f, beam_len * 0.55f + 32.0f, near, &n_near, 160);
            for (int k = 0; k < n_near; k++) {
                int i = near[k];
                if (i == uidx) continue;
                Unit *o = &sim->units[i];
                if (!are_enemies(sim, u, o)) continue;
                float ox = o->x - cast_x, oy = (o->y - 14.0f) - cast_y;
                float proj = clampf(ox * nx + oy * ny, 0.0f, beam_len);
                float cx = cast_x + nx * proj;
                float cy = cast_y + ny * proj;
                float d2 = (o->x - cx) * (o->x - cx) + ((o->y - 14.0f) - cy) * ((o->y - 14.0f) - cy);
                float hit_r = mv.radius + SPECIES[o->display_species].radius * 0.85f;
                if (d2 <= hit_r * hit_r) {
                    apply_damage(sim, uidx, i, mv.type, mv.power, mv.knockback * 1.25f,
                                 nx, ny, mv.status, mv.status_chance);
                    if (mv.type == TYPE_ICE) terrain_freeze_area(&sim->terrain, o->x, o->y, 38.0f);
                }
            }
            break;
        }
        case MOVE_STYLE_LIGHTNING: {
            bool sky_bolt = (mv.radius >= 35.0f);
            float sx = sky_bolt ? (t->x + frand_range(-16.0f, 16.0f)) : cast_x;
            float sy = sky_bolt ? fmaxf(64.0f, t->y - 210.0f) : cast_y;
            if (sky_bolt) {
                spawn_burst(sim, sx, sy, (Color){92, 98, 114, 210}, 4, 42.0f, 6.0f);
                spawn_burst(sim, sx, sy, (Color){255, 232, 96, 240}, 4, 52.0f, 3.5f);
            }
            spawn_beam(sim, sx, sy, t->x, t->y - 14.0f, TYPE_ELECTRIC,
                       sky_bolt ? 6.0f : 3.6f, 0.28f, true);
            spawn_ring(sim, t->x, t->y - 10.0f, mv.radius * 1.15f, TYPE_ELECTRIC, 0.28f, false);

            int near[96];
            int n_near = 0;
            query_hash_circle(sim, t->x, t->y, mv.radius + 24.0f, near, &n_near, 96);
            for (int k = 0; k < n_near; k++) {
                int i = near[k];
                if (i == uidx) continue;
                Unit *o = &sim->units[i];
                if (!are_enemies(sim, u, o)) continue;
                float fall = (i == tidx) ? 1.0f : 0.72f;
                apply_damage(sim, uidx, i, TYPE_ELECTRIC, mv.power * fall, mv.knockback * fall,
                             nx, ny, mv.status, mv.status_chance);
            }
            conduct_water_lightning(sim, uidx, t->x, t->y, mv.power);
            break;
        }
        case MOVE_STYLE_AOE_RING: {
            float cx = (mv.type == TYPE_PSYCHIC) ? t->x : u->x;
            float cy = (mv.type == TYPE_PSYCHIC) ? t->y : u->y;
            spawn_ring(sim, cx, cy - 6.0f, mv.radius, mv.type, 0.42f, true);
            spawn_burst(sim, cx, cy - 10.0f, poke_type_color(mv.type), 14, 155.0f, 4.5f);
            sim->screen_shake = fmaxf(sim->screen_shake, 4.2f);

            if (mv.type == TYPE_FIRE)     terrain_ignite_area(&sim->terrain, cx, cy, mv.radius * 0.85f);
            if (mv.type == TYPE_ICE)      terrain_freeze_area(&sim->terrain, cx, cy, mv.radius * 0.85f);
            if (mv.type == TYPE_WATER)    terrain_cool_lava_area(&sim->terrain, cx, cy, mv.radius * 0.85f);
            if (mv.type == TYPE_ELECTRIC) conduct_water_lightning(sim, uidx, cx, cy, mv.power * 0.8f);

            int near[160];
            int n_near = 0;
            query_hash_circle(sim, cx, cy, mv.radius + 26.0f, near, &n_near, 160);
            for (int k = 0; k < n_near; k++) {
                int i = near[k];
                if (i == uidx) continue;
                Unit *o = &sim->units[i];
                if (!are_enemies(sim, u, o)) continue;
                float ox = o->x - cx, oy = o->y - cy;
                float d = sqrtf(ox * ox + oy * oy);
                float onx = (d > 1.0f) ? ox / d : nx;
                float ony = (d > 1.0f) ? oy / d : ny;
                apply_damage(sim, uidx, i, mv.type, mv.power, mv.knockback * 1.25f,
                             onx, ony, mv.status, mv.status_chance);
            }
            if (mv.type == TYPE_GROUND || mv.type == TYPE_FIGHTING || mv.type == TYPE_FIRE) {
                for (int i = 0; i < MAX_PROPS; i++) {
                    TerrainProp *p = &sim->terrain.props[i];
                    if (!p->active) continue;
                    if (hypotf(p->x - cx, p->y - cy) <= mv.radius + p->radius) {
                        if (p->type == PROP_WALL || p->type == PROP_TREE) {
                            p->hp -= mv.power * 0.65f;
                            p->hit_flash = 1.0f;
                            p->shake = 1.0f;
                            if (p->hp <= 0.0f) { p->active = false; sim->terrain.prop_count--; }
                        }
                    }
                }
            }
            break;
        }
        case MOVE_STYLE_EXPLOSION: {
            u->hp = 0.0f;
            u->fainting = true;
            u->faint_timer = 0.25f;
            sim->total_ko++;
            detonate_explosion(sim, uidx, u->x, u->y - 10.0f, mv.radius, mv.power, mv.knockback * 1.35f, mv.type);
            break;
        }
        case MOVE_STYLE_METRONOME:
            break;
    }
}

// ==================== LIFECYCLE & SPAWNING ====================

void sim_init(BattleSim *sim, int view_w, int view_h) {
    memset(sim, 0, sizeof(*sim));
    sim->view_w = view_w;
    sim->view_h = view_h;
    sim->paused = true;
    sim->team_battle = false;
    sim->tick_id = 1;
    sim->worker_threads = USE_PTHREADS ? MAX_WORKERS : 1;
    sim_reset_camera(sim);
    terrain_init(&sim->terrain, WORLD_W, WORLD_H);
}

void sim_resize(BattleSim *sim, int view_w, int view_h) {
    sim->view_w = view_w;
    sim->view_h = view_h;
}

void sim_clear(BattleSim *sim) {
    sim->unit_count = 0;
    memset(sim->projs, 0, sizeof(sim->projs));
    memset(sim->beams, 0, sizeof(sim->beams));
    memset(sim->rings, 0, sizeof(sim->rings));
    memset(sim->particles, 0, sizeof(sim->particles));
    memset(sim->floaters, 0, sizeof(sim->floaters));
    terrain_clear(&sim->terrain);
    sim->roster_len = 0;
    sim->total_red = 0;
    sim->total_blue = 0;
    sim->total_ko = 0;
    sim->bowling_kills = 0;
    sim->bowling_combo = 0;
    sim->bowling_combo_timer = 0.0f;
    sim->tb_running = false;
    sim->tb_elapsed = 0.0f;
    sim->tb_hist_len = 0;
    sim->tb_winner = TEAM_NONE;
    sim->tb_victory_open = false;
    sim->tb_victory_delay = 0.0f;
}

void sim_shutdown(BattleSim *sim) {
    terrain_unload(&sim->terrain);
}

int sim_spawn_unit(BattleSim *sim, int species_id, float x, float y, TeamId team) {
    if (species_id < 0 || species_id >= MAX_SPECIES) return -1;
    if (sim->unit_count >= MAX_UNITS) return -1;

    int slot = sim->unit_count++;
    Unit *u = &sim->units[slot];
    const SpeciesDef *sp = &SPECIES[species_id];
    memset(u, 0, sizeof(*u));
    u->species_id = (uint8_t)species_id;
    u->display_species = (uint8_t)species_id;
    u->team = (uint8_t)team;
    u->flank_dir = (rand() & 1) ? 1 : -1;
    u->x = clampf(x, 28.0f, (float)WORLD_W - 28.0f);
    u->y = clampf(y, 28.0f, (float)WORLD_H - 28.0f);
    u->facing_x = (team == TEAM_RED) ? 1.0f : (team == TEAM_BLUE ? -1.0f : ((x < WORLD_W * 0.5f) ? 1.0f : -1.0f));
    u->hp = u->max_hp = sp->max_hp;
    u->xp = 0.0f;
    u->level = 1;
    u->attack_cd = frand_range(0.15f, 0.60f);
    u->hop_phase = frand_range(0.0f, 6.28f);
    u->launch_attacker = -1;

    if (sim->unit_count > sim->peak_units) sim->peak_units = sim->unit_count;
    if (sim->unit_count < 1200) {
        spawn_burst(sim, u->x, u->y - 10.0f, sp->accent, 3, 44.0f, 2.8f);
    }
    return slot;
}

void sim_paint_units(BattleSim *sim, int species_id, float wx, float wy, float brush_radius) {
    if (species_id < 0 || species_id >= MAX_SPECIES) return;
    const SpeciesDef *sp = &SPECIES[species_id];
    float spacing = sp->radius * 1.48f;
    // Mega-brush scales cleanly when painting large hordes!
    int attempts = (brush_radius > 90.0f) ? 24 : ((brush_radius > 45.0f) ? 9 : ((brush_radius > 28.0f) ? 4 : 1));

    TeamId team = TEAM_NONE;
    if (sim->team_battle) {
        team = (wx < WORLD_W * 0.5f) ? TEAM_RED : TEAM_BLUE;
    }

    bool spawned_any = false;
    for (int a = 0; a < attempts; a++) {
        if (sim->unit_count >= MAX_UNITS) break;
        float px = wx, py = wy;
        if (a > 0 || brush_radius > 24.0f) {
            float ang = frand_range(0.0f, 6.283185f);
            float dist = sqrtf(frand01()) * fmaxf(0.0f, brush_radius - sp->radius * 0.4f);
            px = wx + cosf(ang) * dist;
            py = wy + sinf(ang) * dist;
        }
        if (sim->team_battle) {
            float mid = WORLD_W * 0.5f;
            if (team == TEAM_RED && px > mid - 18.0f) px = mid - 18.0f;
            if (team == TEAM_BLUE && px < mid + 18.0f) px = mid + 18.0f;
        }
        if (px < 28.0f || px > WORLD_W - 28.0f || py < 28.0f || py > WORLD_H - 28.0f) continue;

        // Fast local overlap check using spatial hash (or small loop if <200 units)
        bool crowded = false;
        float md2 = (spacing * 0.85f) * (spacing * 0.85f);
        if (sim->unit_count < 256) {
            for (int i = 0; i < sim->unit_count; i++) {
                if (sim->units[i].fainting) continue;
                float dx = sim->units[i].x - px, dy = sim->units[i].y - py;
                if (dx * dx + dy * dy < md2) { crowded = true; break; }
            }
        } else {
            int cx = clampi((int)(px / HASH_CELL), 0, HASH_W - 1);
            int cy = clampi((int)(py / HASH_CELL), 0, HASH_H - 1);
            for (int oy = -1; oy <= 1 && !crowded; oy++) {
                int ny = cy + oy;
                if (ny < 0 || ny >= HASH_H) continue;
                for (int ox = -1; ox <= 1 && !crowded; ox++) {
                    int nx = cx + ox;
                    if (nx < 0 || nx >= HASH_W) continue;
                    int cur = sim->grid_head[ny * HASH_W + nx];
                    int checks = 0;
                    while (cur >= 0 && checks < 8) {
                        float dx = sim->units[cur].x - px, dy = sim->units[cur].y - py;
                        if (dx * dx + dy * dy < md2) { crowded = true; break; }
                        cur = sim->grid_next[cur];
                        checks++;
                    }
                }
            }
        }
        if (!crowded) {
            if (sim_spawn_unit(sim, species_id, px, py, team) >= 0) spawned_any = true;
        }
    }
    if (spawned_any) {
        audio_play(SFX_PLACE, 0.14f);
        sim_rebuild_roster(sim);
    }
}

// HECKSWARM-STYLE SWARM SURGE ('H' key): instant +1,000 Pokemon mega-clash!
void sim_swarm_surge(BattleSim *sim, int count) {
    static const int SURGE_POKES[12] = {0, 2, 4, 6, 1, 3, 5, 11, 16, 17, 18, 27};
    float mid_x = WORLD_W * 0.5f;
    float mid_y = WORLD_H * 0.5f;

    if (sim->team_battle) {
        // Spawn huge opposing Red vs Blue armies across the expanded arena!
        int per_side = count / 2;
        for (int i = 0; i < per_side && sim->unit_count < MAX_UNITS; i++) {
            int sp_r = (i % 18 == 0) ? 1 : ((i % 25 == 0) ? 11 : ((i % 2 == 0) ? 0 : 4)); // Fire + Grass + Machamp
            float rx = mid_x - frand_range(120.0f, 1180.0f);
            float ry = mid_y + frand_range(-720.0f, 720.0f);
            int idx_r = sim_spawn_unit(sim, sp_r, rx, ry, TEAM_RED);
            if (idx_r >= 0 && (i % 7 == 0)) { sim->units[idx_r].xp = 90.0f; sim->units[idx_r].level = 3; }

            int sp_b = (i % 18 == 0) ? 3 : ((i % 35 == 0) ? 27 : ((i % 2 == 0) ? 2 : 6)); // Water + Electric + Mewtwo
            float bx = mid_x + frand_range(120.0f, 1180.0f);
            float by = mid_y + frand_range(-720.0f, 720.0f);
            int idx_b = sim_spawn_unit(sim, sp_b, bx, by, TEAM_BLUE);
            if (idx_b >= 0 && (i % 7 == 0)) { sim->units[idx_b].xp = 90.0f; sim->units[idx_b].level = 3; }
        }
    } else {
        // Spawn 4 massive regional Kanto legions around the battlefield!
        const float centers[4][2] = {
            {mid_x - 620.0f, mid_y - 340.0f},
            {mid_x + 620.0f, mid_y - 340.0f},
            {mid_x - 620.0f, mid_y + 340.0f},
            {mid_x + 620.0f, mid_y + 340.0f}
        };
        const int faction_base[4] = {0, 2, 4, 6}; // Charmander, Squirtle, Bulbasaur, Pikachu
        const int faction_ace[4]  = {1, 3, 5, 27}; // Charizard, Blastoise, Venusaur, Mewtwo
        for (int i = 0; i < count && sim->unit_count < MAX_UNITS; i++) {
            int f = i % 4;
            int sp = (i % 24 == 0) ? faction_ace[f] : ((i % 19 == 0) ? SURGE_POKES[rand() % 12] : faction_base[f]);
            float ang = frand_range(0.0f, 6.283185f);
            float rad = sqrtf(frand01()) * 390.0f;
            int idx = sim_spawn_unit(sim, sp, centers[f][0] + cosf(ang) * rad, centers[f][1] + sinf(ang) * rad, TEAM_NONE);
            if (idx >= 0 && (i % 8 == 0)) {
                sim->units[idx].xp = (i % 24 == 0) ? 175.0f : 85.0f;
                sim->units[idx].level = (i % 24 == 0) ? 5 : 3;
            }
        }
    }
    // Zoom out smoothly to admire the massive battle!
    if (sim->unit_count >= 600 && sim->target_zoom > 0.56f) {
        sim->target_zoom = 0.52f;
    }
    sim_rebuild_roster(sim);
    audio_play(SFX_LEVEL_UP, 0.0f);
}

void sim_erase(BattleSim *sim, float wx, float wy, float brush_radius) {
    float r = fmaxf(brush_radius, 22.0f);
    float r2 = r * r;
    bool erased = false;
    int i = 0;
    while (i < sim->unit_count) {
        Unit *u = &sim->units[i];
        float dx = u->x - wx, dy = (u->y - 12.0f) - wy;
        if (dx * dx + dy * dy <= r2) {
            sim->units[i] = sim->units[--sim->unit_count];
            erased = true;
        } else {
            i++;
        }
    }
    terrain_erase(&sim->terrain, wx, wy, r);
    if (erased) {
        audio_play(SFX_ERASE, 0.10f);
        sim_rebuild_roster(sim);
    }
}

void sim_set_team_battle(BattleSim *sim, bool enabled) {
    if (sim->team_battle == enabled) return;
    sim->team_battle = enabled;
    sim->tb_running = false;
    sim->tb_victory_open = false;
    sim->tb_winner = TEAM_NONE;
    sim->tb_hist_len = 0;
    sim->tb_elapsed = 0.0f;
    if (enabled) {
        sim->paused = true;
        float mid = WORLD_W * 0.5f;
        for (int i = 0; i < sim->unit_count; i++) {
            sim->units[i].team = (sim->units[i].x < mid) ? TEAM_RED : TEAM_BLUE;
            sim->units[i].facing_x = (sim->units[i].team == TEAM_RED) ? 1.0f : -1.0f;
        }
    } else {
        for (int i = 0; i < sim->unit_count; i++) {
            sim->units[i].team = TEAM_NONE;
        }
    }
    sim_rebuild_roster(sim);
}

static void tb_record_sample(BattleSim *sim) {
    if (sim->tb_hist_len >= MAX_HISTORY) return;
    int idx = sim->tb_hist_len++;
    sim->tb_hist_t[idx] = sim->tb_elapsed;
    sim->tb_hist_red[idx] = sim->total_red;
    sim->tb_hist_blue[idx] = sim->total_blue;
}

void sim_toggle_pause(BattleSim *sim) {
    sim->paused = !sim->paused;
    if (!sim->paused && sim->team_battle && !sim->tb_running) {
        sim_rebuild_roster(sim);
        if (sim->total_red > 0 && sim->total_blue > 0) {
            sim->tb_running = true;
            sim->tb_elapsed = 0.0f;
            sim->tb_sample_timer = 0.0f;
            sim->tb_hist_len = 0;
            sim->tb_winner = TEAM_NONE;
            sim->tb_victory_open = false;
            sim->tb_victory_delay = 0.0f;
            memset(sim->tb_start_red, 0, sizeof(sim->tb_start_red));
            memset(sim->tb_start_blue, 0, sizeof(sim->tb_start_blue));
            for (int i = 0; i < sim->unit_count; i++) {
                if (sim->units[i].fainting) continue;
                if (sim->units[i].team == TEAM_RED)  sim->tb_start_red[sim->units[i].species_id]++;
                if (sim->units[i].team == TEAM_BLUE) sim->tb_start_blue[sim->units[i].species_id]++;
            }
            sim->tb_start_total_red = sim->total_red;
            sim->tb_start_total_blue = sim->total_blue;
            tb_record_sample(sim);
        }
    }
}

static int compare_roster(const void *a, const void *b) {
    const RosterEntry *ra = (const RosterEntry *)a;
    const RosterEntry *rb = (const RosterEntry *)b;
    if (rb->count != ra->count) return rb->count - ra->count;
    return ra->species_id - rb->species_id;
}

void sim_rebuild_roster(BattleSim *sim) {
    int counts[MAX_SPECIES] = {0};
    int reds[MAX_SPECIES] = {0};
    int blues[MAX_SPECIES] = {0};
    int tot_r = 0, tot_b = 0;

    for (int i = 0; i < sim->unit_count; i++) {
        const Unit *u = &sim->units[i];
        if (u->fainting) continue;
        counts[u->species_id]++;
        if (u->team == TEAM_RED)  { reds[u->species_id]++;  tot_r++; }
        if (u->team == TEAM_BLUE) { blues[u->species_id]++; tot_b++; }
    }

    int len = 0;
    for (int s = 0; s < MAX_SPECIES; s++) {
        if (counts[s] > 0) {
            sim->roster[len].species_id = s;
            sim->roster[len].count = counts[s];
            sim->roster[len].red_count = reds[s];
            sim->roster[len].blue_count = blues[s];
            len++;
        }
    }
    qsort(sim->roster, (size_t)len, sizeof(RosterEntry), compare_roster);
    sim->roster_len = len;
    sim->total_red = tot_r;
    sim->total_blue = tot_b;
}

// ==================== HECKSWARM SPATIAL HASH & CAUSAL MACRO SECTORS ====================

static void build_sectors_and_hash(BattleSim *sim) {
    for (int c = 0; c < HASH_CELLS; c++) sim->grid_head[c] = -1;
    memset(sim->sector_count, 0, sizeof(sim->sector_count));
    memset(sim->sector_red, 0, sizeof(sim->sector_red));
    memset(sim->sector_blue, 0, sizeof(sim->sector_blue));
    memset(sim->sector_species_mask, 0, sizeof(sim->sector_species_mask));
    memset(sim->sector_cx, 0, sizeof(sim->sector_cx));
    memset(sim->sector_cy, 0, sizeof(sim->sector_cy));
    memset(sim->sector_mode, 0, sizeof(sim->sector_mode));

    // 1. Single O(N) pass: insert every living unit into linked-list spatial hash & macro sectors!
    for (int i = 0; i < sim->unit_count; i++) {
        const Unit *u = &sim->units[i];
        if (u->fainting) { sim->grid_next[i] = -1; continue; }

        int cx = clampi((int)(u->x / HASH_CELL), 0, HASH_W - 1);
        int cy = clampi((int)(u->y / HASH_CELL), 0, HASH_H - 1);
        int cell = cy * HASH_W + cx;
        sim->grid_next[i] = sim->grid_head[cell];
        sim->grid_head[cell] = i;

        int sx = clampi((int)(u->x / SECTOR_SIZE), 0, SECTOR_W - 1);
        int sy = clampi((int)(u->y / SECTOR_SIZE), 0, SECTOR_H - 1);
        int sec = sy * SECTOR_W + sx;
        sim->sector_count[sec]++;
        sim->sector_cx[sec] += u->x;
        sim->sector_cy[sec] += u->y;
        if (u->team == TEAM_RED)  sim->sector_red[sec]++;
        if (u->team == TEAM_BLUE) sim->sector_blue[sec]++;
        sim->sector_species_mask[sec] |= (1u << (u->species_id & 31));
        if (u->launched) sim->sector_launched[sec] = 1;
    }

    for (int s = 0; s < SECTOR_COUNT; s++) {
        if (sim->sector_count[s] > 0) {
            sim->sector_cx[s] /= (float)sim->sector_count[s];
            sim->sector_cy[s] /= (float)sim->sector_count[s];
        }
    }

    // 2. Causal Sector Classification (Flow vs Active Combat):
    // Escalate any sector with opposing factions nearby, launched domino waves, or flying projectiles!
    for (int sy = 0; sy < SECTOR_H; sy++) {
        for (int sx = 0; sx < SECTOR_W; sx++) {
            int s = sy * SECTOR_W + sx;
            if (sim->sector_launched[s]) {
                sim->sector_mode[s] = SECTOR_ACTIVE;
                continue;
            }
            if (sim->sector_count[s] == 0) continue;

            uint32_t comb_mask = 0;
            int comb_r = 0, comb_b = 0;
            for (int oy = -1; oy <= 1; oy++) {
                int ny = sy + oy;
                if (ny < 0 || ny >= SECTOR_H) continue;
                for (int ox = -1; ox <= 1; ox++) {
                    int nx = sx + ox;
                    if (nx < 0 || nx >= SECTOR_W) continue;
                    int ns = ny * SECTOR_W + nx;
                    comb_mask |= sim->sector_species_mask[ns];
                    comb_r += sim->sector_red[ns];
                    comb_b += sim->sector_blue[ns];
                }
            }
            bool hostile = sim->team_battle ? (comb_r > 0 && comb_b > 0)
                                            : ((comb_mask & (comb_mask - 1u)) != 0u);
            if (hostile) sim->sector_mode[s] = SECTOR_ACTIVE;
        }
    }

    for (int i = 0; i < MAX_PROJ; i++) {
        if (!sim->projs[i].active) continue;
        int sx = clampi((int)(sim->projs[i].x / SECTOR_SIZE), 0, SECTOR_W - 1);
        int sy = clampi((int)(sim->projs[i].y / SECTOR_SIZE), 0, SECTOR_H - 1);
        sim->sector_mode[sy * SECTOR_W + sx] = SECTOR_ACTIVE;
    }

    int act = 0;
    for (int s = 0; s < SECTOR_COUNT; s++) {
        if (sim->sector_mode[s] == SECTOR_ACTIVE) act++;
        sim->sector_launched[s] = 0; // Reset for next tick's wave detection
    }
    sim->active_sectors = act;
}

// O(1) Macro Flow-Field lookup: find nearest sector containing an enemy faction!
static bool find_macro_enemy_goal(const BattleSim *sim, const Unit *u, float *gx_out, float *gy_out) {
    float best_d2 = 1e18f;
    bool found = false;
    uint32_t my_bit = 1u << (u->species_id & 31);

    for (int s = 0; s < SECTOR_COUNT; s++) {
        if (sim->sector_count[s] == 0) continue;
        bool has_enemy = sim->team_battle
                         ? ((u->team == TEAM_RED) ? (sim->sector_blue[s] > 0) : (sim->sector_red[s] > 0))
                         : ((sim->sector_species_mask[s] & ~my_bit) != 0u);
        if (!has_enemy) continue;
        float dx = sim->sector_cx[s] - u->x;
        float dy = sim->sector_cy[s] - u->y;
        float d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
            best_d2 = d2;
            *gx_out = sim->sector_cx[s];
            *gy_out = sim->sector_cy[s];
            found = true;
        }
    }
    return found;
}

// Fast local Spatial-Hash enemy target lookup (expanding rings, ZERO O(N^2)!)
static int find_local_enemy(const BattleSim *sim, int uidx, float *dist_out) {
    const Unit *u = &sim->units[uidx];
    const SpeciesDef *sp = &SPECIES[u->display_species];
    int cx = clampi((int)(u->x / HASH_CELL), 0, HASH_W - 1);
    int cy = clampi((int)(u->y / HASH_CELL), 0, HASH_H - 1);

    int best_idx = -1;
    float best_score = 1e9f;
    float best_dist = 1e9f;

    // Search rings r = 0..8 (up to ~272px local combat bubble!)
    for (int r = 0; r <= 8; r++) {
        int x0 = clampi(cx - r, 0, HASH_W - 1);
        int x1 = clampi(cx + r, 0, HASH_W - 1);
        int y0 = clampi(cy - r, 0, HASH_H - 1);
        int y1 = clampi(cy + r, 0, HASH_H - 1);

        for (int gy = y0; gy <= y1; gy++) {
            int row = gy * HASH_W;
            for (int gx = x0; gx <= x1; gx++) {
                if (r > 0 && gx > x0 && gx < x1 && gy > y0 && gy < y1) continue; // Perimeter only!
                int cur = sim->grid_head[row + gx];
                int cap = 0;
                while (cur >= 0 && cap < 12) {
                    if (cur != uidx) {
                        const Unit *o = &sim->units[cur];
                        if (!o->fainting && are_enemies(sim, u, o)) {
                            float dx = o->x - u->x, dy = o->y - u->y;
                            float d = sqrtf(dx * dx + dy * dy);
                            const SpeciesDef *osp = &SPECIES[o->display_species];
                            float eff = poke_type_multiplier(sp->type1, osp->type1, osp->type2);
                            float score = d * ((eff >= 2.0f) ? 0.84f : 1.0f);
                            if (score < best_score) {
                                best_score = score;
                                best_dist = d;
                                best_idx = cur;
                            }
                        }
                    }
                    cur = sim->grid_next[cur];
                    cap++;
                }
            }
        }
        if (best_idx >= 0 && r >= 2) break; // Found close target, stop expanding immediately!
    }

    if (dist_out) *dist_out = best_dist;
    return best_idx;
}

// ==================== NON-DETERMINISTIC PARALLEL WORKER STEPPING ====================

typedef struct {
    int uidx;
    int tidx;
    float dist;
} AttackOrder;

typedef struct {
    int launcher_idx;
    int target_idx;
    int orig_attacker;
    float vx, vy;
    float dmg;
} BowlOrder;

typedef struct {
    int uidx;
    int prop_idx;
} BerryOrder;

#define MAX_CHUNK_ORDERS 1024

typedef struct {
    BattleSim *sim;
    int start_idx;
    int end_idx;
    float dt;
    uint32_t rng;

    AttackOrder attacks[MAX_CHUNK_ORDERS];
    int n_attacks;
    BowlOrder bowls[MAX_CHUNK_ORDERS];
    int n_bowls;
    BerryOrder berries[128];
    int n_berries;
} WorkerChunk;

static WorkerChunk g_workers[MAX_WORKERS];

static void *step_worker_chunk(void *arg) {
    WorkerChunk *wk = (WorkerChunk *)arg;
    BattleSim *sim = wk->sim;
    float dt = wk->dt;
    uint32_t rng = wk->rng;
    wk->n_attacks = 0;
    wk->n_bowls = 0;
    wk->n_berries = 0;

    for (int i = wk->start_idx; i < wk->end_idx; i++) {
        Unit *u = &sim->units[i];
        if (u->fainting) {
            u->faint_timer -= dt;
            u->x += u->kb_vx * dt;
            u->y += u->kb_vy * dt;
            u->kb_vx *= (1.0f - dt * 5.0f);
            u->kb_vy *= (1.0f - dt * 5.0f);
            continue;
        }

        const SpeciesDef *sp = &SPECIES[u->display_species];
        if (u->hit_flash > 0.0f) u->hit_flash = fmaxf(0.0f, u->hit_flash - dt * 6.5f);
        if (u->attack_cd > 0.0f) u->attack_cd -= dt;
        u->lunge_x *= expf(-dt * 14.0f);
        u->lunge_y *= expf(-dt * 14.0f);

        // Status ticks
        if (u->status != STATUS_NONE) {
            u->status_timer -= dt;
            u->status_tick -= dt;
            if (u->status_tick <= 0.0f) {
                u->status_tick = 0.55f;
                if (u->status == STATUS_BURN || u->status == STATUS_POISON) {
                    u->hp -= u->max_hp * 0.045f;
                    if (u->hp <= 0.0f) {
                        u->hp = 0.0f; u->fainting = true; u->faint_timer = 0.36f;
                        continue;
                    }
                }
            }
            if (u->status_timer <= 0.0f) u->status = STATUS_NONE;
        }

        // Terrain surface physics
        SurfaceType surf = terrain_surface_at(&sim->terrain, u->x, u->y);
        float speed_mult = 1.0f;
        float kb_friction = 7.2f;
        if (u->launched) kb_friction = 2.6f; // Low drag while bowling through crowds!

        if (!sp->is_flying) {
            if (surf == SURF_WATER) {
                speed_mult = (sp->is_swimmer || sp->type1 == TYPE_WATER || sp->type2 == TYPE_WATER) ? 1.32f : 0.68f;
                if (sp->type1 == TYPE_FIRE || sp->type2 == TYPE_FIRE) u->hp -= dt * 7.5f;
            } else if (surf == SURF_ICE) {
                kb_friction = 1.4f;
                speed_mult = (sp->type1 == TYPE_ICE || sp->type2 == TYPE_ICE) ? 1.24f : 1.08f;
            } else if (surf == SURF_LAVA) {
                if (sp->type1 == TYPE_FIRE || sp->type2 == TYPE_FIRE) {
                    speed_mult = 1.22f;
                } else {
                    speed_mult = 0.78f;
                    float lava_dps = (sp->type1 == TYPE_ICE || sp->type1 == TYPE_GRASS || sp->type1 == TYPE_BUG) ? 28.0f : 15.0f;
                    u->hp -= dt * lava_dps;
                }
            } else if (surf == SURF_GRASS) {
                int bx = clampi((int)(u->x / BURN_CELL), 0, sim->terrain.grid_w - 1);
                int by = clampi((int)(u->y / BURN_CELL), 0, sim->terrain.grid_h - 1);
                if (sim->terrain.burn[by][bx] > 0.0f) {
                    if (sp->type1 != TYPE_FIRE && sp->type2 != TYPE_FIRE) u->hp -= dt * 11.0f;
                } else if (sp->type1 == TYPE_GRASS || sp->type2 == TYPE_GRASS) {
                    u->hp = fminf(u->max_hp, u->hp + dt * 5.0f);
                }
            }
            if (u->hp <= 0.0f) {
                u->hp = 0.0f; u->fainting = true; u->faint_timer = 0.36f;
                continue;
            }
        }

        // Frozen units slide only under knockback
        if (u->status == STATUS_FREEZE) {
            u->vx *= expf(-dt * 8.0f);
            u->vy *= expf(-dt * 8.0f);
            u->x = clampf(u->x + u->kb_vx * dt, 24.0f, (float)WORLD_W - 24.0f);
            u->y = clampf(u->y + u->kb_vy * dt, 24.0f, (float)WORLD_H - 24.0f);
            u->kb_vx *= expf(-dt * kb_friction);
            u->kb_vy *= expf(-dt * kb_friction);
            continue;
        }
        if (u->status == STATUS_PARALYZE) speed_mult *= 0.62f;

        // ==================== HECKSWARM STATE_LAUNCHED (DOMINO BOWLING MISSILE!) ====================
        if (u->launched) {
            u->launch_timer -= dt;
            u->spin_angle += dt * 780.0f * u->facing_x;
            float spd2 = u->kb_vx * u->kb_vx + u->kb_vy * u->kb_vy;
            if (spd2 > 165.0f * 165.0f && wk->n_bowls < MAX_CHUNK_ORDERS) {
                // Check spatial hash cell for domino bowling collision!
                int cx = clampi((int)(u->x / HASH_CELL), 0, HASH_W - 1);
                int cy = clampi((int)(u->y / HASH_CELL), 0, HASH_H - 1);
                int cur = sim->grid_head[cy * HASH_W + cx];
                int checks = 0;
                while (cur >= 0 && checks < 6) {
                    if (cur != i) {
                        const Unit *o = &sim->units[cur];
                        if (!o->fainting && !o->launched && o->bowl_hit_tick != sim->tick_id) {
                            float dx = o->x - u->x, dy = o->y - u->y;
                            float hit_r = (sp->radius + SPECIES[o->display_species].radius) * 0.92f;
                            if (dx * dx + dy * dy < hit_r * hit_r) {
                                float spd = sqrtf(spd2);
                                wk->bowls[wk->n_bowls++] = (BowlOrder){
                                    .launcher_idx = i,
                                    .target_idx = cur,
                                    .orig_attacker = u->launch_attacker,
                                    .vx = u->kb_vx * 0.84f,
                                    .vy = u->kb_vy * 0.84f,
                                    .dmg = clampf(spd * 0.125f * sp->mass, 22.0f, 64.0f)
                                };
                                u->kb_vx *= 0.56f;
                                u->kb_vy *= 0.56f;
                                break;
                            }
                        }
                    }
                    cur = sim->grid_next[cur];
                    checks++;
                }
            }
            u->x = clampf(u->x + u->kb_vx * dt, 24.0f, (float)WORLD_W - 24.0f);
            u->y = clampf(u->y + u->kb_vy * dt, 24.0f, (float)WORLD_H - 24.0f);
            u->kb_vx *= expf(-dt * kb_friction);
            u->kb_vy *= expf(-dt * kb_friction);
            if (u->launch_timer <= 0.0f || (u->kb_vx * u->kb_vx + u->kb_vy * u->kb_vy) < 110.0f * 110.0f) {
                u->launched = false;
                u->spin_angle = 0.0f;
            }
            continue;
        }

        // ==================== LEVEL 1 (MACRO HSM): CAUSAL SECTOR FLOW ====================
        int sx = clampi((int)(u->x / SECTOR_SIZE), 0, SECTOR_W - 1);
        int sy = clampi((int)(u->y / SECTOR_SIZE), 0, SECTOR_H - 1);
        uint8_t sec_mode = sim->sector_mode[sy * SECTOR_W + sx];
        float move_speed = sp->speed * speed_mult * (1.0f + (u->level - 1) * 0.025f);

        if (sec_mode == SECTOR_FLOW) {
            // FAST O(1) MACRO FLOW-FIELD STEERING (zero neighbor scans!)
            float gx = 0, gy = 0;
            if (find_macro_enemy_goal(sim, u, &gx, &gy)) {
                float dx = gx - u->x, dy = gy - u->y;
                float d = fmaxf(1.0f, sqrtf(dx * dx + dy * dy));
                float dir_x = dx / d, dir_y = dy / d;
                float swirl = 0.16f * (float)u->flank_dir;
                float want_vx = (dir_x - dir_y * swirl) * move_speed;
                float want_vy = (dir_y + dir_x * swirl) * move_speed;
                u->vx += (want_vx - u->vx) * clampf(dt * 6.0f, 0.0f, 1.0f);
                u->vy += (want_vy - u->vy) * clampf(dt * 6.0f, 0.0f, 1.0f);
            } else {
                u->vx *= expf(-dt * 5.0f);
                u->vy *= expf(-dt * 5.0f);
            }
            u->x = clampf(u->x + u->vx * dt, 24.0f, (float)WORLD_W - 24.0f);
            u->y = clampf(u->y + u->vy * dt, 24.0f, (float)WORLD_H - 24.0f);
            if (fabsf(u->vx) > 10.0f) u->facing_x = (u->vx > 0.0f) ? 1.0f : -1.0f;
            float spd = hypotf(u->vx, u->vy);
            if (spd > 8.0f) u->hop_phase += dt * (7.5f + spd * 0.06f);
            continue;
        }

        // ==================== LEVEL 2 (MICRO HSM): ACTIVE COMBAT + CAPPED BOIDS ====================
        // Berry foraging for injured Pokemon (only when berry bushes exist!)
        int berry_prop = -1;
        if (u->hp < u->max_hp * 0.72f && sim->terrain.prop_count > 0) {
            float best_bd = 210.0f;
            for (int p = 0; p < MAX_PROPS; p++) {
                const TerrainProp *pr = &sim->terrain.props[p];
                if (!pr->active || pr->type != PROP_BERRY || !pr->berries_ready) continue;
                float d = hypotf(pr->x - u->x, pr->y - u->y);
                if (d < best_bd) { best_bd = d; berry_prop = p; }
            }
            if (berry_prop >= 0 && best_bd < sp->radius + 20.0f) {
                if (wk->n_berries < 128) wk->berries[wk->n_berries++] = (BerryOrder){i, berry_prop};
                berry_prop = -1;
            }
        }

        // Fast Spatial-Hash enemy acquisition (falls back to O(1) Macro Flow if enemy is far!)
        float best_dist = 1e9f;
        int target_idx = find_local_enemy(sim, i, &best_dist);
        float want_vx = 0.0f, want_vy = 0.0f;

        if (berry_prop >= 0) {
            const TerrainProp *pr = &sim->terrain.props[berry_prop];
            float dx = pr->x - u->x, dy = pr->y - u->y;
            float d = fmaxf(1.0f, sqrtf(dx * dx + dy * dy));
            want_vx = (dx / d) * move_speed * 1.05f;
            want_vy = (dy / d) * move_speed * 1.05f;
        } else if (target_idx >= 0) {
            const Unit *t = &sim->units[target_idx];
            float dx = t->x - u->x, dy = t->y - u->y;
            float d = fmaxf(1.0f, sqrtf(dx * dx + dy * dy));
            float nx = dx / d, ny = dy / d;

            float max_range = sp->moves[0].range;
            if (u->xp >= 25.0f && sp->moves[1].range > max_range) max_range = sp->moves[1].range;
            if (u->xp >= 75.0f && sp->moves[2].range > max_range) max_range = sp->moves[2].range;
            float desired_dist = (max_range > 120.0f) ? (max_range * 0.72f) : (sp->radius + SPECIES[t->display_species].radius + 4.0f);

            if (d > desired_dist) {
                want_vx = nx * move_speed;
                want_vy = ny * move_speed;
            } else if (max_range > 140.0f && d < max_range * 0.36f) {
                want_vx = -nx * move_speed * 0.55f;
                want_vy = -ny * move_speed * 0.55f;
            } else {
                float strafe = (float)u->flank_dir * 0.35f;
                want_vx = -ny * move_speed * strafe;
                want_vy =  nx * move_speed * strafe;
            }

            // Passive combat survival XP trickle
            u->xp += dt * 0.55f;

            if (u->attack_cd <= 0.0f && wk->n_attacks < MAX_CHUNK_ORDERS) {
                if (best_dist <= max_range + SPECIES[t->display_species].radius + 45.0f) {
                    wk->attacks[wk->n_attacks++] = (AttackOrder){i, target_idx, best_dist};
                }
            }
        } else {
            float gx = 0, gy = 0;
            if (find_macro_enemy_goal(sim, u, &gx, &gy)) {
                float dx = gx - u->x, dy = gy - u->y;
                float d = fmaxf(1.0f, sqrtf(dx * dx + dy * dy));
                want_vx = (dx / d) * move_speed;
                want_vy = (dy / d) * move_speed;
            } else if (sp->dex_id == 143 && u->hp < u->max_hp) {
                u->nap_timer += dt;
                if (u->nap_timer > 1.5f) u->hp = fminf(u->max_hp, u->hp + dt * 14.0f);
            }
        }

        // Heckswarm Capped Local Boids Separation (n_cnt < 5 -> O(1) even in 10,000-unit piles!)
        float sep_x = 0.0f, sep_y = 0.0f;
        int cx = clampi((int)(u->x / HASH_CELL), 0, HASH_W - 1);
        int cy = clampi((int)(u->y / HASH_CELL), 0, HASH_H - 1);
        int n_cnt = 0;
        for (int oy = -1; oy <= 1 && n_cnt < 5; oy++) {
            int ny_c = cy + oy;
            if (ny_c < 0 || ny_c >= HASH_H) continue;
            for (int ox = -1; ox <= 1 && n_cnt < 5; ox++) {
                int nx_c = cx + ox;
                if (nx_c < 0 || nx_c >= HASH_W) continue;
                int cur = sim->grid_head[ny_c * HASH_W + nx_c];
                while (cur >= 0 && n_cnt < 5) {
                    if (cur != i) {
                        const Unit *o = &sim->units[cur];
                        if (!o->fainting) {
                            float dx = u->x - o->x, dy = u->y - o->y;
                            float min_d = (sp->radius + SPECIES[o->display_species].radius) * 0.86f;
                            float d2 = dx * dx + dy * dy;
                            if (d2 > 0.01f && d2 < min_d * min_d) {
                                float d = sqrtf(d2);
                                float push = (min_d - d) / min_d;
                                sep_x += (dx / d) * push * 142.0f;
                                sep_y += (dy / d) * push * 142.0f;
                                n_cnt++;
                            }
                        }
                    }
                    cur = sim->grid_next[cur];
                }
            }
        }

        float accel = (surf == SURF_ICE && !sp->is_flying) ? 2.4f : 9.5f;
        u->vx += (want_vx + sep_x - u->vx) * clampf(dt * accel, 0.0f, 1.0f);
        u->vy += (want_vy + sep_y - u->vy) * clampf(dt * accel, 0.0f, 1.0f);

        u->x += (u->vx + u->kb_vx) * dt;
        u->y += (u->vy + u->kb_vy) * dt;
        u->kb_vx *= expf(-dt * kb_friction);
        u->kb_vy *= expf(-dt * kb_friction);

        if (fabsf(u->vx) > 12.0f) u->facing_x = (u->vx > 0.0f) ? 1.0f : -1.0f;
        float spd = hypotf(u->vx, u->vy);
        if (spd > 8.0f) u->hop_phase += dt * (7.5f + spd * 0.06f);

        u->x = clampf(u->x, 24.0f, (float)WORLD_W - 24.0f);
        u->y = clampf(u->y, 24.0f, (float)WORLD_H - 24.0f);
        (void)rng01(&rng);
    }

    wk->rng = rng;
    return NULL;
}

void sim_update(BattleSim *sim, float dt) {
    if (dt > 0.05f) dt = 0.05f;
    sim->time += dt;
    sim->tick_id++;
    if (sim->floater_cd > 0.0f) sim->floater_cd -= dt;
    if (sim->screen_shake > 0.0f) sim->screen_shake = fmaxf(0.0f, sim->screen_shake - dt * 18.0f);
    if (sim->bowling_combo_timer > 0.0f) {
        sim->bowling_combo_timer -= dt;
        if (sim->bowling_combo_timer <= 0.0f) sim->bowling_combo = 0;
    }

    // Smooth tactical zoom interpolation (always responsive even while paused!)
    sim->cam_zoom += (sim->target_zoom - sim->cam_zoom) * clampf(dt * 12.0f, 0.0f, 1.0f);

    // Update particles & floaters even when paused
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &sim->particles[i];
        if (!p->active) continue;
        p->life -= dt;
        if (p->life <= 0.0f) { p->active = false; continue; }
        p->vy += p->gravity * dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->vx *= (1.0f - dt * 2.2f);
    }
    for (int i = 0; i < MAX_FLOATERS; i++) {
        Floater *f = &sim->floaters[i];
        if (!f->active) continue;
        f->life -= dt;
        if (f->life <= 0.0f) { f->active = false; continue; }
        f->y += f->vy * dt;
        f->vy *= (1.0f - dt * 2.6f);
    }

    if (sim->paused) return;

    terrain_update(&sim->terrain, dt);
    build_sectors_and_hash(sim);

    // 1. Parallel Non-Deterministic Unit Stepping (multi-core on macOS, fast direct on WASM!)
    int n_threads = 1;
#if USE_PTHREADS
    if (sim->unit_count >= 512) n_threads = MAX_WORKERS;
#endif
    sim->worker_threads = n_threads;

    int chunk = (sim->unit_count + n_threads - 1) / n_threads;
    for (int t = 0; t < n_threads; t++) {
        g_workers[t].sim = sim;
        g_workers[t].start_idx = t * chunk;
        g_workers[t].end_idx = (t + 1) * chunk;
        if (g_workers[t].end_idx > sim->unit_count) g_workers[t].end_idx = sim->unit_count;
        g_workers[t].dt = dt;
        g_workers[t].rng = (uint32_t)(sim->tick_id * 2654435761u + (uint32_t)t * 97531u + 1u);
    }

#if USE_PTHREADS
    if (n_threads > 1) {
        pthread_t threads[MAX_WORKERS];
        for (int t = 1; t < n_threads; t++) {
            pthread_create(&threads[t], NULL, step_worker_chunk, &g_workers[t]);
        }
        step_worker_chunk(&g_workers[0]);
        for (int t = 1; t < n_threads; t++) {
            pthread_join(threads[t], NULL);
        }
    } else {
        step_worker_chunk(&g_workers[0]);
    }
#else
    step_worker_chunk(&g_workers[0]);
#endif

    // 2. Commit Emitted Domino Bowling Hits, Berry Pickups, and FireRed Attacks!
    for (int t = 0; t < n_threads; t++) {
        WorkerChunk *wk = &g_workers[t];

        // Commit Domino Bowling chain hits!
        for (int b = 0; b < wk->n_bowls; b++) {
            BowlOrder *bo = &wk->bowls[b];
            if (bo->target_idx < 0 || bo->target_idx >= sim->unit_count) continue;
            Unit *v = &sim->units[bo->target_idx];
            if (v->fainting || v->bowl_hit_tick == sim->tick_id) continue;
            v->bowl_hit_tick = sim->tick_id;
            v->hp -= bo->dmg;
            v->hit_flash = 0.85f;
            launch_unit_bowling(sim, v, bo->orig_attacker, bo->vx, bo->vy);
            spawn_burst(sim, v->x, v->y - 12.0f, (Color){255, 198, 72, 240}, 4, 115.0f, 3.6f);
            sim->bowling_combo++;
            sim->bowling_combo_timer = 1.6f;
            if (sim->bowling_combo == 4 || (sim->bowling_combo >= 8 && sim->bowling_combo % 6 == 0)) {
                char cbuf[24];
                snprintf(cbuf, sizeof(cbuf), "DOMINO x%d!", sim->bowling_combo);
                spawn_floater(sim, v->x, v->y - 36.0f, cbuf, (Color){248, 122, 24, 255}, 1.08f, true);
            }
            if (v->hp <= 0.0f) {
                v->hp = 0.0f;
                v->fainting = true;
                v->faint_timer = 0.34f;
                sim->total_ko++;
                sim->bowling_kills++;
                if (bo->orig_attacker >= 0 && bo->orig_attacker < sim->unit_count) {
                    grant_xp(sim, &sim->units[bo->orig_attacker], 18.0f);
                }
            }
        }

        // Commit Berry foraging heals!
        for (int b = 0; b < wk->n_berries; b++) {
            BerryOrder *be = &wk->berries[b];
            TerrainProp *pr = &sim->terrain.props[be->prop_idx];
            if (!pr->active || !pr->berries_ready || be->uidx >= sim->unit_count) continue;
            Unit *u = &sim->units[be->uidx];
            if (u->fainting) continue;
            pr->berries_ready = false;
            pr->regrow_timer = 11.0f;
            u->hp = fminf(u->max_hp, u->hp + u->max_hp * 0.35f);
            grant_xp(sim, u, 12.0f);
            spawn_burst(sim, u->x, u->y - 16.0f, (Color){98, 224, 118, 255}, 6, 72.0f, 3.5f);
            spawn_floater(sim, u->x, u->y - 34.0f, "+BERRY", (Color){54, 178, 86, 255}, 0.9f, false);
            audio_play(SFX_BERRY, 0.10f);
        }

        // Commit FireRed Attacks!
        for (int a = 0; a < wk->n_attacks; a++) {
            AttackOrder *ao = &wk->attacks[a];
            if (ao->uidx >= sim->unit_count || ao->tidx >= sim->unit_count) continue;
            Unit *u = &sim->units[ao->uidx];
            Unit *trg = &sim->units[ao->tidx];
            if (u->fainting || trg->fainting || u->attack_cd > 0.0f) continue;
            int mv_idx = choose_move_by_xp(u, trg, ao->dist);
            float eff_range = SPECIES[u->display_species].moves[mv_idx].range + SPECIES[trg->display_species].radius;
            if (ao->dist <= eff_range) {
                execute_move(sim, ao->uidx, ao->tidx, mv_idx);
            }
        }
    }

    // 3. Prop Collisions (Trees, Boulders, Voltorb Traps) via Spatial Hash!
    for (int p = 0; p < MAX_PROPS; p++) {
        TerrainProp *pr = &sim->terrain.props[p];
        if (!pr->active || (pr->type != PROP_WALL && pr->type != PROP_TREE && pr->type != PROP_TRAP)) continue;
        int near[64];
        int n_near = 0;
        query_hash_circle(sim, pr->x, pr->y, pr->radius + 28.0f, near, &n_near, 64);
        for (int k = 0; k < n_near; k++) {
            Unit *u = &sim->units[near[k]];
            const SpeciesDef *sp = &SPECIES[u->display_species];
            if (sp->is_flying) continue;
            float dx = u->x - pr->x, dy = u->y - pr->y;
            float d = sqrtf(dx * dx + dy * dy);
            if (pr->type == PROP_TRAP && pr->armed && pr->arm_timer <= 0.0f) {
                if (d < sp->radius + pr->radius) {
                    pr->armed = false;
                    pr->active = false;
                    sim->terrain.prop_count--;
                    detonate_explosion(sim, -1, pr->x, pr->y - 8.0f, 104.0f, 76.0f, 440.0f, TYPE_ELECTRIC);
                    break;
                }
            } else if (pr->type == PROP_WALL || pr->type == PROP_TREE) {
                float min_d = sp->radius + pr->radius * 0.85f;
                if (d > 0.01f && d < min_d) {
                    float overlap = min_d - d;
                    u->x += (dx / d) * overlap;
                    u->y += (dy / d) * overlap;
                    if (sp->is_heavy && (u->vx * u->vx + u->vy * u->vy) > 700.0f) {
                        pr->hp -= dt * 48.0f;
                        pr->shake = 0.5f;
                        if (pr->hp <= 0.0f) {
                            pr->active = false;
                            sim->terrain.prop_count--;
                            spawn_burst(sim, pr->x, pr->y - 16.0f,
                                        (pr->type == PROP_TREE) ? (Color){78, 168, 72, 255} : (Color){144, 140, 148, 255},
                                        10, 130.0f, 4.5f);
                            break;
                        }
                    }
                }
            }
        }
    }

    // 4. Water wake ripples & launched smoke trails (lightweight visual polish!)
    for (int i = 0; i < sim->unit_count; i++) {
        Unit *u = &sim->units[i];
        if (u->fainting) continue;
        if (u->launched && (sim->tick_id & 1)) {
            spawn_particle(sim, u->x, u->y - 10.0f, -u->kb_vx * 0.1f, -u->kb_vy * 0.1f - 12.0f,
                           4.0f, 0.24f, (Color){236, 224, 206, 200}, -12.0f, false);
        }
        if (sim->unit_count < 1500 && !SPECIES[u->display_species].is_flying &&
            terrain_surface_at(&sim->terrain, u->x, u->y) == SURF_WATER) {
            u->ripple_timer -= dt;
            if (u->ripple_timer <= 0.0f) {
                u->ripple_timer = 0.38f;
                spawn_particle(sim, u->x, u->y, 0, 0, SPECIES[u->display_species].radius * 0.85f, 0.40f,
                               (Color){205, 242, 255, 160}, 0.0f, true);
            }
        }
    }

    // 5. Update Projectiles (spatial-hash collision -> O(1) per projectile!)
    for (int i = 0; i < MAX_PROJ; i++) {
        Projectile *pr = &sim->projs[i];
        if (!pr->active) continue;

        pr->life -= dt;
        if (pr->life <= 0.0f) { pr->active = false; continue; }

        pr->x += pr->vx * dt;
        pr->y += pr->vy * dt;
        pr->spin += dt * 11.0f;

        if (sim->unit_count < 2500 && frand01() < 0.38f) {
            Color tc = poke_type_color(pr->type);
            spawn_particle(sim, pr->x + frand_range(-3, 3), pr->y + frand_range(-3, 3),
                           -pr->vx * 0.12f, -pr->vy * 0.12f - 10.0f,
                           pr->radius * 0.36f, 0.20f, tc, 0.0f, false);
        }

        if (pr->type == TYPE_FIRE)  terrain_ignite_area(&sim->terrain, pr->x, pr->y + 10.0f, pr->radius + 6.0f);
        if (pr->type == TYPE_ICE)   terrain_freeze_area(&sim->terrain, pr->x, pr->y + 10.0f, pr->radius + 4.0f);
        if (pr->type == TYPE_WATER) terrain_cool_lava_area(&sim->terrain, pr->x, pr->y + 10.0f, pr->radius + 6.0f);

        if (pr->x < -30 || pr->x > WORLD_W + 30 || pr->y < -30 || pr->y > WORLD_H + 30) {
            pr->active = false;
            continue;
        }

        // Prop hit
        bool stopped = false;
        for (int p = 0; p < MAX_PROPS; p++) {
            TerrainProp *prop = &sim->terrain.props[p];
            if (!prop->active || (prop->type != PROP_TRAP && prop->type != PROP_WALL)) continue;
            float d = hypotf(pr->x - prop->x, (pr->y + 8.0f) - prop->y);
            if (prop->type == PROP_TRAP && prop->armed && d < pr->radius + prop->radius + 4.0f) {
                prop->armed = false;
                prop->active = false;
                sim->terrain.prop_count--;
                detonate_explosion(sim, pr->owner_idx, prop->x, prop->y - 8.0f, 102.0f, 74.0f, 420.0f, TYPE_ELECTRIC);
                stopped = true;
                break;
            } else if (prop->type == PROP_WALL && d < pr->radius + prop->radius * 0.85f) {
                prop->hp -= pr->power * 0.65f;
                prop->hit_flash = 0.8f;
                prop->shake = 0.7f;
                spawn_burst(sim, pr->x, pr->y, poke_type_color(pr->type), 4, 75.0f, 3.0f);
                if (prop->hp <= 0.0f) { prop->active = false; sim->terrain.prop_count--; }
                if (!pr->piercing) { stopped = true; break; }
            }
        }
        if (stopped) { pr->active = false; continue; }

        // O(1) Spatial-hash enemy hit check!
        float spd = fmaxf(1.0f, hypotf(pr->vx, pr->vy));
        float pnx = pr->vx / spd, pny = pr->vy / spd;
        int near[32];
        int n_near = 0;
        query_hash_circle(sim, pr->x, pr->y + 12.0f, pr->radius + 26.0f, near, &n_near, 32);

        for (int k = 0; k < n_near; k++) {
            int j = near[k];
            if (j == pr->owner_idx) continue;
            Unit *u = &sim->units[j];
            bool is_enemy = sim->team_battle ? (u->team != pr->owner_team) : (u->species_id != pr->owner_species);
            if (!is_enemy) continue;

            if (hypotf(pr->x - u->x, pr->y - (u->y - 14.0f)) <= pr->radius + SPECIES[u->display_species].radius * 0.88f) {
                apply_damage(sim, pr->owner_idx, j, pr->type, pr->power, pr->knockback,
                             pnx, pny, pr->status, pr->status_chance);
                if (pr->type == TYPE_ELECTRIC) conduct_water_lightning(sim, pr->owner_idx, u->x, u->y, pr->power);
                if (pr->is_fire_blast || pr->radius >= 20.0f) {
                    spawn_ring(sim, pr->x, pr->y, pr->radius * 2.2f, pr->type, 0.30f, true);
                    int spl[64];
                    int n_spl = 0;
                    query_hash_circle(sim, pr->x, pr->y + 12.0f, pr->radius * 2.2f, spl, &n_spl, 64);
                    for (int s = 0; s < n_spl; s++) {
                        int m = spl[s];
                        if (m == j || m == pr->owner_idx) continue;
                        Unit *o = &sim->units[m];
                        bool en2 = sim->team_battle ? (o->team != pr->owner_team) : (o->species_id != pr->owner_species);
                        if (!en2) continue;
                        apply_damage(sim, pr->owner_idx, m, pr->type, pr->power * 0.55f,
                                     pr->knockback * 0.72f, pnx, pny, pr->status, pr->status_chance * 0.5f);
                    }
                }
                pr->active = false;
                break;
            }
        }
    }

    // 6. Swap-Remove Dead Fainted Units (Heckswarm O(N) compaction, zero dead-slot scans!)
    int wi = 0;
    while (wi < sim->unit_count) {
        if (sim->units[wi].fainting && sim->units[wi].faint_timer <= 0.0f) {
            sim->units[wi] = sim->units[--sim->unit_count];
        } else {
            wi++;
        }
    }

    // 7. Update Beams & Rings
    for (int i = 0; i < MAX_BEAMS; i++) {
        if (!sim->beams[i].active) continue;
        sim->beams[i].life -= dt;
        if (sim->beams[i].life <= 0.0f) sim->beams[i].active = false;
    }
    for (int i = 0; i < MAX_RINGS; i++) {
        RingVfx *r = &sim->rings[i];
        if (!r->active) continue;
        r->life -= dt;
        if (r->life <= 0.0f) { r->active = false; continue; }
        float t = 1.0f - (r->life / r->max_life);
        r->radius = 8.0f + (r->max_radius - 8.0f) * (1.0f - (1.0f - t) * (1.0f - t));
    }

    sim_rebuild_roster(sim);

    // 8. Team Battle History & Victory Detection
    if (sim->team_battle && sim->tb_running) {
        if (sim->tb_winner == TEAM_NONE) {
            sim->tb_elapsed += dt;
            sim->tb_sample_timer += dt;
            if (sim->tb_sample_timer >= 0.25f) {
                sim->tb_sample_timer -= 0.25f;
                tb_record_sample(sim);
            }
            if ((sim->total_red == 0 && sim->total_blue > 0) ||
                (sim->total_blue == 0 && sim->total_red > 0)) {
                tb_record_sample(sim);
                sim->tb_winner = (sim->total_red > 0) ? TEAM_RED : TEAM_BLUE;
                sim->tb_victory_delay = 0.55f;
                float best_xp = -1.0f;
                sim->tb_mvp_species = -1;
                sim->tb_mvp_level = 1;
                for (int i = 0; i < sim->unit_count; i++) {
                    if (sim->units[i].fainting) continue;
                    if (sim->units[i].team == sim->tb_winner && sim->units[i].xp > best_xp) {
                        best_xp = sim->units[i].xp;
                        sim->tb_mvp_species = sim->units[i].species_id;
                        sim->tb_mvp_level = sim->units[i].level;
                    }
                }
                audio_play(SFX_LEVEL_UP, 0.0f);
            }
        } else if (!sim->tb_victory_open) {
            sim->tb_victory_delay -= dt;
            if (sim->tb_victory_delay <= 0.0f) {
                sim->tb_victory_open = true;
                sim->tb_running = false;
                sim->paused = true;
            }
        }
    }
}

// ==================== O(N) COUNTING-BUCKET Y-SORT + FRUSTUM-CULLED RENDERING ====================

#define Y_BUCKET_STEP 8
#define Y_BUCKETS ((WORLD_H / Y_BUCKET_STEP) + 2)

static int32_t g_y_head[Y_BUCKETS];
static int32_t g_y_next[MAX_UNITS + MAX_PROPS];
static uint8_t g_y_kind[MAX_UNITS + MAX_PROPS]; // 0 = prop, 1 = unit
static int32_t g_y_idx[MAX_UNITS + MAX_PROPS];

static void draw_unit_px_shadow(float cx, float cy, float rx, float ry, Color col) {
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

static void draw_pixel_star(int cx, int cy) {
    Color out  = {120,  68,  10, 255};
    Color gold = {255, 214,  38, 255};
    Color hi   = {255, 248, 178, 255};
    DrawRectangle(cx - 2, cy - 6, 4, 12, out);
    DrawRectangle(cx - 6, cy - 2, 12, 4, out);
    DrawRectangle(cx - 4, cy - 4, 8, 8, out);
    DrawRectangle(cx - 1, cy - 5, 2, 10, gold);
    DrawRectangle(cx - 5, cy - 1, 10, 2, gold);
    DrawRectangle(cx - 3, cy - 3, 6, 6, gold);
    DrawRectangle(cx - 4, cy + 2, 2, 2, gold);
    DrawRectangle(cx + 2, cy + 2, 2, 2, gold);
    DrawRectangle(cx - 1, cy - 3, 2, 2, hi);
}

static void draw_unit(const BattleSim *sim, const Unit *u, bool dense_lod) {
    const SpeciesDef *sp = &SPECIES[u->display_species];
    const SpeciesSprite *spr = &SPECIES_SPRITES[u->display_species];

    float alpha = u->fainting ? clampf(u->faint_timer / 0.36f, 0.0f, 1.0f) : 1.0f;
    float spd = hypotf(u->vx, u->vy);

    float hover = sp->is_flying ? (10.0f + sinf(sim->time * 5.2f + u->hop_phase) * 3.5f) : 0.0f;
    float hop   = (!sp->is_flying && spd > 8.0f) ? (fabsf(sinf(u->hop_phase)) * 5.2f) : 0.0f;
    if (u->launched) hop = 9.0f; // Airborne tumble arc during Domino Bowling!
    if (u->status == STATUS_FREEZE) hop = 0.0f;

    float sx_scale = 1.0f, sy_scale = 1.0f;
    if (!sp->is_flying && spd > 8.0f && u->status != STATUS_FREEZE && !u->launched) {
        float s = sinf(u->hop_phase * 2.0f) * 0.055f;
        sx_scale = 1.0f - s;
        sy_scale = 1.0f + s;
    }

    float px = u->x + u->lunge_x;
    float py = u->y + u->lunge_y;

    // 1. Terrain-aware pixel shadow (simplified single rect in dense 2,000+ satellite LOD!)
    float sh_shrink = 1.0f - clampf((hover + hop) * 0.015f, 0.0f, 0.30f);
    float sh_rx = sp->radius * 0.96f * sh_shrink;
    float sh_ry = sp->radius * 0.38f * sh_shrink;

    if (!dense_lod) {
        SurfaceType under = terrain_surface_at(&sim->terrain, u->x, u->y);
        if (!sp->is_flying && under == SURF_WATER) {
            float rip = 1.0f + 0.14f * sinf(sim->time * 4.5f + u->hop_phase);
            DrawEllipseLines((int)u->x, (int)(u->y + 1.0f), sh_rx * 1.15f * rip, sh_ry * 1.15f * rip,
                             (Color){216, 246, 255, (unsigned char)(215 * alpha)});
            draw_unit_px_shadow(u->x, u->y + 1.0f, sh_rx * 0.85f, sh_ry * 0.85f,
                                (Color){24, 72, 134, (unsigned char)(70 * alpha)});
        } else if (under != SURF_LAVA || sp->is_flying) {
            Color sh_col = (under == SURF_GRASS)
                           ? (Color){36, 86, 40, (unsigned char)(78 * alpha * sh_shrink)}
                           : (Color){26, 30, 40, (unsigned char)(46 * alpha * sh_shrink)};
            draw_unit_px_shadow(u->x, u->y + 1.0f, sh_rx, sh_ry, sh_col);
        }
    } else {
        DrawRectangle((int)(u->x - sh_rx * 0.8f), (int)(u->y - 2), (int)(sh_rx * 1.6f), 4, (Color){26, 30, 40, 42});
    }

    // 2. Bold high-contrast Team Battle medallion
    if (sim->team_battle && !u->fainting) {
        Color fill_c = (u->team == TEAM_RED) ? (Color){236, 56, 50, 235} : (Color){38, 108, 238, 235};
        float rx = sh_rx + 5.0f, ry = sh_ry + 2.5f;
        if (!dense_lod) {
            DrawEllipseLines((int)u->x, (int)(u->y + 1.0f), rx + 1.5f, ry + 1.5f, (Color){255, 255, 255, 230});
        }
        DrawEllipseLines((int)u->x, (int)(u->y + 1.0f), rx, ry, fill_c);
    }

    // 3. Official FireRed Sprite
    if (spr->loaded) {
        float base_scale = 1.18f * sp->scale;
        float draw_w = spr->trim_w * base_scale * sx_scale;
        float draw_h = spr->trim_h * base_scale * sy_scale;

        bool flip = sp->faces_left ? (u->facing_x > 0.0f) : (u->facing_x < 0.0f);
        Rectangle src = {
            (float)spr->trim_x, (float)spr->trim_y,
            flip ? -(float)spr->trim_w : (float)spr->trim_w,
            (float)spr->trim_h
        };
        Rectangle dst = {px, py - hover - hop, draw_w, draw_h};
        Vector2 origin = {draw_w * 0.5f, draw_h - 1.0f};

        float rot = 0.0f;
        if (u->launched) {
            rot = u->spin_angle;
            origin = (Vector2){draw_w * 0.5f, draw_h * 0.5f};
            dst.y -= draw_h * 0.45f;
        } else if (u->fainting) {
            rot = (1.0f - alpha) * 75.0f * u->facing_x;
        } else if (!sp->is_flying && spd > 12.0f) {
            rot = sinf(u->hop_phase) * 4.8f;
        }

        Color tint = WHITE;
        if (u->is_ditto_copy) tint = (Color){255, 204, 240, 255};
        if (u->status == STATUS_POISON) tint = (Color){222, 186, 248, 255};
        else if (u->status == STATUS_BURN) tint = (Color){255, 206, 178, 255};
        else if (u->status == STATUS_FREEZE) tint = (Color){180, 234, 255, 255};
        if (u->hit_flash > 0.25f) {
            sx_scale *= (1.0f + 0.12f * u->hit_flash);
            sy_scale *= (1.0f - 0.10f * u->hit_flash);
            draw_w = spr->trim_w * base_scale * sx_scale;
            draw_h = spr->trim_h * base_scale * sy_scale;
            dst.width = draw_w; dst.height = draw_h;
            if (!u->launched) origin = (Vector2){draw_w * 0.5f, draw_h - 1.0f};
            tint = (Color){255, 168, 152, 255};
        }
        tint.a = (unsigned char)(255.0f * alpha);

        DrawTexturePro(spr->tex, src, dst, origin, rot, tint);

        if (u->status == STATUS_FREEZE && !u->fainting) {
            int ix = (int)(px - draw_w * 0.48f), iy = (int)(py - hover - draw_h * 0.96f);
            int iw = (int)(draw_w * 0.96f), ih = (int)(draw_h * 0.98f);
            DrawRectangle(ix, iy, iw, ih, (Color){156, 226, 255, 118});
            DrawRectangleLinesEx((Rectangle){(float)ix, (float)iy, (float)iw, (float)ih}, 2.0f, (Color){224, 248, 255, 235});
        }
    }
}

static void draw_unit_overlays(const BattleSim *sim, float vx0, float vy0, float vx1, float vy1) {
    // Skip tiny per-unit bars when zoomed far out into satellite view (>1,500 visible!)
    if (sim->cam_zoom < 0.55f && sim->unit_count > 1200) return;

    for (int i = 0; i < sim->unit_count; i++) {
        const Unit *u = &sim->units[i];
        if (u->fainting) continue;
        if (u->x < vx0 || u->x > vx1 || u->y < vy0 || u->y > vy1) continue;

        const SpeciesDef *sp = &SPECIES[u->display_species];
        const SpeciesSprite *spr = &SPECIES_SPRITES[u->display_species];
        if (!spr->loaded) continue;

        bool show_hp = (u->hp < u->max_hp * 0.99f);
        if (!show_hp && u->level < 3) continue;

        float spd = hypotf(u->vx, u->vy);
        float hover = sp->is_flying ? (10.0f + sinf(sim->time * 5.2f + u->hop_phase) * 3.5f) : 0.0f;
        float hop   = (!sp->is_flying && spd > 8.0f) ? (fabsf(sinf(u->hop_phase)) * 5.2f) : 0.0f;
        if (u->status == STATUS_FREEZE) hop = 0.0f;

        float draw_h = spr->trim_h * 1.18f * sp->scale;
        int px = (int)roundf(u->x + u->lunge_x);
        int top_y = (int)roundf(u->y + u->lunge_y - hover - hop - draw_h);

        if (show_hp) {
            int bw = (int)clampf(sp->radius * 1.6f, 24.0f, 38.0f);
            int bh = 4;
            int bx = px - bw / 2;
            int by = top_y - 7;
            float frac = clampf(u->hp / u->max_hp, 0.0f, 1.0f);
            int fill_w = (int)roundf((float)bw * frac);
            if (fill_w < 1 && u->hp > 0.0f) fill_w = 1;
            Color hp_col = (frac > 0.5f) ? (Color){62, 204, 82, 255}
                         : (frac > 0.22f ? (Color){248, 188, 32, 255} : (Color){236, 62, 52, 255});
            DrawRectangle(bx - 1, by - 1, bw + 2, bh + 2, (Color){24, 26, 34, 240});
            DrawRectangle(bx, by, bw, bh, (Color){56, 60, 72, 240});
            DrawRectangle(bx, by, fill_w, bh, hp_col);
            DrawRectangle(bx, by, fill_w, 1, (Color){255, 255, 255, 90});
        }
        if (u->level >= 3) {
            int sy = top_y - (show_hp ? 15 : 8);
            if (u->level >= 5) { draw_pixel_star(px - 6, sy); draw_pixel_star(px + 6, sy); }
            else               { draw_pixel_star(px, sy); }
        }
    }
}

static void draw_projectile(const Projectile *pr) {
    Color c = poke_type_color(pr->type);
    Color dk = poke_type_dark_color(pr->type);
    int x = ((int)roundf(pr->x) / 2) * 2;
    int y = ((int)roundf(pr->y) / 2) * 2;
    int r = (int)fmaxf(4.0f, roundf(pr->radius * 0.78f));

    if (pr->is_fire_blast) {
        for (int k = 0; k < 5; k++) {
            float a = pr->spin * 0.35f + k * 1.256637f;
            for (int step = 2; step <= r + 4; step += 4) {
                int sx = x + ((int)(cosf(a) * step) / 2) * 2;
                int sy = y + ((int)(sinf(a) * step) / 2) * 2;
                DrawRectangle(sx - 4, sy - 4, 8, 8, (Color){228, 68, 18, 245});
                DrawRectangle(sx - 2, sy - 2, 4, 4, (Color){255, 212, 64, 255});
            }
        }
        DrawRectangle(x - 6, y - 6, 12, 12, (Color){255, 242, 148, 255});
    } else if (pr->type == TYPE_WATER) {
        DrawRectangle(x - r,     y - r + 2, r * 2,     r * 2 - 4, (Color){32, 98, 182, 255});
        DrawRectangle(x - r + 2, y - r,     r * 2 - 4, r * 2,     (Color){32, 98, 182, 255});
        DrawRectangle(x - r + 2, y - r + 2, r * 2 - 4, r * 2 - 4, (Color){68, 174, 250, 255});
        DrawRectangle(x - r + 3, y - r + 3, (int)fmaxf(2, r / 2), (int)fmaxf(2, r / 2), (Color){232, 250, 255, 255});
    } else if (pr->type == TYPE_GRASS) {
        int phase = ((int)(pr->spin * 2.5f)) & 3;
        Color l_out = {28, 88, 36, 255}, l_mid = {78, 188, 66, 255}, l_hi = {164, 236, 106, 255};
        if (phase == 0 || phase == 2) {
            DrawRectangle(x - 8, y - 2, 16, 4, l_out); DrawRectangle(x - 6, y - 4, 12, 8, l_out);
            DrawRectangle(x - 6, y - 2, 12, 4, l_mid); DrawRectangle(x - 4, y - 2, 6, 2, l_hi);
        } else {
            DrawRectangle(x - 2, y - 8, 4, 16, l_out); DrawRectangle(x - 4, y - 6, 8, 12, l_out);
            DrawRectangle(x - 2, y - 6, 4, 12, l_mid); DrawRectangle(x - 2, y - 4, 2, 6, l_hi);
        }
    } else if (pr->type == TYPE_GHOST) {
        DrawRectangle(x - r - 2, y - r,     r * 2 + 4, r * 2,     (Color){132, 78, 196, 190});
        DrawRectangle(x - r,     y - r - 2, r * 2,     r * 2 + 4, (Color){132, 78, 196, 190});
        DrawRectangle(x - r + 2, y - r + 2, r * 2 - 4, r * 2 - 4, (Color){44, 22, 82, 255});
        DrawRectangle(x - 2,     y - 2,     4,         4,         (Color){206, 158, 255, 255});
    } else if (pr->type == TYPE_ROCK) {
        DrawRectangle(x - r,     y - r + 2, r * 2,     r * 2 - 4, (Color){68, 60, 54, 255});
        DrawRectangle(x - r + 2, y - r,     r * 2 - 4, r * 2,     (Color){68, 60, 54, 255});
        DrawRectangle(x - r + 2, y - r + 2, r * 2 - 4, r * 2 - 4, (Color){164, 148, 118, 255});
        DrawRectangle(x - r + 2, y - r + 2, r - 2,     r - 2,     (Color){210, 198, 174, 255});
    } else if (pr->type == TYPE_NORMAL) {
        draw_pixel_star(x, y);
    } else if (pr->type == TYPE_FIRE) {
        DrawRectangle(x - r,     y - r + 2, r * 2,     r * 2 - 4, (Color){196, 48, 18, 255});
        DrawRectangle(x - r + 2, y - r,     r * 2 - 4, r * 2,     (Color){196, 48, 18, 255});
        DrawRectangle(x - r + 2, y - r + 2, r * 2 - 4, r * 2 - 4, (Color){250, 124, 28, 255});
        DrawRectangle(x - r / 2, y - r / 2, r,         r,         (Color){255, 232, 98, 255});
    } else if (pr->type == TYPE_ICE) {
        DrawRectangle(x - r,     y - 2,     r * 2,     4,         (Color){66, 146, 206, 255});
        DrawRectangle(x - 2,     y - r,     4,         r * 2,     (Color){66, 146, 206, 255});
        DrawRectangle(x - r + 2, y - r + 2, r * 2 - 4, r * 2 - 4, (Color){174, 238, 255, 255});
        DrawRectangle(x - 2,     y - 2,     4,         4,         WHITE);
    } else {
        DrawRectangle(x - r,     y - r + 2, r * 2,     r * 2 - 4, dk);
        DrawRectangle(x - r + 2, y - r,     r * 2 - 4, r * 2,     dk);
        DrawRectangle(x - r + 2, y - r + 2, r * 2 - 4, r * 2 - 4, c);
        DrawRectangle(x - 2,     y - 2,     4,         4,         WHITE);
    }
}

static void draw_beam(const BeamVfx *b) {
    float t = clampf(b->life / b->max_life, 0.0f, 1.0f);
    Color c = poke_type_color(b->type);
    Color dk = poke_type_dark_color(b->type);

    if (b->is_lightning) {
        const int segs = 8;
        Vector2 prev = {b->x0, b->y0};
        unsigned int rng = (unsigned int)b->seed;
        for (int s = 1; s <= segs; s++) {
            float frac = (float)s / (float)segs;
            float lx = b->x0 + (b->x1 - b->x0) * frac;
            float ly = b->y0 + (b->y1 - b->y0) * frac;
            if (s < segs) {
                rng = rng * 1664525u + 1013904223u;
                float jx = (((float)(rng & 255) / 127.5f) - 1.0f) * 16.0f;
                rng = rng * 1664525u + 1013904223u;
                float jy = (((float)(rng & 255) / 127.5f) - 1.0f) * 14.0f;
                lx = floorf((lx + jx) * 0.5f) * 2.0f;
                ly = floorf((ly + jy) * 0.5f) * 2.0f;
            }
            Vector2 cur = {lx, ly};
            DrawLineEx(prev, cur, b->width * 2.2f * t, (Color){184, 128, 12, (unsigned char)(165 * t)});
            DrawLineEx(prev, cur, b->width * 1.45f * t, (Color){255, 214, 38, (unsigned char)(245 * t)});
            DrawLineEx(prev, cur, b->width * 0.65f * t, (Color){255, 255, 232, (unsigned char)(255 * t)});
            prev = cur;
        }
        int ix = ((int)b->x1 / 2) * 2, iy = ((int)b->y1 / 2) * 2;
        int br = (int)(12.0f * t);
        DrawRectangle(ix - br, iy - 2, br * 2, 4, (Color){255, 248, 178, (unsigned char)(245 * t)});
        DrawRectangle(ix - 2, iy - br, 4, br * 2, (Color){255, 248, 178, (unsigned char)(245 * t)});
    } else {
        Vector2 p0 = {b->x0, b->y0}, p1 = {b->x1, b->y1};
        DrawLineEx(p0, p1, b->width * 1.95f * t, (Color){dk.r, dk.g, dk.b, (unsigned char)(140 * t)});
        DrawLineEx(p0, p1, b->width * 1.35f * t, (Color){c.r, c.g, c.b, (unsigned char)(240 * t)});
        DrawLineEx(p0, p1, b->width * 0.55f * t, (Color){255, 255, 255, (unsigned char)(250 * t)});
        int ox = ((int)b->x0 / 2) * 2, oy = ((int)b->y0 / 2) * 2;
        int orad = (int)(b->width * 0.85f * t);
        DrawRectangle(ox - orad, oy - orad, orad * 2, orad * 2, (Color){255, 255, 255, (unsigned char)(220 * t)});
    }
}

static void draw_pixel_shockwave(const RingVfx *r) {
    float t = clampf(r->life / r->max_life, 0.0f, 1.0f);
    Color c = poke_type_color(r->type);
    Color dk = poke_type_dark_color(r->type);
    int segs = 24;
    for (int s = 0; s < segs; s++) {
        float ang = (float)s * (6.283185f / (float)segs) + (1.0f - t) * 0.6f;
        int px = ((int)(r->x + cosf(ang) * r->radius) / 2) * 2;
        int py = ((int)(r->y + sinf(ang) * r->radius * 0.72f) / 2) * 2;
        int sz = (s & 1) ? 4 : 6;
        DrawRectangle(px - sz / 2 - 1, py - sz / 2 - 1, sz + 2, sz + 2, (Color){dk.r, dk.g, dk.b, (unsigned char)(195 * t)});
        DrawRectangle(px - sz / 2,     py - sz / 2,     sz,     sz,     (Color){c.r, c.g, c.b, (unsigned char)(245 * t)});
        if ((s & 3) == 0) DrawRectangle(px - 1, py - 1, 2, 2, (Color){255, 255, 255, (unsigned char)(230 * t)});
    }
}

void sim_render(BattleSim *sim, Font ui_font) {
    // Compute exact visible world frustum for instant culling!
    float half_w = (sim->view_w * 0.5f) / fmaxf(sim->cam_zoom, 0.1f) + 96.0f;
    float half_h = (sim->view_h * 0.5f) / fmaxf(sim->cam_zoom, 0.1f) + 96.0f;
    float vx0 = sim->cam_x - half_w, vx1 = sim->cam_x + half_w;
    float vy0 = sim->cam_y - half_h, vy1 = sim->cam_y + half_h;

    // 1. Subtle crisp arena perimeter border (visible when zoomed out into Satellite View!)
    DrawRectangleLinesEx((Rectangle){8, 8, WORLD_W - 16, WORLD_H - 16}, 3.0f, (Color){228, 232, 240, 220});

    // 2. Ground Terrain Surfaces
    terrain_draw_surfaces(&sim->terrain, sim->time);

    // 3. Team Battle world-space divider & side tint
    if (sim->team_battle) {
        float mid = WORLD_W * 0.5f;
        for (int y = 32; y < WORLD_H - 32; y += 22) {
            DrawRectangle((int)mid - 1, y, 3, 12, (Color){184, 192, 208, 170});
        }
        DrawRectangleGradientH(8, 8, 28, WORLD_H - 16, (Color){236, 68, 62, 34}, BLANK);
        DrawRectangleGradientH(WORLD_W - 36, 8, 28, WORLD_H - 16, BLANK, (Color){44, 118, 240, 34});
    }

    // 4. Pixel Shockwave Rings
    for (int i = 0; i < MAX_RINGS; i++) {
        const RingVfx *r = &sim->rings[i];
        if (!r->active) continue;
        if (r->x + r->max_radius < vx0 || r->x - r->max_radius > vx1 ||
            r->y + r->max_radius < vy0 || r->y - r->max_radius > vy1) continue;
        draw_pixel_shockwave(r);
    }

    // 5. Water ripple rings
    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle *p = &sim->particles[i];
        if (!p->active || !p->is_ring) continue;
        if (p->x < vx0 || p->x > vx1 || p->y < vy0 || p->y > vy1) continue;
        float t = clampf(p->life / p->max_life, 0.0f, 1.0f);
        float r = p->size * (1.0f + (1.0f - t) * 0.85f);
        DrawEllipseLines((int)p->x, (int)p->y, r, r * 0.45f,
                         (Color){222, 248, 255, (unsigned char)(190 * t)});
    }

    // 6. O(N) LINEAR COUNTING-BUCKET Y-SORT (ZERO qsort overhead for 16,384 units!)
    for (int b = 0; b < Y_BUCKETS; b++) g_y_head[b] = -1;
    int node_cnt = 0;

    for (int i = 0; i < MAX_PROPS; i++) {
        const TerrainProp *p = &sim->terrain.props[i];
        if (!p->active) continue;
        if (p->x < vx0 || p->x > vx1 || p->y < vy0 || p->y > vy1) continue;
        int b = clampi((int)(p->y / Y_BUCKET_STEP), 0, Y_BUCKETS - 1);
        g_y_kind[node_cnt] = 0;
        g_y_idx[node_cnt] = i;
        g_y_next[node_cnt] = g_y_head[b];
        g_y_head[b] = node_cnt++;
    }
    int vis_units = 0;
    for (int i = 0; i < sim->unit_count; i++) {
        const Unit *u = &sim->units[i];
        if (u->x < vx0 || u->x > vx1 || u->y < vy0 || u->y > vy1) continue;
        int b = clampi((int)(u->y / Y_BUCKET_STEP), 0, Y_BUCKETS - 1);
        g_y_kind[node_cnt] = 1;
        g_y_idx[node_cnt] = i;
        g_y_next[node_cnt] = g_y_head[b];
        g_y_head[b] = node_cnt++;
        vis_units++;
    }

    bool dense_lod = (vis_units > 1200 || sim->cam_zoom < 0.56f);
    for (int b = 0; b < Y_BUCKETS; b++) {
        int cur = g_y_head[b];
        while (cur >= 0) {
            if (g_y_kind[cur] == 0) {
                terrain_draw_prop(&sim->terrain, &sim->terrain.props[g_y_idx[cur]], sim->time);
            } else {
                draw_unit(sim, &sim->units[g_y_idx[cur]], dense_lod);
            }
            cur = g_y_next[cur];
        }
    }

    // 7. Post-Sprite Overlays (Zero-Flicker HP Bars + Crisp Pixel Stars)
    draw_unit_overlays(sim, vx0, vy0, vx1, vy1);

    // 8. Projectiles & Beams
    for (int i = 0; i < MAX_PROJ; i++) {
        const Projectile *pr = &sim->projs[i];
        if (!pr->active) continue;
        if (pr->x < vx0 || pr->x > vx1 || pr->y < vy0 || pr->y > vy1) continue;
        draw_projectile(pr);
    }
    for (int i = 0; i < MAX_BEAMS; i++) {
        if (sim->beams[i].active) draw_beam(&sim->beams[i]);
    }

    // 9. Pixel Square Sparks
    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle *p = &sim->particles[i];
        if (!p->active || p->is_ring) continue;
        if (p->x < vx0 || p->x > vx1 || p->y < vy0 || p->y > vy1) continue;
        float t = clampf(p->life / p->max_life, 0.0f, 1.0f);
        int sz = ((int)fmaxf(2.0f, roundf(p->size * (0.45f + 0.55f * t))) / 2) * 2;
        if (sz < 2) sz = 2;
        int px = ((int)p->x / 2) * 2;
        int py = ((int)p->y / 2) * 2;
        DrawRectangle(px - sz / 2, py - sz / 2, sz, sz,
                      (Color){p->col.r, p->col.g, p->col.b, (unsigned char)(p->col.a * t)});
    }

    // 10. Crisp 2px Dark-Outlined Floating Combat Callouts
    for (int i = 0; i < MAX_FLOATERS; i++) {
        const Floater *f = &sim->floaters[i];
        if (!f->active) continue;
        if (f->x < vx0 || f->x > vx1 || f->y < vy0 || f->y > vy1) continue;
        float t = clampf(f->life / f->max_life, 0.0f, 1.0f);
        float a = clampf(t * 2.4f, 0.0f, 1.0f);
        float fsz = (14.5f * f->scale) / fmaxf(sim->cam_zoom, 0.55f);
        Vector2 sz = MeasureTextEx(ui_font, f->text, fsz, 0.5f);
        Vector2 pos = {floorf(f->x - sz.x * 0.5f), floorf(f->y)};
        Color out = {24, 24, 30, (unsigned char)(245 * a)};
        const float offs[8][2] = {{-1.8f,0},{1.8f,0},{0,-1.8f},{0,1.8f},{-1.3f,-1.3f},{1.3f,-1.3f},{-1.3f,1.3f},{1.3f,1.3f}};
        for (int k = 0; k < 8; k++) {
            DrawTextEx(ui_font, f->text, (Vector2){pos.x + offs[k][0], pos.y + offs[k][1]}, fsz, 0.5f, out);
        }
        Color tc = {
            (unsigned char)fminf(255.0f, f->col.r + 32),
            (unsigned char)fminf(255.0f, f->col.g + 32),
            (unsigned char)fminf(255.0f, f->col.b + 32),
            (unsigned char)(255 * a)
        };
        DrawTextEx(ui_font, f->text, pos, fsz, 0.5f, tc);
    }
}
