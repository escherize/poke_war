#include "sim.h"
#include "audio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Spatial hash grid for smooth 60fps simulation even with 500+ Pokemon
#define HASH_CELL 64
#define HASH_W 32
#define HASH_H 24
#define HASH_MAX_PER_CELL 32

typedef struct {
    int count;
    int ids[HASH_MAX_PER_CELL];
} HashBucket;

static HashBucket g_hash[HASH_H][HASH_W];

static float frand01(void) {
    return (float)rand() / (float)RAND_MAX;
}

static float frand_range(float a, float b) {
    return a + (b - a) * frand01();
}

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static void spawn_particle(BattleSim *sim, float x, float y, float vx, float vy,
                           float size, float life, Color col, float gravity, bool is_ring) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!sim->particles[i].active) {
            Particle *p = &sim->particles[i];
            p->active = true;
            p->x = x; p->y = y;
            p->vx = vx; p->vy = vy;
            p->size = size;
            p->life = life; p->max_life = life;
            p->col = col;
            p->gravity = gravity;
            p->is_ring = is_ring;
            return;
        }
    }
}

static void spawn_burst(BattleSim *sim, float x, float y, Color col, int count, float speed, float size) {
    for (int i = 0; i < count; i++) {
        float ang = frand_range(0.0f, 6.283185f);
        float sp = frand_range(speed * 0.35f, speed);
        spawn_particle(sim, x, y, cosf(ang) * sp, sinf(ang) * sp - 18.0f,
                       frand_range(size * 0.65f, size * 1.25f),
                       frand_range(0.22f, 0.52f), col, 90.0f, false);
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
    if (!priority) sim->floater_cd = 0.085f;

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

static bool are_enemies(const BattleSim *sim, const Unit *a, const Unit *b) {
    if (sim->team_battle) {
        return a->team != b->team;
    }
    // Species Free-for-All (exact Battle Draw feel!): same species cooperate, different fight
    return a->species_id != b->species_id;
}

static void grant_xp(BattleSim *sim, Unit *u, float amount) {
    if (!u || !u->active || u->fainting || amount <= 0.0f) return;
    u->xp += amount;
    // Level progression: Lv1(0), Lv2(25), Lv3(75), Lv4(120), Lv5(160), Lv6(220)...
    int new_lv = 1;
    if (u->xp >= 400) new_lv = 8;
    else if (u->xp >= 300) new_lv = 7;
    else if (u->xp >= 220) new_lv = 6;
    else if (u->xp >= 160) new_lv = 5;
    else if (u->xp >= 120) new_lv = 4;
    else if (u->xp >= 75)  new_lv = 3;
    else if (u->xp >= 25)  new_lv = 2;

    if (new_lv > u->level) {
        u->level = new_lv;
        // Modest level-up vigor boost + slight heal!
        const SpeciesDef *sp = &SPECIES[u->display_species];
        float new_max = sp->max_hp * (1.0f + (u->level - 1) * 0.08f);
        u->hp += (new_max - u->max_hp) + sp->max_hp * 0.08f;
        u->max_hp = new_max;
        if (u->hp > u->max_hp) u->hp = u->max_hp;

        // Golden FireRed level-up sparkle burst!
        spawn_burst(sim, u->x, u->y - 20.0f, (Color){255, 214, 52, 255}, 9, 85.0f, 3.8f);
        char buf[16];
        snprintf(buf, sizeof(buf), "LV %d!", u->level);
        spawn_floater(sim, u->x, u->y - 36.0f, buf, (Color){212, 128, 10, 255}, 1.05f, false);
        audio_play(SFX_LEVEL_UP, 0.06f);
    }
}

static void apply_damage(BattleSim *sim, int attacker_idx, int victim_idx,
                         PokeType move_type, float move_power, float knockback,
                         float dir_x, float dir_y, StatusEffect status, float status_chance) {
    if (victim_idx < 0 || victim_idx >= MAX_UNITS) return;
    Unit *v = &sim->units[victim_idx];
    if (!v->active || v->fainting) return;

    Unit *a = (attacker_idx >= 0 && attacker_idx < MAX_UNITS && sim->units[attacker_idx].active)
              ? &sim->units[attacker_idx] : NULL;
    const SpeciesDef *vsp = &SPECIES[v->display_species];
    const SpeciesDef *asp = a ? &SPECIES[a->display_species] : NULL;

    // 1. Authentic Gen-III Pokemon FireRed Element Chart Multiplier!
    float mult = poke_type_multiplier(move_type, vsp->type1, vsp->type2);

    if (mult <= 0.001f) {
        // Immune! (e.g. Electric -> Ground, Ground -> Flying, Normal -> Ghost)
        spawn_ring(sim, v->x, v->y - 16.0f, 22.0f, TYPE_NORMAL, 0.28f, false);
        spawn_floater(sim, v->x, v->y - 34.0f, "IMMUNE", (Color){128, 136, 152, 255}, 0.9f, false);
        audio_play(SFX_HIT_IMMUNE, 0.08f);
        return;
    }

    // 2. STAB (Same-Type Attack Bonus = 1.5x)
    float stab = 1.0f;
    if (asp && (move_type == asp->type1 || move_type == asp->type2)) {
        stab = 1.5f;
    }

    // 3. Terrain elemental synergy bonus!
    float terrain_mult = 1.0f;
    if (a) {
        SurfaceType asurf = terrain_surface_at(&sim->terrain, a->x, a->y);
        if (asurf == SURF_WATER && move_type == TYPE_WATER) terrain_mult = 1.25f;
        if (asurf == SURF_LAVA  && move_type == TYPE_FIRE)  terrain_mult = 1.28f;
        if (asurf == SURF_GRASS && move_type == TYPE_GRASS) terrain_mult = 1.20f;
        if (asurf == SURF_ICE   && move_type == TYPE_ICE)   terrain_mult = 1.22f;
    }
    // Water conducts Electric moves onto wet targets!
    SurfaceType vsurf = terrain_surface_at(&sim->terrain, v->x, v->y);
    if (vsurf == SURF_WATER && move_type == TYPE_ELECTRIC) {
        terrain_mult *= 1.35f;
    }

    // 4. Stats + Level scaling
    float atk = asp ? asp->attack * (1.0f + (a->level - 1) * 0.07f) : 22.0f;
    float def = vsp->defense * (1.0f + (v->level - 1) * 0.05f);
    if (a && a->status == STATUS_BURN) atk *= 0.80f;

    float ratio = powf(atk / fmaxf(def, 6.0f), 0.62f);
    float dmg = move_power * ratio * stab * mult * terrain_mult * frand_range(0.92f, 1.08f);
    // Critical hit (6% chance, FireRed classic!)
    bool crit = (frand01() < 0.06f);
    if (crit) dmg *= 1.55f;
    if (dmg < 1.5f) dmg = 1.5f;

    v->hp -= dmg;
    v->hit_flash = 1.0f;
    v->nap_timer = 0.0f;

    // Knockback scaled by effectiveness & victim mass
    float kb_scale = (mult >= 2.0f) ? 1.35f : (mult < 1.0f ? 0.65f : 1.0f);
    float kb = (knockback * kb_scale) / fmaxf(vsp->mass, 0.6f);
    v->kb_vx += dir_x * kb;
    v->kb_vy += dir_y * kb;

    // Status infliction (respecting FireRed immunities: Fire immune to Burn, Ice to Freeze, Electric to Paralyze, Poison/Steel to Poison!)
    if (status != STATUS_NONE && status_chance > 0.0f && v->status == STATUS_NONE) {
        bool status_immune =
            (status == STATUS_BURN && (vsp->type1 == TYPE_FIRE || vsp->type2 == TYPE_FIRE)) ||
            (status == STATUS_FREEZE && (vsp->type1 == TYPE_ICE || vsp->type2 == TYPE_ICE)) ||
            (status == STATUS_PARALYZE && (vsp->type1 == TYPE_ELECTRIC || vsp->type2 == TYPE_ELECTRIC)) ||
            (status == STATUS_POISON && (vsp->type1 == TYPE_POISON || vsp->type2 == TYPE_POISON ||
                                          vsp->type1 == TYPE_STEEL || vsp->type2 == TYPE_STEEL));
        if (!status_immune && frand01() < status_chance) {
            v->status = status;
            v->status_timer = (status == STATUS_FREEZE) ? 2.6f : 4.5f;
            v->status_tick = 0.5f;
        }
    }
    // Fire thaws frozen Pokemon immediately!
    if (move_type == TYPE_FIRE && v->status == STATUS_FREEZE) {
        v->status = STATUS_NONE;
        v->status_timer = 0.0f;
    }

    // Impact particles & Type-Effectiveness feedback!
    Color tcol = poke_type_color(move_type);
    if (mult >= 2.0f) {
        spawn_burst(sim, v->x, v->y - 16.0f, (Color){255, 200, 48, 255}, 9, 130.0f, 4.2f);
        spawn_burst(sim, v->x, v->y - 16.0f, tcol, 5, 95.0f, 3.2f);
        if (mult >= 3.9f) {
            spawn_floater(sim, v->x, v->y - 36.0f, "4x SUPER!", (Color){236, 72, 32, 255}, 1.15f, false);
        } else {
            spawn_floater(sim, v->x, v->y - 34.0f, "2x SUPER!", (Color){238, 126, 22, 255}, 1.0f, false);
        }
        audio_play(SFX_HIT_SUPER, 0.06f);
        sim->screen_shake = fmaxf(sim->screen_shake, 2.2f);
    } else if (mult < 1.0f) {
        spawn_burst(sim, v->x, v->y - 14.0f, (Color){168, 178, 194, 220}, 4, 55.0f, 2.5f);
        audio_play(SFX_HIT_RESIST, 0.08f);
    } else {
        spawn_burst(sim, v->x, v->y - 16.0f, tcol, 6, 88.0f, 3.2f);
        if (crit) {
            spawn_floater(sim, v->x, v->y - 34.0f, "CRIT!", (Color){226, 56, 56, 255}, 1.0f, false);
        }
        audio_play(SFX_HIT_NORMAL, 0.12f);
    }

    // Grant XP to attacker!
    if (a) {
        float xp_gain = 3.5f + (move_power * 0.08f);
        if (mult >= 2.0f) xp_gain *= 1.5f;
        if (v->hp <= 0.0f) {
            xp_gain += 28.0f + (v->level * 6.0f);
        }
        grant_xp(sim, a, xp_gain);
    }

    // Check KO!
    if (v->hp <= 0.0f) {
        v->hp = 0.0f;
        v->fainting = true;
        v->faint_timer = 0.42f;
        sim->total_ko++;
        spawn_burst(sim, v->x, v->y - 14.0f, (Color){245, 245, 250, 230}, 10, 95.0f, 4.0f);
        audio_play(SFX_FAINT, 0.10f);
    }
}

static void detonate_explosion(BattleSim *sim, int attacker_idx, float x, float y,
                               float radius, float power, float knockback, PokeType type) {
    spawn_ring(sim, x, y, radius, type, 0.42f, true);
    spawn_ring(sim, x, y, radius * 0.72f, TYPE_FIRE, 0.30f, false);
    spawn_burst(sim, x, y, (Color){255, 134, 34, 255}, 24, 210.0f, 6.0f);
    spawn_burst(sim, x, y, (Color){255, 232, 118, 255}, 14, 150.0f, 4.5f);
    spawn_burst(sim, x, y, (Color){92, 86, 88, 210}, 12, 115.0f, 5.5f);
    sim->screen_shake = fmaxf(sim->screen_shake, 7.5f);
    audio_play(SFX_EXPLOSION, 0.08f);

    terrain_ignite_area(&sim->terrain, x, y, radius * 0.85f);

    // Damage all nearby Pokemon (enemies, or anyone for neutral trap blasts!)
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *u = &sim->units[i];
        if (!u->active || u->fainting || i == attacker_idx) continue;
        if (attacker_idx >= 0 && !are_enemies(sim, &sim->units[attacker_idx], u)) continue;
        float dx = u->x - x, dy = u->y - y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d <= radius + SPECIES[u->display_species].radius) {
            float falloff = 1.0f - 0.45f * clampf(d / radius, 0.0f, 1.0f);
            float nx = (d > 1.0f) ? dx / d : 1.0f;
            float ny = (d > 1.0f) ? dy / d : 0.0f;
            apply_damage(sim, attacker_idx, i, type, power * falloff, knockback * falloff,
                         nx, ny, STATUS_BURN, 0.25f);
        }
    }

    // Damage boulders/trees & chain-detonate nearby Voltorb mines!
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
                detonate_explosion(sim, attacker_idx, p->x, p->y, 88.0f, 68.0f, 340.0f, TYPE_ELECTRIC);
            } else if (p->type == PROP_WALL || p->type == PROP_TREE) {
                p->hp -= power * 0.9f;
                p->hit_flash = 1.0f;
                p->shake = 1.0f;
                if (p->hp <= 0.0f) {
                    p->active = false;
                    sim->terrain.prop_count--;
                    spawn_burst(sim, p->x, p->y - 14.0f,
                                (p->type == PROP_TREE) ? (Color){78, 162, 72, 255} : (Color){142, 138, 144, 255},
                                12, 130.0f, 4.5f);
                }
            }
        }
    }
}

