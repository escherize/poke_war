#ifndef POKE_TYPES_H
#define POKE_TYPES_H

#include "raylib.h"
#include <stdbool.h>

typedef enum {
    TYPE_NONE = -1,
    TYPE_NORMAL = 0,
    TYPE_FIRE,
    TYPE_WATER,
    TYPE_ELECTRIC,
    TYPE_GRASS,
    TYPE_ICE,
    TYPE_FIGHTING,
    TYPE_POISON,
    TYPE_GROUND,
    TYPE_FLYING,
    TYPE_PSYCHIC,
    TYPE_BUG,
    TYPE_ROCK,
    TYPE_GHOST,
    TYPE_DRAGON,
    TYPE_DARK,
    TYPE_STEEL,
    TYPE_COUNT
} PokeType;

typedef enum {
    STATUS_NONE = 0,
    STATUS_BURN,
    STATUS_FREEZE,
    STATUS_PARALYZE,
    STATUS_POISON
} StatusEffect;

typedef enum {
    MOVE_STYLE_MELEE = 0,     // Lunge / physical strike
    MOVE_STYLE_PROJECTILE,    // Single aimed orb/bolt/rock/star
    MOVE_STYLE_SPREAD,        // Multi-shot (Razor Leaf, Bubble Beam, Rock Blast, Swift)
    MOVE_STYLE_STREAM,        // Flamethrower / Hydro Pump / Ice Beam particle stream
    MOVE_STYLE_BEAM,          // Continuous piercing laser (Hyper Beam, Solar Beam, Psybeam)
    MOVE_STYLE_LIGHTNING,     // Sky bolt or jagged arc (Thunder Shock, Thunderbolt, Thunder)
    MOVE_STYLE_AOE_RING,      // Expanding shockwave (Earthquake, Body Slam, Surf, Blizzard)
    MOVE_STYLE_EXPLOSION,     // Self-Destruct / Explosion
    MOVE_STYLE_TRANSFORM,     // Ditto Transform
    MOVE_STYLE_METRONOME,     // Mew random move
    MOVE_STYLE_DASH           // Extreme Speed / Quick Attack / Sky Attack / Drill Peck
} MoveStyle;

typedef struct {
    const char *name;
    PokeType type;
    MoveStyle style;
    float power;          // Base FireRed power scaled for real-time combat
    float range;          // Attack activation range (px)
    float cooldown;       // Seconds between attacks
    float speed;          // Projectile speed or dash speed
    float radius;         // Hitbox / AoE radius
    float knockback;      // Impulse applied on hit
    StatusEffect status;  // Optional status infliction
    float status_chance;  // 0..1 chance to inflict status
    int count;            // Number of projectiles/hits for spread/stream
    int min_xp;           // Minimum XP required to unlock (0, 25, 75, 160)
} MoveDef;

const char *poke_type_name(PokeType t);
const char *poke_type_short(PokeType t);
Color poke_type_color(PokeType t);
Color poke_type_dark_color(PokeType t);
float poke_type_multiplier(PokeType move_type, PokeType def1, PokeType def2);
float poke_type_single_multiplier(PokeType move_type, PokeType def_type);

#endif