// Electric attacks striking Water conduct sizzling Chain Lightning to nearby wet targets!
static void conduct_water_lightning(BattleSim *sim, int attacker_idx, float sx, float sy, float power) {
    if (terrain_surface_at(&sim->terrain, sx, sy) != SURF_WATER) return;
    int chains = 0;
    for (int i = 0; i < MAX_UNITS && chains < 4; i++) {
        Unit *u = &sim->units[i];
        if (!u->active || u->fainting || i == attacker_idx) continue;
        if (attacker_idx >= 0 && !are_enemies(sim, &sim->units[attacker_idx], u)) continue;
        if (terrain_surface_at(&sim->terrain, u->x, u->y) != SURF_WATER) continue;
        float dx = u->x - sx, dy = u->y - sy;
        float d = sqrtf(dx * dx + dy * dy);
        if (d > 12.0f && d < 165.0f) {
            spawn_beam(sim, sx, sy - 8.0f, u->x, u->y - 12.0f, TYPE_ELECTRIC, 3.2f, 0.24f, true);
            apply_damage(sim, attacker_idx, i, TYPE_ELECTRIC, power * 0.65f, 95.0f,
                         dx / d, dy / d, STATUS_PARALYZE, 0.35f);
            chains++;
        }
    }
}

static void spawn_proj(BattleSim *sim, int owner_idx, const MoveDef *mv,
                       float x, float y, float vx, float vy, bool is_fire_blast) {
    for (int i = 0; i < MAX_PROJ; i++) {
        if (!sim->projs[i].active) {
            Projectile *pr = &sim->projs[i];
            Unit *u = &sim->units[owner_idx];
            pr->active = true;
            pr->owner_idx = owner_idx;
            pr->owner_species = u->species_id;
            pr->owner_team = u->team;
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
            pr->hit_mask_seed = rand();
            return;
        }
    }
}

// Select which FireRed move a Pokemon uses on this attack based on its XP!
// Directly fulfills: "Pokemon should use their attacks occasionally based on the XP they have."
static int choose_move_by_xp(const Unit *u, const Unit *target, float dist_to_target) {
    const SpeciesDef *sp = &SPECIES[u->display_species];
    const SpeciesDef *tsp = &SPECIES[target->display_species];

    // Ditto always transforms first!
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

    // Smart FireRed awareness: if picked move is 0x Immune vs target (e.g. Normal vs Ghost),
    // try to switch to a non-immune elemental move instead of endlessly whiffing!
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

    // If chosen move is out of range, fall back to a move whose range fits if possible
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
    Unit *u = &sim->units[uidx];
    Unit *t = &sim->units[tidx];
    const SpeciesDef *sp = &SPECIES[u->display_species];
    MoveDef mv = sp->moves[move_idx];

    float dx = t->x - u->x;
    float dy = t->y - u->y;
    float dist = sqrtf(dx * dx + dy * dy);
    float nx = (dist > 0.5f) ? dx / dist : u->facing_x;
    float ny = (dist > 0.5f) ? dy / dist : 0.0f;

    u->facing_x = (nx >= 0.0f) ? 1.0f : -1.0f;
    u->last_move_idx = move_idx;
    u->attack_cd = mv.cooldown * frand_range(0.88f, 1.14f);
    if (u->status == STATUS_PARALYZE) u->attack_cd *= 1.38f;

    // Show signature move callout cleanly for Tier 3 Ultimates!
    if (move_idx == 3 && mv.style != MOVE_STYLE_TRANSFORM) {
        spawn_floater(sim, u->x, u->y - 42.0f, mv.name, poke_type_color(mv.type), 0.96f, false);
    }

    // Mew Metronome: morphs the move into a random iconic FireRed signature attack!
    if (mv.style == MOVE_STYLE_METRONOME) {
        static const MoveDef METRO_POOL[6] = {
            {"Fire Blast",  TYPE_FIRE,     MOVE_STYLE_PROJECTILE, 46, 260, 1.8f, 320, 28, 220, STATUS_BURN,     0.5f, 1, 0},
            {"Thunder",     TYPE_ELECTRIC, MOVE_STYLE_LIGHTNING,  48, 260, 1.8f, 480, 44, 190, STATUS_PARALYZE, 0.5f, 1, 0},
            {"Blizzard",    TYPE_ICE,      MOVE_STYLE_AOE_RING,   44, 180, 1.8f, 280,120, 200, STATUS_FREEZE,   0.5f, 1, 0},
            {"Hydro Pump",  TYPE_WATER,    MOVE_STYLE_STREAM,     44, 240, 1.8f, 420, 18, 250, STATUS_NONE,     0.0f, 6, 0},
            {"Hyper Beam",  TYPE_NORMAL,   MOVE_STYLE_BEAM,       56, 280, 2.0f, 540, 24, 290, STATUS_NONE,     0.0f, 1, 0},
            {"Shadow Ball", TYPE_GHOST,    MOVE_STYLE_PROJECTILE, 42, 250, 1.5f, 350, 22, 190, STATUS_NONE,     0.0f, 1, 0}
        };
        mv = METRO_POOL[rand() % 6];
        spawn_floater(sim, u->x, u->y - 42.0f, mv.name, poke_type_color(mv.type), 0.92f, false);
    }

    // Play elemental move SFX
    if (mv.type == TYPE_FIRE)          audio_play(SFX_FIRE, 0.12f);
    else if (mv.type == TYPE_WATER)    audio_play(SFX_WATER, 0.12f);
    else if (mv.type == TYPE_ELECTRIC) audio_play(SFX_ELECTRIC, 0.12f);
    else if (mv.type == TYPE_ICE)      audio_play(SFX_ICE, 0.12f);
    else if (mv.type == TYPE_PSYCHIC || mv.type == TYPE_GHOST) audio_play(SFX_PSYCHIC, 0.12f);

    // Spawn projectiles from mouth / cannon height (NOT feet!)
    float mouth_h = (SPECIES_SPRITES[u->display_species].loaded)
                    ? (SPECIES_SPRITES[u->display_species].trim_h * 0.65f * sp->scale)
                    : 24.0f;
    float cast_x = u->x + nx * (sp->radius * 0.78f);
    float cast_y = u->y - mouth_h + ny * (sp->radius * 0.25f);

    switch (mv.style) {
        case MOVE_STYLE_TRANSFORM: {
            // Ditto transforms into its target enemy!
            u->display_species = t->display_species;
            u->is_ditto_copy = true;
            const SpeciesDef *copied = &SPECIES[u->display_species];
            u->max_hp = copied->max_hp * 0.82f;
            u->hp = u->max_hp;
            spawn_burst(sim, u->x, u->y - 16.0f, (Color){242, 152, 222, 255}, 14, 110.0f, 4.5f);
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
            // Cleave tiny splash for big melee hits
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
            spawn_burst(sim, u->x, u->y - 12.0f, poke_type_color(mv.type), 7, 80.0f, 3.5f);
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
            // Flamethrower / Hydro Pump / Ice Beam continuous multi-puff elemental jet!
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
            // Hyper Beam / Solar Beam / Psybeam / Sheer Cold / Psystrike piercing laser!
            float beam_len = mv.range * 1.12f;
            float ex = cast_x + nx * beam_len;
            float ey = cast_y + ny * beam_len;
            u->lunge_x = -nx * 7.0f; // Recoil!
            u->lunge_y = -ny * 5.0f;
            spawn_beam(sim, cast_x, cast_y, ex, ey, mv.type, mv.radius * 0.75f, 0.34f, false);
            sim->screen_shake = fmaxf(sim->screen_shake, 3.6f);

            // Hit every enemy along the beam segment
            for (int i = 0; i < MAX_UNITS; i++) {
                Unit *o = &sim->units[i];
                if (!o->active || o->fainting || i == uidx || !are_enemies(sim, u, o)) continue;
                float ox = o->x - cast_x, oy = (o->y - 14.0f) - cast_y;
                float proj = clampf(ox * nx + oy * ny, 0.0f, beam_len);
                float cx = cast_x + nx * proj;
                float cy = cast_y + ny * proj;
                float d2 = (o->x - cx) * (o->x - cx) + ((o->y - 14.0f) - cy) * ((o->y - 14.0f) - cy);
                float hit_r = mv.radius + SPECIES[o->display_species].radius * 0.85f;
                if (d2 <= hit_r * hit_r) {
                    apply_damage(sim, uidx, i, mv.type, mv.power, mv.knockback,
                                 nx, ny, mv.status, mv.status_chance);
                    if (mv.type == TYPE_ICE) terrain_freeze_area(&sim->terrain, o->x, o->y, 38.0f);
                }
            }
            break;
        }
        case MOVE_STYLE_LIGHTNING: {
            // Thunder Shock / Thunderbolt / Thunder (sky bolt starts cleanly inside arena!)
            bool sky_bolt = (mv.radius >= 35.0f);
            float sx = sky_bolt ? (t->x + frand_range(-16.0f, 16.0f)) : cast_x;
            float sy = sky_bolt ? fmaxf(74.0f, t->y - 210.0f) : cast_y;
            if (sky_bolt) {
                // Dark thundercloud burst puff at top of Thunder bolt so it never looks clipped!
                spawn_burst(sim, sx, sy, (Color){92, 98, 114, 210}, 5, 42.0f, 6.0f);
                spawn_burst(sim, sx, sy, (Color){255, 232, 96, 240}, 4, 52.0f, 3.5f);
            }
            spawn_beam(sim, sx, sy, t->x, t->y - 14.0f, TYPE_ELECTRIC,
                       sky_bolt ? 6.0f : 3.6f, 0.28f, true);
            spawn_ring(sim, t->x, t->y - 10.0f, mv.radius * 1.15f, TYPE_ELECTRIC, 0.28f, false);

            // Hit target + nearby cluster inside bolt radius
            for (int i = 0; i < MAX_UNITS; i++) {
                Unit *o = &sim->units[i];
                if (!o->active || o->fainting || i == uidx || !are_enemies(sim, u, o)) continue;
                float d = hypotf(o->x - t->x, o->y - t->y);
                if (d <= mv.radius + SPECIES[o->display_species].radius * 0.8f) {
                    float fall = (i == tidx) ? 1.0f : 0.72f;
                    apply_damage(sim, uidx, i, TYPE_ELECTRIC, mv.power * fall, mv.knockback * fall,
                                 nx, ny, mv.status, mv.status_chance);
                }
            }
            // Conduct across connected Water!
            conduct_water_lightning(sim, uidx, t->x, t->y, mv.power);
            break;
        }
        case MOVE_STYLE_AOE_RING: {
            // Earthquake / Surf / Blizzard / Psychic / Blast Burn / Body Slam / Outrage
            float cx = (mv.type == TYPE_PSYCHIC) ? t->x : u->x;
            float cy = (mv.type == TYPE_PSYCHIC) ? t->y : u->y;
            spawn_ring(sim, cx, cy - 6.0f, mv.radius, mv.type, 0.42f, true);
            spawn_burst(sim, cx, cy - 10.0f, poke_type_color(mv.type), 16, 155.0f, 4.5f);
            sim->screen_shake = fmaxf(sim->screen_shake, 4.2f);

            // Terrain elemental transformations!
            if (mv.type == TYPE_FIRE)  terrain_ignite_area(&sim->terrain, cx, cy, mv.radius * 0.85f);
            if (mv.type == TYPE_ICE)   terrain_freeze_area(&sim->terrain, cx, cy, mv.radius * 0.85f);
            if (mv.type == TYPE_WATER) terrain_cool_lava_area(&sim->terrain, cx, cy, mv.radius * 0.85f);
            if (mv.type == TYPE_ELECTRIC) conduct_water_lightning(sim, uidx, cx, cy, mv.power * 0.8f);

            for (int i = 0; i < MAX_UNITS; i++) {
                Unit *o = &sim->units[i];
                if (!o->active || o->fainting || i == uidx || !are_enemies(sim, u, o)) continue;
                float ox = o->x - cx, oy = o->y - cy;
                float d = sqrtf(ox * ox + oy * oy);
                if (d <= mv.radius + SPECIES[o->display_species].radius) {
                    float onx = (d > 1.0f) ? ox / d : nx;
                    float ony = (d > 1.0f) ? oy / d : ny;
                    apply_damage(sim, uidx, i, mv.type, mv.power, mv.knockback,
                                 onx, ony, mv.status, mv.status_chance);
                }
            }
            // Earthquake / DynamicPunch / Blast Burn shatter boulders & topple trees!
            if (mv.type == TYPE_GROUND || mv.type == TYPE_FIGHTING || mv.type == TYPE_FIRE) {
                for (int i = 0; i < MAX_PROPS; i++) {
                    TerrainProp *p = &sim->terrain.props[i];
                    if (!p->active) continue;
                    float d = hypotf(p->x - cx, p->y - cy);
                    if (d <= mv.radius + p->radius) {
                        if (p->type == PROP_WALL || p->type == PROP_TREE) {
                            p->hp -= mv.power * 0.65f;
                            p->hit_flash = 1.0f;
                            p->shake = 1.0f;
                            if (p->hp <= 0.0f) {
                                p->active = false;
                                sim->terrain.prop_count--;
                            }
                        }
                    }
                }
            }
            break;
        }
        case MOVE_STYLE_EXPLOSION: {
            // Electrode Self-Destruct / Explosion!
            u->hp = 0.0f;
            u->fainting = true;
            u->faint_timer = 0.25f;
            sim->total_ko++;
            detonate_explosion(sim, uidx, u->x, u->y - 10.0f, mv.radius, mv.power, mv.knockback, mv.type);
            break;
        }
        case MOVE_STYLE_METRONOME:
            break;
    }
}

void sim_init(BattleSim *sim, int view_w, int view_h) {
    memset(sim, 0, sizeof(*sim));
    sim->view_w = view_w;
    sim->view_h = view_h;
    sim->paused = true; // Starts PAUSED like Battle Draw so you can draw your armies first!
    sim->team_battle = false;
    terrain_init(&sim->terrain, view_w, view_h);
}

void sim_resize(BattleSim *sim, int view_w, int view_h) {
    sim->view_w = view_w;
    sim->view_h = view_h;
    terrain_resize(&sim->terrain, view_w, view_h);
}

void sim_clear(BattleSim *sim) {
    memset(sim->units, 0, sizeof(sim->units));
    memset(sim->projs, 0, sizeof(sim->projs));
    memset(sim->beams, 0, sizeof(sim->beams));
    memset(sim->rings, 0, sizeof(sim->rings));
    memset(sim->particles, 0, sizeof(sim->particles));
    memset(sim->floaters, 0, sizeof(sim->floaters));
    terrain_clear(&sim->terrain);
    sim->unit_count = 0;
    sim->roster_len = 0;
    sim->total_red = 0;
    sim->total_blue = 0;
    sim->total_ko = 0;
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
    int slot = -1;
    for (int i = 0; i < MAX_UNITS; i++) {
        if (!sim->units[i].active) { slot = i; break; }
    }
    if (slot < 0) return -1;

    Unit *u = &sim->units[slot];
    const SpeciesDef *sp = &SPECIES[species_id];
    memset(u, 0, sizeof(*u));
    u->active = true;
    u->species_id = species_id;
    u->display_species = species_id;
    u->team = team;
    u->x = clampf(x, 24.0f, (float)sim->view_w - 24.0f);
    u->y = clampf(y, 64.0f, (float)sim->view_h - 32.0f);
    u->facing_x = (team == TEAM_RED) ? 1.0f : (team == TEAM_BLUE ? -1.0f : ((x < sim->view_w * 0.5f) ? 1.0f : -1.0f));
    u->hp = u->max_hp = sp->max_hp;
    u->xp = 0.0f;
    u->level = 1;
    u->attack_cd = frand_range(0.15f, 0.55f);
    u->hop_phase = frand_range(0.0f, 6.28f);
    sim->unit_count++;

    spawn_burst(sim, u->x, u->y - 10.0f, sp->accent, 4, 48.0f, 2.8f);
    return slot;
}

void sim_paint_units(BattleSim *sim, int species_id, float wx, float wy, float brush_radius) {
    if (species_id < 0 || species_id >= MAX_SPECIES) return;
    const SpeciesDef *sp = &SPECIES[species_id];
    float spacing = sp->radius * 1.65f;
    int attempts = (brush_radius > 32.0f) ? 4 : 1;

    TeamId team = TEAM_NONE;
    if (sim->team_battle) {
        team = (wx < sim->view_w * 0.5f) ? TEAM_RED : TEAM_BLUE;
    }

    bool spawned_any = false;
    for (int a = 0; a < attempts; a++) {
        float px = wx, py = wy;
        if (a > 0 || brush_radius > 24.0f) {
            float ang = frand_range(0.0f, 6.283185f);
            float dist = sqrtf(frand01()) * fmaxf(0.0f, brush_radius - sp->radius * 0.5f);
            px = wx + cosf(ang) * dist;
            py = wy + sinf(ang) * dist;
        }
        // Keep Team Battle strictly on the side being painted
        if (sim->team_battle) {
            float mid = sim->view_w * 0.5f;
            if (team == TEAM_RED && px > mid - 18.0f) px = mid - 18.0f;
            if (team == TEAM_BLUE && px < mid + 18.0f) px = mid + 18.0f;
        }
        if (px < 24.0f || px > sim->view_w - 24.0f || py < 68.0f || py > sim->view_h - 32.0f) continue;

        // Avoid stacking right on top of another unit
        bool crowded = false;
        for (int i = 0; i < MAX_UNITS; i++) {
            if (!sim->units[i].active || sim->units[i].fainting) continue;
            float dx = sim->units[i].x - px;
            float dy = sim->units[i].y - py;
            float md = spacing * 0.92f;
            if (dx * dx + dy * dy < md * md) {
                crowded = true;
                break;
            }
        }
        if (!crowded) {
            if (sim_spawn_unit(sim, species_id, px, py, team) >= 0) {
                spawned_any = true;
            }
        }
    }
    if (spawned_any) {
        audio_play(SFX_PLACE, 0.14f);
        sim_rebuild_roster(sim);
    }
}

void sim_erase(BattleSim *sim, float wx, float wy, float brush_radius) {
    float r = fmaxf(brush_radius, 22.0f);
    float r2 = r * r;
    bool erased = false;
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *u = &sim->units[i];
        if (!u->active) continue;
        float dx = u->x - wx, dy = (u->y - 12.0f) - wy;
        if (dx * dx + dy * dy <= r2) {
            u->active = false;
            sim->unit_count--;
            erased = true;
            spawn_burst(sim, u->x, u->y - 12.0f, (Color){205, 210, 220, 200}, 4, 48.0f, 2.8f);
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
        sim->paused = true; // Pause cleanly like Battle Draw when entering Team Battle!
        float mid = sim->view_w * 0.5f;
        for (int i = 0; i < MAX_UNITS; i++) {
            if (!sim->units[i].active) continue;
            sim->units[i].team = (sim->units[i].x < mid) ? TEAM_RED : TEAM_BLUE;
            sim->units[i].facing_x = (sim->units[i].team == TEAM_RED) ? 1.0f : -1.0f;
        }
    } else {
        for (int i = 0; i < MAX_UNITS; i++) {
            if (!sim->units[i].active) continue;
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
            for (int i = 0; i < MAX_UNITS; i++) {
                if (!sim->units[i].active || sim->units[i].fainting) continue;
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

    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *u = &sim->units[i];
        if (!u->active || u->fainting) continue;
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

static void rebuild_spatial_hash(const BattleSim *sim) {
    for (int y = 0; y < HASH_H; y++) {
        for (int x = 0; x < HASH_W; x++) {
            g_hash[y][x].count = 0;
        }
    }
    for (int i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &sim->units[i];
        if (!u->active || u->fainting) continue;
        int gx = (int)(u->x / HASH_CELL);
        int gy = (int)(u->y / HASH_CELL);
        if (gx < 0) gx = 0;
        if (gy < 0) gy = 0;
        if (gx >= HASH_W) gx = HASH_W - 1;
        if (gy >= HASH_H) gy = HASH_H - 1;
        HashBucket *b = &g_hash[gy][gx];
        if (b->count < HASH_MAX_PER_CELL) {
            b->ids[b->count++] = i;
        }
    }
}

void sim_update(BattleSim *sim, float dt) {
    if (dt > 0.05f) dt = 0.05f;
    sim->time += dt;
    if (sim->floater_cd > 0.0f) sim->floater_cd -= dt;
    if (sim->screen_shake > 0.0f) sim->screen_shake = fmaxf(0.0f, sim->screen_shake - dt * 18.0f);

    // Always animate floaters & subtle particles even when paused (so painting feels alive!)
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
    rebuild_spatial_hash(sim);

    // 1. Update Units (AI targeting, movement, terrain synergy, XP attacks!)
    for (int i = 0; i < MAX_UNITS; i++) {
        Unit *u = &sim->units[i];
        if (!u->active) continue;

        if (u->fainting) {
            u->faint_timer -= dt;
            u->x += u->kb_vx * dt;
            u->y += u->kb_vy * dt;
            u->kb_vx *= (1.0f - dt * 5.0f);
            u->kb_vy *= (1.0f - dt * 5.0f);
            if (u->faint_timer <= 0.0f) {
                u->active = false;
                sim->unit_count--;
            }
            continue;
        }

        const SpeciesDef *sp = &SPECIES[u->display_species];
        u->anim_timer += dt;
        if (u->hit_flash > 0.0f) u->hit_flash = fmaxf(0.0f, u->hit_flash - dt * 6.5f);
        if (u->attack_cd > 0.0f) u->attack_cd -= dt;
        u->lunge_x *= expf(-dt * 14.0f);
        u->lunge_y *= expf(-dt * 14.0f);

        // Status effects tick
        if (u->status != STATUS_NONE) {
            u->status_timer -= dt;
            u->status_tick -= dt;
            if (u->status_tick <= 0.0f) {
                u->status_tick = 0.55f;
                if (u->status == STATUS_BURN) {
                    u->hp -= u->max_hp * 0.045f;
                    spawn_particle(sim, u->x + frand_range(-8, 8), u->y - 14.0f,
                                   frand_range(-12, 12), -36.0f, 3.6f, 0.35f,
                                   (Color){255, 132, 34, 220}, -10.0f, false);
                } else if (u->status == STATUS_POISON) {
                    u->hp -= u->max_hp * 0.045f;
                    spawn_particle(sim, u->x + frand_range(-8, 8), u->y - 16.0f,
                                   frand_range(-8, 8), -28.0f, 3.4f, 0.40f,
                                   (Color){174, 78, 198, 220}, -6.0f, false);
                } else if (u->status == STATUS_PARALYZE) {
                    spawn_particle(sim, u->x + frand_range(-10, 10), u->y - 18.0f,
                                   frand_range(-25, 25), frand_range(-25, 25), 2.8f, 0.22f,
                                   (Color){252, 222, 46, 240}, 0.0f, false);
                }
                if (u->hp <= 0.0f) {
                    u->hp = 0.0f; u->fainting = true; u->faint_timer = 0.42f;
                    sim->total_ko++;
                    continue;
                }
            }
            if (u->status_timer <= 0.0f) u->status = STATUS_NONE;
        }

        // Surface interaction (only affects grounded units; flyers hover above!)
        SurfaceType surf = terrain_surface_at(&sim->terrain, u->x, u->y);
        float speed_mult = 1.0f;
        float kb_friction = 7.5f;

        if (!sp->is_flying) {
            if (surf == SURF_WATER) {
                if (sp->is_swimmer || sp->type1 == TYPE_WATER || sp->type2 == TYPE_WATER) {
                    speed_mult = 1.32f;
                } else {
                    speed_mult = 0.68f;
                }
                // Fire types take steam damage in water!
                if (sp->type1 == TYPE_FIRE || sp->type2 == TYPE_FIRE) {
                    u->hp -= dt * 7.5f;
                    if (frand01() < dt * 5.0f) {
                        spawn_particle(sim, u->x + frand_range(-8, 8), u->y - 8.0f,
                                       frand_range(-10, 10), -34.0f, 4.2f, 0.48f,
                                       (Color){228, 236, 244, 185}, -12.0f, false);
                    }
                }
                // Water wake ripple rings!
                u->ripple_timer -= dt;
                if (u->ripple_timer <= 0.0f) {
                    u->ripple_timer = 0.36f;
                    spawn_particle(sim, u->x, u->y, 0, 0, sp->radius * 0.85f, 0.42f,
                                   (Color){205, 242, 255, 160}, 0.0f, true);
                }
            } else if (surf == SURF_ICE) {
                kb_friction = 1.6f; // Slippery Seafoam ice slide!
                if (sp->type1 == TYPE_ICE || sp->type2 == TYPE_ICE) speed_mult = 1.24f;
                else speed_mult = 1.08f;
            } else if (surf == SURF_LAVA) {
                if (sp->type1 == TYPE_FIRE || sp->type2 == TYPE_FIRE) {
                    speed_mult = 1.22f;
                } else {
                    speed_mult = 0.78f;
                    float lava_dps = (sp->type1 == TYPE_ICE || sp->type1 == TYPE_GRASS || sp->type1 == TYPE_BUG) ? 28.0f : 15.0f;
                    u->hp -= dt * lava_dps;
                    if (frand01() < dt * 6.0f) {
                        spawn_particle(sim, u->x + frand_range(-8, 8), u->y - 6.0f,
                                       frand_range(-18, 18), -44.0f, 3.6f, 0.36f,
                                       (Color){255, 134, 34, 225}, -8.0f, false);
                    }
                }
            } else if (surf == SURF_GRASS) {
                int gx = (int)(u->x / BURN_CELL);
                int gy = (int)(u->y / BURN_CELL);
                if (gx >= 0 && gy >= 0 && gx < sim->terrain.grid_w && gy < sim->terrain.grid_h &&
                    sim->terrain.burn[gy][gx] > 0.0f) {
                    if (sp->type1 != TYPE_FIRE && sp->type2 != TYPE_FIRE) {
                        u->hp -= dt * 11.0f;
                    }
                } else if (sp->type1 == TYPE_GRASS || sp->type2 == TYPE_GRASS) {
                    // Grass Pokemon softly regenerate in Viridian Tall Grass!
                    u->hp = fminf(u->max_hp, u->hp + dt * 5.0f);
                }
            }
            if (u->hp <= 0.0f) {
                u->hp = 0.0f; u->fainting = true; u->faint_timer = 0.42f;
                sim->total_ko++;
                continue;
            }
        }

        // Frozen Pokemon cannot move or attack until thawed!
        if (u->status == STATUS_FREEZE) {
            u->vx *= expf(-dt * 8.0f);
            u->vy *= expf(-dt * 8.0f);
            u->x += u->kb_vx * dt;
            u->y += u->kb_vy * dt;
            u->kb_vx *= expf(-dt * kb_friction);
            u->kb_vy *= expf(-dt * kb_friction);
            continue;
        }
        if (u->status == STATUS_PARALYZE) speed_mult *= 0.62f;

        // Injured Pokemon naturally forage toward nearby ready Berry Bushes!
        int berry_target = -1;
        if (u->hp < u->max_hp * 0.72f) {
            float best_bd = 220.0f;
            for (int p = 0; p < MAX_PROPS; p++) {
                TerrainProp *pr = &sim->terrain.props[p];
                if (!pr->active || pr->type != PROP_BERRY || !pr->berries_ready) continue;
                float d = hypotf(pr->x - u->x, pr->y - u->y);
                if (d < best_bd) { best_bd = d; berry_target = p; }
            }
            if (berry_target >= 0 && best_bd < sp->radius + 20.0f) {
                TerrainProp *pr = &sim->terrain.props[berry_target];
                pr->berries_ready = false;
                pr->regrow_timer = 11.0f;
                u->hp = fminf(u->max_hp, u->hp + u->max_hp * 0.35f);
                grant_xp(sim, u, 12.0f);
                spawn_burst(sim, u->x, u->y - 16.0f, (Color){98, 224, 118, 255}, 8, 72.0f, 3.5f);
                spawn_floater(sim, u->x, u->y - 34.0f, "+BERRY", (Color){54, 178, 86, 255}, 0.9f, false);
                audio_play(SFX_BERRY, 0.10f);
                berry_target = -1;
            }
        }

        // Find nearest enemy target
        int target_idx = -1;
        float best_score = 1e9f;
        float best_dist = 1e9f;

        for (int j = 0; j < MAX_UNITS; j++) {
            if (j == i) continue;
            const Unit *o = &sim->units[j];
            if (!o->active || o->fainting) continue;
            if (!are_enemies(sim, u, o)) continue;
            float dx = o->x - u->x;
            float dy = o->y - u->y;
            float d = sqrtf(dx * dx + dy * dy);
            // Slight AI tactical bias toward targets they're Super Effective against!
            const SpeciesDef *osp = &SPECIES[o->display_species];
            float eff = poke_type_multiplier(sp->type1, osp->type1, osp->type2);
            float score = d * ((eff >= 2.0f) ? 0.84f : 1.0f);
            if (score < best_score) {
                best_score = score;
                best_dist = d;
                target_idx = j;
            }
        }

        // Compute desired velocity
        float want_vx = 0.0f, want_vy = 0.0f;
        float move_speed = sp->speed * speed_mult * (1.0f + (u->level - 1) * 0.025f);

        if (berry_target >= 0) {
            TerrainProp *pr = &sim->terrain.props[berry_target];
            float dx = pr->x - u->x, dy = pr->y - u->y;
            float d = fmaxf(1.0f, sqrtf(dx * dx + dy * dy));
            want_vx = (dx / d) * move_speed * 1.05f;
            want_vy = (dy / d) * move_speed * 1.05f;
        } else if (target_idx >= 0) {
            const Unit *t = &sim->units[target_idx];
            float dx = t->x - u->x, dy = t->y - u->y;
            float d = fmaxf(1.0f, sqrtf(dx * dx + dy * dy));
            float nx = dx / d, ny = dy / d;

            // Preferred combat engagement range based on unlocked FireRed moves!
            float max_range = sp->moves[0].range;
            if (u->xp >= 25.0f && sp->moves[1].range > max_range) max_range = sp->moves[1].range;
            if (u->xp >= 75.0f && sp->moves[2].range > max_range) max_range = sp->moves[2].range;
            float desired_dist = (max_range > 120.0f) ? (max_range * 0.72f) : (sp->radius + SPECIES[t->display_species].radius + 4.0f);

            if (d > desired_dist) {
                want_vx = nx * move_speed;
                want_vy = ny * move_speed;
            } else if (max_range > 140.0f && d < max_range * 0.36f) {
                // Ranged casters gently kite back a little
                want_vx = -nx * move_speed * 0.55f;
                want_vy = -ny * move_speed * 0.55f;
            } else {
                // Subtle tactical strafe while reloading!
                float strafe = ((i & 1) ? 1.0f : -1.0f) * 0.35f;
                want_vx = -ny * move_speed * strafe;
                want_vy =  nx * move_speed * strafe;
            }

            // Passive combat survival XP (slow trickle so tanks like Snorlax still level up!)
            grant_xp(sim, u, dt * 0.55f);

            // Attempt Attack!
            if (u->attack_cd <= 0.0f) {
                int mv_idx = choose_move_by_xp(u, t, best_dist);
                float effective_range = sp->moves[mv_idx].range + SPECIES[t->display_species].radius;
                if (best_dist <= effective_range) {
                    execute_move(sim, i, target_idx, mv_idx);
                }
            }
        } else {
            // Idle behavior: Snorlax naps to recover HP! Others gently mill around.
            if (sp->dex_id == 143 && u->hp < u->max_hp) {
                u->nap_timer += dt;
                if (u->nap_timer > 1.5f) {
                    u->hp = fminf(u->max_hp, u->hp + dt * 14.0f);
                }
            }
        }

        // Soft Battle-Draw-style crowding separation via spatial hash
        float sep_x = 0.0f, sep_y = 0.0f;
        int gx = (int)clampf(u->x / HASH_CELL, 0, HASH_W - 1);
        int gy = (int)clampf(u->y / HASH_CELL, 0, HASH_H - 1);
        for (int oy = -1; oy <= 1; oy++) {
            int ny_c = gy + oy;
            if (ny_c < 0 || ny_c >= HASH_H) continue;
            for (int ox = -1; ox <= 1; ox++) {
                int nx_c = gx + ox;
                if (nx_c < 0 || nx_c >= HASH_W) continue;
                const HashBucket *b = &g_hash[ny_c][nx_c];
                for (int k = 0; k < b->count; k++) {
                    int j = b->ids[k];
                    if (j == i) continue;
                    const Unit *o = &sim->units[j];
                    float dx = u->x - o->x;
                    float dy = u->y - o->y;
                    float min_d = (sp->radius + SPECIES[o->display_species].radius) * 0.88f;
                    float d2 = dx * dx + dy * dy;
                    if (d2 > 0.01f && d2 < min_d * min_d) {
                        float d = sqrtf(d2);
                        float push = (min_d - d) / min_d;
                        sep_x += (dx / d) * push * 135.0f;
                        sep_y += (dy / d) * push * 135.0f;
                    }
                }
            }
        }

        // Smooth acceleration (slippery on Ice!)
        float accel = (surf == SURF_ICE && !sp->is_flying) ? 2.4f : 9.5f;
        u->vx += (want_vx + sep_x - u->vx) * clampf(dt * accel, 0.0f, 1.0f);
        u->vy += (want_vy + sep_y - u->vy) * clampf(dt * accel, 0.0f, 1.0f);

        u->x += (u->vx + u->kb_vx) * dt;
        u->y += (u->vy + u->kb_vy) * dt;
        u->kb_vx *= expf(-dt * kb_friction);
        u->kb_vy *= expf(-dt * kb_friction);

        // Update sprite facing smoothly from movement or target
        if (fabsf(u->vx) > 12.0f) {
            u->facing_x = (u->vx > 0.0f) ? 1.0f : -1.0f;
        }

        // Bouncy walk-hop stride proportional to actual ground speed
        float spd = sqrtf(u->vx * u->vx + u->vy * u->vy);
        if (spd > 8.0f) {
            u->hop_phase += dt * (7.5f + spd * 0.06f);
        }

        // Prop collisions (Boulders, Trees, Voltorb Mines!)
        for (int p = 0; p < MAX_PROPS; p++) {
            TerrainProp *pr = &sim->terrain.props[p];
            if (!pr->active) continue;
            float dx = u->x - pr->x;
            float dy = u->y - pr->y;
            float d = sqrtf(dx * dx + dy * dy);

            if (pr->type == PROP_TRAP && pr->armed && pr->arm_timer <= 0.0f && !sp->is_flying) {
                if (d < sp->radius + pr->radius) {
                    pr->armed = false;
                    pr->active = false;
                    sim->terrain.prop_count--;
                    detonate_explosion(sim, -1, pr->x, pr->y - 8.0f, 92.0f, 74.0f, 360.0f, TYPE_ELECTRIC);
                }
            } else if ((pr->type == PROP_WALL || pr->type == PROP_TREE) && !sp->is_flying) {
                float min_d = sp->radius + pr->radius * 0.85f;
                if (d > 0.01f && d < min_d) {
                    float overlap = min_d - d;
                    u->x += (dx / d) * overlap;
                    u->y += (dy / d) * overlap;
                    // Heavy Pokemon (Machamp, Rhydon, Snorlax, Onix, Blastoise) smash boulders & topple trees!
                    if (sp->is_heavy && spd > 28.0f) {
                        pr->hp -= dt * 42.0f;
                        pr->shake = 0.5f;
                        if (pr->hp <= 0.0f) {
                            pr->active = false;
                            sim->terrain.prop_count--;
                            spawn_burst(sim, pr->x, pr->y - 16.0f,
                                        (pr->type == PROP_TREE) ? (Color){78, 168, 72, 255} : (Color){144, 140, 148, 255},
                                        12, 130.0f, 4.5f);
                        }
                    }
                }
            }
        }

        // Keep inside battlefield bounds cleanly
        u->x = clampf(u->x, 22.0f, (float)sim->view_w - 22.0f);
        u->y = clampf(u->y, 62.0f, (float)sim->view_h - 28.0f);
    }

    // 2. Update Projectiles
    for (int i = 0; i < MAX_PROJ; i++) {
        Projectile *pr = &sim->projs[i];
        if (!pr->active) continue;

        pr->life -= dt;
        if (pr->life <= 0.0f) { pr->active = false; continue; }

        pr->x += pr->vx * dt;
        pr->y += pr->vy * dt;
        pr->spin += dt * 11.0f;

        // Elemental trail particles
        if (frand01() < 0.45f) {
            Color tc = poke_type_color(pr->type);
            spawn_particle(sim, pr->x + frand_range(-3, 3), pr->y + frand_range(-3, 3),
                           -pr->vx * 0.12f, -pr->vy * 0.12f - 10.0f,
                           pr->radius * 0.36f, 0.22f, tc, 0.0f, false);
        }

        // Terrain reactions along projectile path
        if (pr->type == TYPE_FIRE)  terrain_ignite_area(&sim->terrain, pr->x, pr->y + 10.0f, pr->radius + 6.0f);
        if (pr->type == TYPE_ICE)   terrain_freeze_area(&sim->terrain, pr->x, pr->y + 10.0f, pr->radius + 4.0f);
        if (pr->type == TYPE_WATER) terrain_cool_lava_area(&sim->terrain, pr->x, pr->y + 10.0f, pr->radius + 6.0f);

        // Bounds check
        if (pr->x < -30 || pr->x > sim->view_w + 30 || pr->y < -30 || pr->y > sim->view_h + 30) {
            pr->active = false;
            continue;
        }

        // Hit Boulders or Voltorb Traps
        bool stopped = false;
        for (int p = 0; p < MAX_PROPS; p++) {
            TerrainProp *prop = &sim->terrain.props[p];
            if (!prop->active) continue;
            float d = hypotf(pr->x - prop->x, (pr->y + 8.0f) - prop->y);
            if (prop->type == PROP_TRAP && prop->armed && d < pr->radius + prop->radius + 4.0f) {
                prop->armed = false;
                prop->active = false;
                sim->terrain.prop_count--;
                detonate_explosion(sim, pr->owner_idx, prop->x, prop->y - 8.0f, 92.0f, 74.0f, 360.0f, TYPE_ELECTRIC);
                stopped = true;
                break;
            } else if (prop->type == PROP_WALL && d < pr->radius + prop->radius * 0.85f) {
                prop->hp -= pr->power * 0.65f;
                prop->hit_flash = 0.8f;
                prop->shake = 0.7f;
                spawn_burst(sim, pr->x, pr->y, poke_type_color(pr->type), 5, 75.0f, 3.0f);
                if (prop->hp <= 0.0f) {
                    prop->active = false;
                    sim->terrain.prop_count--;
                }
                if (!pr->piercing) { stopped = true; break; }
            }
        }
        if (stopped) { pr->active = false; continue; }

        // Hit Enemy Pokemon
        float spd = fmaxf(1.0f, hypotf(pr->vx, pr->vy));
        float pnx = pr->vx / spd, pny = pr->vy / spd;
        for (int j = 0; j < MAX_UNITS; j++) {
            Unit *u = &sim->units[j];
            if (!u->active || u->fainting || j == pr->owner_idx) continue;
            bool is_enemy = sim->team_battle ? (u->team != pr->owner_team) : (u->species_id != pr->owner_species);
            if (!is_enemy) continue;

            float d = hypotf(pr->x - u->x, pr->y - (u->y - 14.0f));
            if (d <= pr->radius + SPECIES[u->display_species].radius * 0.88f) {
                apply_damage(sim, pr->owner_idx, j, pr->type, pr->power, pr->knockback,
                             pnx, pny, pr->status, pr->status_chance);
                if (pr->type == TYPE_ELECTRIC) {
                    conduct_water_lightning(sim, pr->owner_idx, u->x, u->y, pr->power);
                }
                if (pr->is_fire_blast || pr->radius >= 20.0f) {
                    // Big elemental splash on Fire Blast / Sludge Bomb / Shadow Ball / Zap Cannon!
                    spawn_ring(sim, pr->x, pr->y, pr->radius * 2.2f, pr->type, 0.30f, true);
                    for (int k = 0; k < MAX_UNITS; k++) {
                        if (k == j || k == pr->owner_idx) continue;
                        Unit *o = &sim->units[k];
                        if (!o->active || o->fainting) continue;
                        bool en2 = sim->team_battle ? (o->team != pr->owner_team) : (o->species_id != pr->owner_species);
                        if (!en2) continue;
                        if (hypotf(o->x - pr->x, (o->y - 14.0f) - pr->y) <= pr->radius * 2.1f) {
                            apply_damage(sim, pr->owner_idx, k, pr->type, pr->power * 0.55f,
                                         pr->knockback * 0.65f, pnx, pny, pr->status, pr->status_chance * 0.5f);
                        }
                    }
                }
                if (!pr->piercing) {
                    pr->active = false;
                    break;
                } else {
                    // Piercing stream puffs hit once then dissipate
                    pr->active = false;
                    break;
                }
            }
        }
    }

    // 3. Update Beams & Rings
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

    // Track Team Battle stepped time-series & detect Victory cleanly!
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
                for (int i = 0; i < MAX_UNITS; i++) {
                    if (!sim->units[i].active || sim->units[i].fainting) continue;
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

// ==================== Y-SORTED RENDERING ====================

typedef struct {
    float y;
    int kind; // 0 = prop, 1 = unit
    int index;
} DrawItem;

static DrawItem g_draw_list[MAX_UNITS + MAX_PROPS];

static int compare_draw_items(const void *a, const void *b) {
    float ya = ((const DrawItem *)a)->y;
    float yb = ((const DrawItem *)b)->y;
    if (ya < yb) return -1;
    if (ya > yb) return 1;
    return 0;
}

// Crisp pixel-stepped oval shadow (zero blurry vector ovals under GBA sprites!)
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

// Crisp pixel-art 5-point golden star (9x9 snapped 2px pixels — NEVER a blurry vector pentagon!)
static void draw_pixel_star(int cx, int cy) {
    // Dark outline behind gold pixel star
    Color out  = {120,  68,  10, 255};
    Color gold = {255, 214,  38, 255};
    Color hi   = {255, 248, 178, 255};
    DrawRectangle(cx - 2, cy - 6, 4, 12, out);
    DrawRectangle(cx - 6, cy - 2, 12, 4, out);
    DrawRectangle(cx - 4, cy - 4, 8, 8, out);
    // Crisp 5-point star silhouette
    DrawRectangle(cx - 1, cy - 5, 2, 10, gold);
    DrawRectangle(cx - 5, cy - 1, 10, 2, gold);
    DrawRectangle(cx - 3, cy - 3, 6, 6, gold);
    DrawRectangle(cx - 4, cy + 2, 2, 2, gold);
    DrawRectangle(cx + 2, cy + 2, 2, 2, gold);
    DrawRectangle(cx - 1, cy - 3, 2, 2, hi);
}

static void draw_unit(const BattleSim *sim, const Unit *u) {
    const SpeciesDef *sp = &SPECIES[u->display_species];
    const SpeciesSprite *spr = &SPECIES_SPRITES[u->display_species];

    float alpha = u->fainting ? clampf(u->faint_timer / 0.42f, 0.0f, 1.0f) : 1.0f;
    float spd = hypotf(u->vx, u->vy);

    float hover = sp->is_flying ? (10.0f + sinf(sim->time * 5.2f + u->hop_phase) * 3.5f) : 0.0f;
    float hop   = (!sp->is_flying && spd > 8.0f) ? (fabsf(sinf(u->hop_phase)) * 5.2f) : 0.0f;
    if (u->status == STATUS_FREEZE) hop = 0.0f;

    float sx_scale = 1.0f;
    float sy_scale = 1.0f;
    if (!sp->is_flying && spd > 8.0f && u->status != STATUS_FREEZE) {
        float s = sinf(u->hop_phase * 2.0f) * 0.055f;
        sx_scale = 1.0f - s;
        sy_scale = 1.0f + s;
    }

    float px = u->x + u->lunge_x;
    float py = u->y + u->lunge_y;

    // 1. Terrain-aware crisp pixel shadow (water ripple ring on Water, green on Grass, suppressed on Lava!)
    SurfaceType under = terrain_surface_at(&sim->terrain, u->x, u->y);
    float sh_shrink = 1.0f - clampf((hover + hop) * 0.015f, 0.0f, 0.30f);
    float sh_rx = sp->radius * 0.96f * sh_shrink;
    float sh_ry = sp->radius * 0.38f * sh_shrink;

    if (!sp->is_flying && under == SURF_WATER) {
        // Crisp white-cyan pixel water ripple ring around wading/swimming Pokemon feet!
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

    // 2. Bold, high-contrast Team Battle grounded medallion (with white outer rim so it pops on ALL terrains!)
    if (sim->team_battle && !u->fainting) {
        Color fill_c = (u->team == TEAM_RED) ? (Color){236, 56, 50, 235} : (Color){38, 108, 238, 235};
        float rx = sh_rx + 5.0f;
        float ry = sh_ry + 2.5f;
        DrawEllipseLines((int)u->x, (int)(u->y + 1.0f), rx + 1.5f, ry + 1.5f, (Color){255, 255, 255, 230});
        DrawEllipseLines((int)u->x, (int)(u->y + 1.0f), rx,        ry,        fill_c);
        DrawEllipseLines((int)u->x, (int)(u->y + 1.0f), rx - 1.2f, ry - 1.0f, fill_c);
    }

    // 3. Official FireRed Pixel-Art Sprite!
    if (spr->loaded) {
        float base_scale = 1.18f * sp->scale;
        float draw_w = spr->trim_w * base_scale * sx_scale;
        float draw_h = spr->trim_h * base_scale * sy_scale;

        bool flip = sp->faces_left ? (u->facing_x > 0.0f) : (u->facing_x < 0.0f);
        Rectangle src = {
            (float)spr->trim_x,
            (float)spr->trim_y,
            flip ? -(float)spr->trim_w : (float)spr->trim_w,
            (float)spr->trim_h
        };
        Rectangle dst = {px, py - hover - hop, draw_w, draw_h};
        Vector2 origin = {draw_w * 0.5f, draw_h - 1.0f};

        float rot = 0.0f;
        if (u->fainting) {
            rot = (1.0f - alpha) * 75.0f * u->facing_x;
        } else if (!sp->is_flying && spd > 12.0f) {
            rot = sinf(u->hop_phase) * 4.8f;
        }

        Color tint = WHITE;
        if (u->is_ditto_copy) {
            tint = (Color){255, 204, 240, 255};
        }
        if (u->status == STATUS_POISON) {
            tint = (Color){222, 186, 248, 255};
        } else if (u->status == STATUS_BURN) {
            tint = (Color){255, 206, 178, 255};
        } else if (u->status == STATUS_FREEZE) {
            tint = (Color){180, 234, 255, 255};
        }
        if (u->hit_flash > 0.25f) {
            sx_scale *= (1.0f + 0.12f * u->hit_flash);
            sy_scale *= (1.0f - 0.10f * u->hit_flash);
            draw_w = spr->trim_w * base_scale * sx_scale;
            draw_h = spr->trim_h * base_scale * sy_scale;
            dst = (Rectangle){px, py - hover - hop, draw_w, draw_h};
            origin = (Vector2){draw_w * 0.5f, draw_h - 1.0f};
            tint = (Color){255, 168, 152, 255};
        }
        tint.a = (unsigned char)(255.0f * alpha);

        DrawTexturePro(spr->tex, src, dst, origin, rot, tint);

        // Translucent Ice Crystal block encasing Frozen Pokemon!
        if (u->status == STATUS_FREEZE && !u->fainting) {
            int ix = (int)(px - draw_w * 0.48f);
            int iy = (int)(py - hover - draw_h * 0.96f);
            int iw = (int)(draw_w * 0.96f);
            int ih = (int)(draw_h * 0.98f);
            DrawRectangle(ix, iy, iw, ih, (Color){156, 226, 255, 118});
            DrawRectangleLinesEx((Rectangle){(float)ix, (float)iy, (float)iw, (float)ih}, 2.0f, (Color){224, 248, 255, 235});
        }
    }
}

// Dedicated Post-Sprite Overlay Pass: Zero-Flicker Integer HP Bars & Crisp Pixel Veteran Stars!
// Rendered AFTER all sprites so they NEVER get clipped/stamped onto neighbor Pokemon faces!
static void draw_unit_overlays(const BattleSim *sim) {
    for (int i = 0; i < MAX_UNITS; i++) {
        const Unit *u = &sim->units[i];
        if (!u->active || u->fainting) continue;

        const SpeciesDef *sp = &SPECIES[u->display_species];
        const SpeciesSprite *spr = &SPECIES_SPRITES[u->display_species];
        if (!spr->loaded) continue;

        float spd = hypotf(u->vx, u->vy);
        float hover = sp->is_flying ? (10.0f + sinf(sim->time * 5.2f + u->hop_phase) * 3.5f) : 0.0f;
        float hop   = (!sp->is_flying && spd > 8.0f) ? (fabsf(sinf(u->hop_phase)) * 5.2f) : 0.0f;
        if (u->status == STATUS_FREEZE) hop = 0.0f;

        float draw_h = spr->trim_h * 1.18f * sp->scale;
        int px = (int)roundf(u->x + u->lunge_x);
        int top_y = (int)roundf(u->y + u->lunge_y - hover - hop - draw_h);

        bool show_hp = (u->hp < u->max_hp * 0.99f);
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
            // Crisp 1px dark FireRed border + dark empty track + solid zero-flicker fill!
            DrawRectangle(bx - 1, by - 1, bw + 2, bh + 2, (Color){24, 26, 34, 240});
            DrawRectangle(bx, by, bw, bh, (Color){56, 60, 72, 240});
            DrawRectangle(bx, by, fill_w, bh, hp_col);
            // Bright 1px top sheen on FireRed HP bar
            DrawRectangle(bx, by, fill_w, 1, (Color){255, 255, 255, 90});
        }

        // Crisp Pixel-Art 5-Point Golden Veteran Star(s) for Lv 3+ / Lv 5+ XP Veterans!
        if (u->level >= 3) {
            int sy = top_y - (show_hp ? 15 : 8);
            if (u->level >= 5) {
                draw_pixel_star(px - 6, sy);
                draw_pixel_star(px + 6, sy);
            } else {
                draw_pixel_star(px, sy);
            }
        }
    }
}

// Pixel-Snapped FireRed Retro Projectiles (NO smooth vector teardrops or Keynote triangles!)
static void draw_projectile(const Projectile *pr) {
    Color c = poke_type_color(pr->type);
    Color dk = poke_type_dark_color(pr->type);
    int x = ((int)roundf(pr->x) / 2) * 2;
    int y = ((int)roundf(pr->y) / 2) * 2;
    int r = (int)fmaxf(4.0f, roundf(pr->radius * 0.78f));

    if (pr->is_fire_blast) {
        // Iconic pixel-art 5-arm FireRed Fire Blast star!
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
        // Foaming pixel water orb/jet with crisp blue outline & bright foam cap!
        DrawRectangle(x - r,     y - r + 2, r * 2,     r * 2 - 4, (Color){32, 98, 182, 255});
        DrawRectangle(x - r + 2, y - r,     r * 2 - 4, r * 2,     (Color){32, 98, 182, 255});
        DrawRectangle(x - r + 2, y - r + 2, r * 2 - 4, r * 2 - 4, (Color){68, 174, 250, 255});
        DrawRectangle(x - r + 3, y - r + 3, fmaxf(2, r / 2), fmaxf(2, r / 2), (Color){232, 250, 255, 255});
    } else if (pr->type == TYPE_GRASS) {
        // Crisp spinning pixel-art Razor Leaf blade (NO smooth vector triangle!)
        int phase = ((int)(pr->spin * 2.5f)) & 3;
        Color l_out = {28, 88, 36, 255};
        Color l_mid = {78, 188, 66, 255};
        Color l_hi  = {164, 236, 106, 255};
        if (phase == 0 || phase == 2) {
            DrawRectangle(x - 8, y - 2, 16, 4, l_out);
            DrawRectangle(x - 6, y - 4, 12, 8, l_out);
            DrawRectangle(x - 6, y - 2, 12, 4, l_mid);
            DrawRectangle(x - 4, y - 2, 6, 2, l_hi);
        } else {
            DrawRectangle(x - 2, y - 8, 4, 16, l_out);
            DrawRectangle(x - 4, y - 6, 8, 12, l_out);
            DrawRectangle(x - 2, y - 6, 4, 12, l_mid);
            DrawRectangle(x - 2, y - 4, 2, 6, l_hi);
        }
    } else if (pr->type == TYPE_GHOST) {
        // Pulsing pixel Shadow Ball with dark core + violet aura
        DrawRectangle(x - r - 2, y - r,     r * 2 + 4, r * 2,     (Color){132, 78, 196, 190});
        DrawRectangle(x - r,     y - r - 2, r * 2,     r * 2 + 4, (Color){132, 78, 196, 190});
        DrawRectangle(x - r + 2, y - r + 2, r * 2 - 4, r * 2 - 4, (Color){44, 22, 82, 255});
        DrawRectangle(x - 2,     y - 2,     4,         4,         (Color){206, 158, 255, 255});
    } else if (pr->type == TYPE_ROCK) {
        // Chunky pixel stone boulder projectile
        DrawRectangle(x - r,     y - r + 2, r * 2,     r * 2 - 4, (Color){68, 60, 54, 255});
        DrawRectangle(x - r + 2, y - r,     r * 2 - 4, r * 2,     (Color){68, 60, 54, 255});
        DrawRectangle(x - r + 2, y - r + 2, r * 2 - 4, r * 2 - 4, (Color){164, 148, 118, 255});
        DrawRectangle(x - r + 2, y - r + 2, r - 2,     r - 2,     (Color){210, 198, 174, 255});
    } else if (pr->type == TYPE_NORMAL) {
        // Crisp pixel Swift star!
        draw_pixel_star(x, y);
    } else if (pr->type == TYPE_FIRE) {
        // Pixel FireRed fireball/ember puff
        DrawRectangle(x - r,     y - r + 2, r * 2,     r * 2 - 4, (Color){196, 48, 18, 255});
        DrawRectangle(x - r + 2, y - r,     r * 2 - 4, r * 2,     (Color){196, 48, 18, 255});
        DrawRectangle(x - r + 2, y - r + 2, r * 2 - 4, r * 2 - 4, (Color){250, 124, 28, 255});
        DrawRectangle(x - r / 2, y - r / 2, r,         r,         (Color){255, 232, 98, 255});
    } else if (pr->type == TYPE_ICE) {
        // Crisp pixel Ice diamond shard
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
        // Pixel-snapped jagged FireRed Thunderbolt / Thunder arc!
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
        // Impact flash burst at strike point
        int ix = ((int)b->x1 / 2) * 2, iy = ((int)b->y1 / 2) * 2;
        int br = (int)(12.0f * t);
        DrawRectangle(ix - br, iy - 2, br * 2, 4, (Color){255, 248, 178, (unsigned char)(245 * t)});
        DrawRectangle(ix - 2, iy - br, 4, br * 2, (Color){255, 248, 178, (unsigned char)(245 * t)});
    } else {
        // Hyper Beam / Solar Beam / Psybeam glowing core with dark contrast rim!
        Vector2 p0 = {b->x0, b->y0}, p1 = {b->x1, b->y1};
        DrawLineEx(p0, p1, b->width * 1.95f * t, (Color){dk.r, dk.g, dk.b, (unsigned char)(140 * t)});
        DrawLineEx(p0, p1, b->width * 1.35f * t, (Color){c.r, c.g, c.b, (unsigned char)(240 * t)});
        DrawLineEx(p0, p1, b->width * 0.55f * t, (Color){255, 255, 255, (unsigned char)(250 * t)});
        int ox = ((int)b->x0 / 2) * 2, oy = ((int)b->y0 / 2) * 2;
        int orad = (int)(b->width * 0.85f * t);
        DrawRectangle(ox - orad, oy - orad, orad * 2, orad * 2, (Color){255, 255, 255, (unsigned char)(220 * t)});
    }
}

// Crisp segmented retro pixel shockwave ring (replaces washed-out PowerPoint circles!)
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
        if ((s & 3) == 0) {
            DrawRectangle(px - 1, py - 1, 2, 2, (Color){255, 255, 255, (unsigned char)(230 * t)});
        }
    }
}

void sim_render(BattleSim *sim, Font ui_font) {
    // 1. Hard-Edged Organic FireRed Ground Terrain Surfaces
    terrain_draw_surfaces(&sim->terrain, sim->time);

    // 2. Team Battle center divider + clear subtle RED TEAM / BLUE TEAM arena headers!
    if (sim->team_battle) {
        float mid = sim->view_w * 0.5f;
        for (int y = 96; y < sim->view_h - 125; y += 16) {
            DrawRectangle((int)mid - 1, y, 2, 9, (Color){184, 192, 208, 165});
        }
        DrawRectangleGradientH(0, 0, 14, sim->view_h, (Color){236, 68, 62, 32}, BLANK);
        DrawRectangleGradientH(sim->view_w - 14, 0, 14, sim->view_h, BLANK, (Color){44, 118, 240, 32});

        const char *rl = "RED TEAM";
        const char *bl = "BLUE TEAM";
        Vector2 rsz = MeasureTextEx(ui_font, rl, 13.0f, 1.4f);
        Vector2 bsz = MeasureTextEx(ui_font, bl, 13.0f, 1.4f);
        DrawTextEx(ui_font, rl, (Vector2){mid * 0.5f - rsz.x * 0.5f, 94.0f}, 13.0f, 1.4f, (Color){224, 62, 56, 175});
        DrawTextEx(ui_font, bl, (Vector2){mid + mid * 0.5f - bsz.x * 0.5f, 94.0f}, 13.0f, 1.4f, (Color){46, 116, 232, 175});
    }

    // 3. Expanding Retro Pixel Shockwave Rings
    for (int i = 0; i < MAX_RINGS; i++) {
        if (sim->rings[i].active) draw_pixel_shockwave(&sim->rings[i]);
    }

    // 4. Water ripple ring particles (drawn under sprites)
    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle *p = &sim->particles[i];
        if (!p->active || !p->is_ring) continue;
        float t = clampf(p->life / p->max_life, 0.0f, 1.0f);
        float r = p->size * (1.0f + (1.0f - t) * 0.85f);
        DrawEllipseLines((int)p->x, (int)p->y, r, r * 0.45f,
                         (Color){222, 248, 255, (unsigned char)(190 * t)});
    }

    // 5. Y-Sorted World Props & Official FireRed Pokemon Sprites!
    int count = 0;
    for (int i = 0; i < MAX_PROPS; i++) {
        if (!sim->terrain.props[i].active) continue;
        g_draw_list[count++] = (DrawItem){sim->terrain.props[i].y, 0, i};
    }
    for (int i = 0; i < MAX_UNITS; i++) {
        if (!sim->units[i].active) continue;
        g_draw_list[count++] = (DrawItem){sim->units[i].y, 1, i};
    }
    qsort(g_draw_list, (size_t)count, sizeof(DrawItem), compare_draw_items);

    for (int i = 0; i < count; i++) {
        if (g_draw_list[i].kind == 0) {
            terrain_draw_prop(&sim->terrain, &sim->terrain.props[g_draw_list[i].index], sim->time);
        } else {
            draw_unit(sim, &sim->units[g_draw_list[i].index]);
        }
    }

    // 6. Dedicated Post-Sprite Overlay Pass (Zero-Flicker HP Bars + Crisp Pixel Veteran Stars!)
    draw_unit_overlays(sim);

    // 7. Pixel-Snapped Projectiles & Beams
    for (int i = 0; i < MAX_PROJ; i++) {
        if (sim->projs[i].active) draw_projectile(&sim->projs[i]);
    }
    for (int i = 0; i < MAX_BEAMS; i++) {
        if (sim->beams[i].active) draw_beam(&sim->beams[i]);
    }

    // 8. Crisp Pixel Square Sparks & Burst Particles (GBA-harmonized!)
    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle *p = &sim->particles[i];
        if (!p->active || p->is_ring) continue;
        float t = clampf(p->life / p->max_life, 0.0f, 1.0f);
        int sz = ((int)fmaxf(2.0f, roundf(p->size * (0.45f + 0.55f * t))) / 2) * 2;
        if (sz < 2) sz = 2;
        int px = ((int)p->x / 2) * 2;
        int py = ((int)p->y / 2) * 2;
        DrawRectangle(px - sz / 2, py - sz / 2, sz, sz,
                      (Color){p->col.r, p->col.g, p->col.b, (unsigned char)(p->col.a * t)});
    }

    // 9. Crisp 2px Dark-Outlined Floating Combat Callouts (100% legible over white, water, & Pikachus!)
    for (int i = 0; i < MAX_FLOATERS; i++) {
        const Floater *f = &sim->floaters[i];
        if (!f->active) continue;
        float t = clampf(f->life / f->max_life, 0.0f, 1.0f);
        float a = clampf(t * 2.4f, 0.0f, 1.0f);
        float fsz = 14.5f * f->scale;
        Vector2 sz = MeasureTextEx(ui_font, f->text, fsz, 0.5f);
        Vector2 pos = {floorf(f->x - sz.x * 0.5f), floorf(f->y)};
        Color out = {24, 24, 30, (unsigned char)(245 * a)};
        const float offs[8][2] = {{-1.8f,0},{1.8f,0},{0,-1.8f},{0,1.8f},{-1.3f,-1.3f},{1.3f,-1.3f},{-1.3f,1.3f},{1.3f,1.3f}};
        for (int k = 0; k < 8; k++) {
            DrawTextEx(ui_font, f->text, (Vector2){pos.x + offs[k][0], pos.y + offs[k][1]}, fsz, 0.5f, out);
        }
        // Bright vivid fill (lightly lifted so it pops brilliantly inside dark outline!)
        Color tc = {
            (unsigned char)fminf(255.0f, f->col.r + 32),
            (unsigned char)fminf(255.0f, f->col.g + 32),
            (unsigned char)fminf(255.0f, f->col.b + 32),
            (unsigned char)(255 * a)
        };
        DrawTextEx(ui_font, f->text, pos, fsz, 0.5f, tc);
    }
}
