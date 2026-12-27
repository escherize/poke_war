#include "species.h"
#include <stdio.h>

SpeciesSprite SPECIES_SPRITES[MAX_SPECIES] = {0};

// 32 Iconic Pokemon FireRed Species across 4 Tabs (8 per tab)
// Each species has 4 authentic Gen-III FireRed moves unlocked as XP increases:
//   moves[0]: Basic attack (0 XP)
//   moves[1]: Signature Move I (25 XP)
//   moves[2]: Power Move II (75 XP)
//   moves[3]: Ultimate FireRed Finisher (160 XP)
const SpeciesDef SPECIES[MAX_SPECIES] = {
    // ==================== TAB 1: STARTERS ====================
    {
        .dex_id = 4, .name = "Charmander", .tab = TAB_STARTERS,
        .type1 = TYPE_FIRE, .type2 = TYPE_NONE,
        .max_hp = 88, .attack = 17, .defense = 11, .speed = 86,
        .radius = 15, .mass = 0.9f, .scale = 1.0f,
        .is_flying = false, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {240, 120, 48, 255},
        .moves = {
            {"Scratch",      TYPE_NORMAL, MOVE_STYLE_MELEE,      14,  34, 0.72f, 220, 14, 95,  STATUS_NONE, 0.00f, 1, 0},
            {"Ember",        TYPE_FIRE,   MOVE_STYLE_PROJECTILE, 18, 165, 1.05f, 320, 10, 80,  STATUS_BURN, 0.25f, 1, 25},
            {"Flamethrower", TYPE_FIRE,   MOVE_STYLE_STREAM,     27, 195, 1.45f, 340, 15, 110, STATUS_BURN, 0.35f, 5, 75},
            {"Fire Blast",   TYPE_FIRE,   MOVE_STYLE_PROJECTILE, 44, 240, 2.25f, 290, 28, 210, STATUS_BURN, 0.55f, 1, 160}
        }
    },
    {
        .dex_id = 6, .name = "Charizard", .tab = TAB_STARTERS,
        .type1 = TYPE_FIRE, .type2 = TYPE_FLYING,
        .max_hp = 175, .attack = 28, .defense = 19, .speed = 98,
        .radius = 22, .mass = 2.0f, .scale = 1.12f,
        .is_flying = true, .is_swimmer = false, .is_heavy = true, .faces_left = true,
        .accent = {238, 102, 42, 255},
        .moves = {
            {"Wing Attack",  TYPE_FLYING, MOVE_STYLE_DASH,       22,  65, 0.88f, 340, 18, 145, STATUS_NONE, 0.00f, 1, 0},
            {"Flamethrower", TYPE_FIRE,   MOVE_STYLE_STREAM,     30, 210, 1.30f, 360, 16, 120, STATUS_BURN, 0.35f, 6, 25},
            {"Dragon Claw",  TYPE_DRAGON, MOVE_STYLE_MELEE,      34,  48, 0.95f, 260, 22, 180, STATUS_NONE, 0.00f, 1, 75},
            {"Blast Burn",   TYPE_FIRE,   MOVE_STYLE_AOE_RING,   54, 155, 2.60f, 250, 95, 270, STATUS_BURN, 0.65f, 1, 160}
        }
    },
    {
        .dex_id = 7, .name = "Squirtle", .tab = TAB_STARTERS,
        .type1 = TYPE_WATER, .type2 = TYPE_NONE,
        .max_hp = 98, .attack = 15, .defense = 16, .speed = 76,
        .radius = 15, .mass = 1.0f, .scale = 1.0f,
        .is_flying = false, .is_swimmer = true, .is_heavy = false, .faces_left = true,
        .accent = {72, 152, 238, 255},
        .moves = {
            {"Tackle",      TYPE_NORMAL, MOVE_STYLE_MELEE,      13,  32, 0.78f, 200, 14, 100, STATUS_NONE,   0.00f, 1, 0},
            {"Water Gun",   TYPE_WATER,  MOVE_STYLE_PROJECTILE, 18, 170, 1.05f, 330, 10, 115, STATUS_NONE,   0.00f, 1, 25},
            {"Bubble Beam", TYPE_WATER,  MOVE_STYLE_SPREAD,     22, 195, 1.38f, 310, 10, 115, STATUS_NONE,   0.00f, 4, 75},
            {"Hydro Pump",  TYPE_WATER,  MOVE_STYLE_STREAM,     42, 235, 2.20f, 410, 18, 260, STATUS_NONE,   0.00f, 6, 160}
        }
    },
    {
        .dex_id = 9, .name = "Blastoise", .tab = TAB_STARTERS,
        .type1 = TYPE_WATER, .type2 = TYPE_NONE,
        .max_hp = 195, .attack = 26, .defense = 25, .speed = 72,
        .radius = 22, .mass = 2.5f, .scale = 1.12f,
        .is_flying = false, .is_swimmer = true, .is_heavy = true, .faces_left = true,
        .accent = {56, 124, 224, 255},
        .moves = {
            {"Bite",       TYPE_DARK,  MOVE_STYLE_MELEE,    22,  42, 0.90f, 220, 18, 140, STATUS_NONE,   0.00f, 1, 0},
            {"Water Pulse",TYPE_WATER, MOVE_STYLE_PROJECTILE,26, 205, 1.22f, 340, 15, 160, STATUS_NONE,   0.00f, 1, 25},
            {"Surf",       TYPE_WATER, MOVE_STYLE_AOE_RING, 36, 145, 1.85f, 260, 95, 240, STATUS_NONE,   0.00f, 1, 75},
            {"Hydro Pump", TYPE_WATER, MOVE_STYLE_STREAM,   52, 265, 2.35f, 440, 20, 300, STATUS_NONE,   0.00f, 7, 160}
        }
    },
    {
        .dex_id = 1, .name = "Bulbasaur", .tab = TAB_STARTERS,
        .type1 = TYPE_GRASS, .type2 = TYPE_POISON,
        .max_hp = 96, .attack = 16, .defense = 14, .speed = 74,
        .radius = 15, .mass = 1.0f, .scale = 1.0f,
        .is_flying = false, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {86, 186, 86, 255},
        .moves = {
            {"Tackle",       TYPE_NORMAL, MOVE_STYLE_MELEE,      13,  34, 0.78f, 210, 14, 95,  STATUS_NONE,   0.00f, 1, 0},
            {"Vine Whip",    TYPE_GRASS,  MOVE_STYLE_MELEE,      19,  62, 0.95f, 280, 16, 125, STATUS_NONE,   0.00f, 1, 25},
            {"Razor Leaf",   TYPE_GRASS,  MOVE_STYLE_SPREAD,     23, 195, 1.35f, 350, 10, 85,  STATUS_NONE,   0.00f, 4, 75},
            {"Solar Beam",   TYPE_GRASS,  MOVE_STYLE_BEAM,       46, 270, 2.40f, 500, 18, 190, STATUS_NONE,   0.00f, 1, 160}
        }
    },
    {
        .dex_id = 3, .name = "Venusaur", .tab = TAB_STARTERS,
        .type1 = TYPE_GRASS, .type2 = TYPE_POISON,
        .max_hp = 200, .attack = 26, .defense = 23, .speed = 70,
        .radius = 23, .mass = 2.6f, .scale = 1.12f,
        .is_flying = false, .is_swimmer = false, .is_heavy = true, .faces_left = true,
        .accent = {62, 168, 92, 255},
        .moves = {
            {"Vine Whip",   TYPE_GRASS,  MOVE_STYLE_MELEE,    22,  68, 0.92f, 260, 20, 145, STATUS_NONE,   0.00f, 1, 0},
            {"Razor Leaf",  TYPE_GRASS,  MOVE_STYLE_SPREAD,   26, 210, 1.25f, 360, 12, 100, STATUS_NONE,   0.00f, 5, 25},
            {"Sludge Bomb", TYPE_POISON, MOVE_STYLE_PROJECTILE,34, 210, 1.55f, 310, 22, 140, STATUS_POISON, 0.45f, 1, 75},
            {"Solar Beam",  TYPE_GRASS,  MOVE_STYLE_BEAM,     54, 290, 2.45f, 520, 22, 210, STATUS_NONE,   0.00f, 1, 160}
        }
    },
    {
        .dex_id = 25, .name = "Pikachu", .tab = TAB_STARTERS,
        .type1 = TYPE_ELECTRIC, .type2 = TYPE_NONE,
        .max_hp = 82, .attack = 19, .defense = 11, .speed = 112,
        .radius = 15, .mass = 0.8f, .scale = 1.0f,
        .is_flying = false, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {246, 198, 30, 255},
        .moves = {
            {"Quick Attack", TYPE_NORMAL,   MOVE_STYLE_DASH,      14,  68, 0.68f, 380, 14, 105, STATUS_NONE,     0.00f, 1, 0},
            {"ThunderShock", TYPE_ELECTRIC, MOVE_STYLE_LIGHTNING, 20, 185, 1.05f, 400, 14, 70,  STATUS_PARALYZE, 0.25f, 1, 25},
            {"Thunderbolt",  TYPE_ELECTRIC, MOVE_STYLE_LIGHTNING, 32, 225, 1.45f, 450, 24, 110, STATUS_PARALYZE, 0.35f, 1, 75},
            {"Thunder",      TYPE_ELECTRIC, MOVE_STYLE_LIGHTNING, 48, 260, 2.25f, 500, 42, 185, STATUS_PARALYZE, 0.50f, 1, 160}
        }
    },
    {
        .dex_id = 133, .name = "Eevee", .tab = TAB_STARTERS,
        .type1 = TYPE_NORMAL, .type2 = TYPE_NONE,
        .max_hp = 88, .attack = 16, .defense = 13, .speed = 100,
        .radius = 14, .mass = 0.85f, .scale = 1.0f,
        .is_flying = false, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {184, 138, 86, 255},
        .moves = {
            {"Quick Attack", TYPE_NORMAL, MOVE_STYLE_DASH,   15,  72, 0.66f, 370, 14, 110, STATUS_NONE, 0.00f, 1, 0},
            {"Bite",         TYPE_DARK,   MOVE_STYLE_MELEE,  21,  38, 0.85f, 250, 15, 120, STATUS_NONE, 0.00f, 1, 25},
            {"Swift",        TYPE_NORMAL, MOVE_STYLE_SPREAD, 24, 210, 1.25f, 380, 10, 80,  STATUS_NONE, 0.00f, 5, 75},
            {"Take Down",    TYPE_NORMAL, MOVE_STYLE_DASH,   42, 120, 1.75f, 450, 20, 240, STATUS_NONE, 0.00f, 1, 160}
        }
    },

    // ==================== TAB 2: KANTO ====================
    {
        .dex_id = 18, .name = "Pidgeot", .tab = TAB_KANTO,
        .type1 = TYPE_NORMAL, .type2 = TYPE_FLYING,
        .max_hp = 136, .attack = 22, .defense = 16, .speed = 118,
        .radius = 19, .mass = 1.3f, .scale = 1.06f,
        .is_flying = true, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {184, 150, 104, 255},
        .moves = {
            {"Gust",        TYPE_FLYING, MOVE_STYLE_PROJECTILE, 17, 175, 0.90f, 350, 14, 145, STATUS_NONE, 0.00f, 1, 0},
            {"Wing Attack", TYPE_FLYING, MOVE_STYLE_DASH,       24,  95, 0.95f, 410, 18, 165, STATUS_NONE, 0.00f, 1, 25},
            {"Whirlwind",   TYPE_FLYING, MOVE_STYLE_AOE_RING,   26, 130, 1.60f, 280, 90, 310, STATUS_NONE, 0.00f, 1, 75},
            {"Sky Attack",  TYPE_FLYING, MOVE_STYLE_DASH,       48, 165, 2.05f, 520, 24, 260, STATUS_NONE, 0.00f, 1, 160}
        }
    },
    {
        .dex_id = 15, .name = "Beedrill", .tab = TAB_KANTO,
        .type1 = TYPE_BUG, .type2 = TYPE_POISON,
        .max_hp = 88, .attack = 22, .defense = 11, .speed = 116,
        .radius = 16, .mass = 0.8f, .scale = 1.02f,
        .is_flying = true, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {224, 188, 36, 255},
        .moves = {
            {"Poison Sting", TYPE_POISON, MOVE_STYLE_PROJECTILE, 14, 145, 0.72f, 380,  8,  60, STATUS_POISON, 0.30f, 1, 0},
            {"Twineedle",    TYPE_BUG,    MOVE_STYLE_SPREAD,     18, 160, 0.95f, 400,  8,  70, STATUS_POISON, 0.35f, 2, 25},
            {"Pin Missile",  TYPE_BUG,    MOVE_STYLE_SPREAD,     22, 195, 1.30f, 410,  9,  85, STATUS_NONE,   0.00f, 5, 75},
            {"Sludge Bomb",  TYPE_POISON, MOVE_STYLE_PROJECTILE, 40, 210, 1.85f, 330, 22, 145, STATUS_POISON, 0.55f, 1, 160}
        }
    },
    {
        .dex_id = 74, .name = "Geodude", .tab = TAB_KANTO,
        .type1 = TYPE_ROCK, .type2 = TYPE_GROUND,
        .max_hp = 118, .attack = 20, .defense = 24, .speed = 64,
        .radius = 16, .mass = 1.8f, .scale = 1.0f,
        .is_flying = false, .is_swimmer = false, .is_heavy = true, .faces_left = true,
        .accent = {166, 152, 92, 255},
        .moves = {
            {"Tackle",     TYPE_NORMAL, MOVE_STYLE_MELEE,      15,  34, 0.85f, 200, 15, 120, STATUS_NONE, 0.00f, 1, 0},
            {"Rock Throw", TYPE_ROCK,   MOVE_STYLE_PROJECTILE, 22, 175, 1.15f, 300, 13, 155, STATUS_NONE, 0.00f, 1, 25},
            {"Magnitude",  TYPE_GROUND, MOVE_STYLE_AOE_RING,   32, 115, 1.75f, 240, 82, 210, STATUS_NONE, 0.00f, 1, 75},
            {"Earthquake", TYPE_GROUND, MOVE_STYLE_AOE_RING,   48, 145, 2.35f, 260,110, 280, STATUS_NONE, 0.00f, 1, 160}
        }
    },
    {
        .dex_id = 68, .name = "Machamp", .tab = TAB_KANTO,
        .type1 = TYPE_FIGHTING, .type2 = TYPE_NONE,
        .max_hp = 185, .attack = 32, .defense = 20, .speed = 84,
        .radius = 21, .mass = 2.4f, .scale = 1.10f,
        .is_flying = false, .is_swimmer = false, .is_heavy = true, .faces_left = true,
        .accent = {196, 62, 52, 255},
        .moves = {
            {"Karate Chop",   TYPE_FIGHTING, MOVE_STYLE_MELEE,    24,  44, 0.72f, 260, 18, 165, STATUS_NONE, 0.00f, 1, 0},
            {"Brick Break",   TYPE_FIGHTING, MOVE_STYLE_MELEE,    32,  48, 0.95f, 280, 22, 230, STATUS_NONE, 0.00f, 1, 25},
            {"Cross Chop",    TYPE_FIGHTING, MOVE_STYLE_DASH,     40,  86, 1.35f, 390, 24, 290, STATUS_NONE, 0.00f, 1, 75},
            {"DynamicPunch",  TYPE_FIGHTING, MOVE_STYLE_AOE_RING, 54,  88, 2.00f, 260, 76, 360, STATUS_PARALYZE, 0.45f, 1, 160}
        }
    },
    {
        .dex_id = 34, .name = "Nidoking", .tab = TAB_KANTO,
        .type1 = TYPE_POISON, .type2 = TYPE_GROUND,
        .max_hp = 172, .attack = 28, .defense = 19, .speed = 88,
        .radius = 21, .mass = 2.2f, .scale = 1.10f,
        .is_flying = false, .is_swimmer = false, .is_heavy = true, .faces_left = true,
        .accent = {166, 78, 174, 255},
        .moves = {
            {"Horn Attack", TYPE_NORMAL, MOVE_STYLE_DASH,       21,  65, 0.85f, 330, 18, 160, STATUS_NONE,   0.00f, 1, 0},
            {"Sludge Bomb", TYPE_POISON, MOVE_STYLE_PROJECTILE, 30, 200, 1.30f, 320, 20, 130, STATUS_POISON, 0.45f, 1, 25},
            {"Megahorn",    TYPE_BUG,    MOVE_STYLE_DASH,       42,  82, 1.45f, 410, 22, 240, STATUS_NONE,   0.00f, 1, 75},
            {"Earthquake",  TYPE_GROUND, MOVE_STYLE_AOE_RING,   52, 145, 2.25f, 260,115, 290, STATUS_NONE,   0.00f, 1, 160}
        }
    },
    {
        .dex_id = 143, .name = "Snorlax", .tab = TAB_KANTO,
        .type1 = TYPE_NORMAL, .type2 = TYPE_NONE,
        .max_hp = 290, .attack = 28, .defense = 22, .speed = 54,
        .radius = 25, .mass = 3.8f, .scale = 1.16f,
        .is_flying = false, .is_swimmer = false, .is_heavy = true, .faces_left = false,
        .accent = {78, 118, 132, 255},
        .moves = {
            {"Headbutt",   TYPE_NORMAL, MOVE_STYLE_MELEE,    22,  46, 0.95f, 220, 22, 195, STATUS_NONE,     0.00f, 1, 0},
            {"Body Slam",  TYPE_NORMAL, MOVE_STYLE_AOE_RING, 34,  95, 1.65f, 260, 88, 290, STATUS_PARALYZE, 0.30f, 1, 25},
            {"Earthquake", TYPE_GROUND, MOVE_STYLE_AOE_RING, 42, 130, 2.10f, 260,110, 310, STATUS_NONE,     0.00f, 1, 75},
            {"Hyper Beam", TYPE_NORMAL, MOVE_STYLE_BEAM,     62, 275, 2.85f, 540, 26, 320, STATUS_NONE,     0.00f, 1, 160}
        }
    },
    {
        .dex_id = 123, .name = "Scyther", .tab = TAB_KANTO,
        .type1 = TYPE_BUG, .type2 = TYPE_FLYING,
        .max_hp = 126, .attack = 29, .defense = 16, .speed = 126,
        .radius = 18, .mass = 1.2f, .scale = 1.06f,
        .is_flying = true, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {98, 192, 74, 255},
        .moves = {
            {"Quick Attack", TYPE_NORMAL, MOVE_STYLE_DASH,  18,  78, 0.62f, 430, 16, 115, STATUS_NONE, 0.00f, 1, 0},
            {"Fury Cutter",  TYPE_BUG,    MOVE_STYLE_MELEE, 24,  44, 0.58f, 300, 18, 125, STATUS_NONE, 0.00f, 1, 25},
            {"Slash",        TYPE_NORMAL, MOVE_STYLE_DASH,  34,  88, 1.05f, 450, 22, 190, STATUS_NONE, 0.00f, 1, 75},
            {"Silver Wind",  TYPE_BUG,    MOVE_STYLE_SPREAD,38, 210, 1.65f, 390, 14, 150, STATUS_NONE, 0.00f, 5, 160}
        }
    },
    {
        .dex_id = 112, .name = "Rhydon", .tab = TAB_KANTO,
        .type1 = TYPE_GROUND, .type2 = TYPE_ROCK,
        .max_hp = 215, .attack = 31, .defense = 26, .speed = 66,
        .radius = 23, .mass = 3.2f, .scale = 1.12f,
        .is_flying = false, .is_swimmer = false, .is_heavy = true, .faces_left = true,
        .accent = {152, 144, 134, 255},
        .moves = {
            {"Horn Attack", TYPE_NORMAL, MOVE_STYLE_MELEE,    24,  44, 0.88f, 240, 20, 185, STATUS_NONE, 0.00f, 1, 0},
            {"Rock Blast",  TYPE_ROCK,   MOVE_STYLE_SPREAD,   24, 195, 1.35f, 330, 12, 145, STATUS_NONE, 0.00f, 4, 25},
            {"Earthquake",  TYPE_GROUND, MOVE_STYLE_AOE_RING, 42, 145, 2.00f, 260,112, 290, STATUS_NONE, 0.00f, 1, 75},
            {"Megahorn",    TYPE_BUG,    MOVE_STYLE_DASH,     56, 110, 2.05f, 440, 26, 330, STATUS_NONE, 0.00f, 1, 160}
        }
    },

    // ==================== TAB 3: SPECIAL ====================
    {
        .dex_id = 65, .name = "Alakazam", .tab = TAB_SPECIAL,
        .type1 = TYPE_PSYCHIC, .type2 = TYPE_NONE,
        .max_hp = 118, .attack = 32, .defense = 14, .speed = 110,
        .radius = 18, .mass = 1.1f, .scale = 1.06f,
        .is_flying = false, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {244, 88, 140, 255},
        .moves = {
            {"Confusion", TYPE_PSYCHIC, MOVE_STYLE_PROJECTILE, 20, 205, 0.90f, 350, 13, 125, STATUS_NONE, 0.00f, 1, 0},
            {"Psybeam",   TYPE_PSYCHIC, MOVE_STYLE_BEAM,       28, 245, 1.35f, 460, 14, 150, STATUS_NONE, 0.00f, 1, 25},
            {"Psychic",   TYPE_PSYCHIC, MOVE_STYLE_AOE_RING,   38, 220, 1.70f, 320, 82, 270, STATUS_NONE, 0.00f, 1, 75},
            {"FutureSight",TYPE_PSYCHIC,MOVE_STYLE_BEAM,       54, 295, 2.35f, 540, 22, 260, STATUS_NONE, 0.00f, 1, 160}
        }
    },
    {
        .dex_id = 94, .name = "Gengar", .tab = TAB_SPECIAL,
        .type1 = TYPE_GHOST, .type2 = TYPE_POISON,
        .max_hp = 128, .attack = 31, .defense = 15, .speed = 114,
        .radius = 18, .mass = 1.0f, .scale = 1.06f,
        .is_flying = true, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {124, 92, 174, 255},
        .moves = {
            {"Lick",        TYPE_GHOST,  MOVE_STYLE_MELEE,      18,  46, 0.72f, 280, 16,  90, STATUS_PARALYZE, 0.25f, 1, 0},
            {"Night Shade", TYPE_GHOST,  MOVE_STYLE_PROJECTILE, 26, 205, 1.10f, 350, 15, 115, STATUS_NONE,     0.00f, 1, 25},
            {"Shadow Ball", TYPE_GHOST,  MOVE_STYLE_PROJECTILE, 38, 235, 1.48f, 340, 22, 185, STATUS_NONE,     0.00f, 1, 75},
            {"Sludge Bomb", TYPE_POISON, MOVE_STYLE_SPREAD,     46, 225, 1.95f, 330, 18, 165, STATUS_POISON,   0.55f, 3, 160}
        }
    },
    {
        .dex_id = 131, .name = "Lapras", .tab = TAB_SPECIAL,
        .type1 = TYPE_WATER, .type2 = TYPE_ICE,
        .max_hp = 230, .attack = 24, .defense = 22, .speed = 76,
        .radius = 22, .mass = 2.6f, .scale = 1.12f,
        .is_flying = false, .is_swimmer = true, .is_heavy = true, .faces_left = true,
        .accent = {98, 198, 226, 255},
        .moves = {
            {"Water Pulse", TYPE_WATER, MOVE_STYLE_PROJECTILE, 20, 195, 1.05f, 320, 14, 130, STATUS_NONE,   0.00f, 1, 0},
            {"Ice Beam",    TYPE_ICE,   MOVE_STYLE_STREAM,     28, 225, 1.40f, 380, 15, 120, STATUS_FREEZE, 0.30f, 5, 25},
            {"Surf",        TYPE_WATER, MOVE_STYLE_AOE_RING,   36, 145, 1.85f, 260, 96, 240, STATUS_NONE,   0.00f, 1, 75},
            {"Blizzard",    TYPE_ICE,   MOVE_STYLE_AOE_RING,   50, 180, 2.45f, 280,120, 210, STATUS_FREEZE, 0.50f, 1, 160}
        }
    },
    {
        .dex_id = 130, .name = "Gyarados", .tab = TAB_SPECIAL,
        .type1 = TYPE_WATER, .type2 = TYPE_FLYING,
        .max_hp = 205, .attack = 31, .defense = 20, .speed = 92,
        .radius = 23, .mass = 2.7f, .scale = 1.15f,
        .is_flying = true, .is_swimmer = true, .is_heavy = true, .faces_left = true,
        .accent = {66, 136, 226, 255},
        .moves = {
            {"Bite",        TYPE_DARK,   MOVE_STYLE_MELEE,    24,  48, 0.85f, 250, 20, 175, STATUS_NONE, 0.00f, 1, 0},
            {"Dragon Rage", TYPE_DRAGON, MOVE_STYLE_PROJECTILE,30, 215, 1.25f, 350, 18, 170, STATUS_NONE, 0.00f, 1, 25},
            {"Hydro Pump",  TYPE_WATER,  MOVE_STYLE_STREAM,   42, 245, 1.85f, 420, 19, 265, STATUS_NONE, 0.00f, 6, 75},
            {"Hyper Beam",  TYPE_NORMAL, MOVE_STYLE_BEAM,     60, 290, 2.65f, 550, 24, 300, STATUS_NONE, 0.00f, 1, 160}
        }
    },
    {
        .dex_id = 82, .name = "Magneton", .tab = TAB_SPECIAL,
        .type1 = TYPE_ELECTRIC, .type2 = TYPE_STEEL,
        .max_hp = 136, .attack = 28, .defense = 24, .speed = 88,
        .radius = 18, .mass = 1.6f, .scale = 1.04f,
        .is_flying = true, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {152, 166, 194, 255},
        .moves = {
            {"Spark",      TYPE_ELECTRIC, MOVE_STYLE_PROJECTILE, 20, 185, 0.92f, 370, 12,  95, STATUS_PARALYZE, 0.20f, 1, 0},
            {"Tri Attack", TYPE_NORMAL,   MOVE_STYLE_SPREAD,     25, 215, 1.28f, 370, 12, 110, STATUS_BURN,     0.20f, 3, 25},
            {"Thunderbolt",TYPE_ELECTRIC, MOVE_STYLE_LIGHTNING,  34, 230, 1.50f, 450, 24, 125, STATUS_PARALYZE, 0.35f, 1, 75},
            {"Zap Cannon", TYPE_ELECTRIC, MOVE_STYLE_PROJECTILE, 52, 270, 2.25f, 290, 28, 220, STATUS_PARALYZE, 0.75f, 1, 160}
        }
    },
    {
        .dex_id = 59, .name = "Arcanine", .tab = TAB_SPECIAL,
        .type1 = TYPE_FIRE, .type2 = TYPE_NONE,
        .max_hp = 178, .attack = 29, .defense = 19, .speed = 114,
        .radius = 21, .mass = 2.0f, .scale = 1.10f,
        .is_flying = false, .is_swimmer = false, .is_heavy = true, .faces_left = true,
        .accent = {240, 114, 44, 255},
        .moves = {
            {"Bite",         TYPE_DARK,   MOVE_STYLE_MELEE,  22,  46, 0.78f, 270, 18, 145, STATUS_NONE, 0.00f, 1, 0},
            {"Flame Wheel",  TYPE_FIRE,   MOVE_STYLE_DASH,   28, 108, 1.05f, 430, 22, 195, STATUS_BURN, 0.30f, 1, 25},
            {"ExtremeSpeed", TYPE_NORMAL, MOVE_STYLE_DASH,   38, 150, 1.20f, 540, 22, 240, STATUS_NONE, 0.00f, 1, 75},
            {"Fire Blast",   TYPE_FIRE,   MOVE_STYLE_PROJECTILE,54,265,2.20f, 320, 30, 240, STATUS_BURN, 0.60f, 1, 160}
        }
    },
    {
        .dex_id = 149, .name = "Dragonite", .tab = TAB_SPECIAL,
        .type1 = TYPE_DRAGON, .type2 = TYPE_FLYING,
        .max_hp = 225, .attack = 34, .defense = 23, .speed = 102,
        .radius = 23, .mass = 2.8f, .scale = 1.14f,
        .is_flying = true, .is_swimmer = false, .is_heavy = true, .faces_left = true,
        .accent = {232, 158, 64, 255},
        .moves = {
            {"Wing Attack", TYPE_FLYING, MOVE_STYLE_DASH,    24,  78, 0.85f, 370, 20, 175, STATUS_NONE, 0.00f, 1, 0},
            {"Dragon Claw", TYPE_DRAGON, MOVE_STYLE_MELEE,   34,  52, 0.90f, 280, 22, 210, STATUS_NONE, 0.00f, 1, 25},
            {"Outrage",     TYPE_DRAGON, MOVE_STYLE_AOE_RING,46, 125, 1.75f, 290, 96, 260, STATUS_NONE, 0.00f, 1, 75},
            {"Hyper Beam",  TYPE_NORMAL, MOVE_STYLE_BEAM,    64, 295, 2.55f, 550, 26, 320, STATUS_NONE, 0.00f, 1, 160}
        }
    },
    {
        .dex_id = 142, .name = "Aerodactyl", .tab = TAB_SPECIAL,
        .type1 = TYPE_ROCK, .type2 = TYPE_FLYING,
        .max_hp = 152, .attack = 28, .defense = 17, .speed = 132,
        .radius = 20, .mass = 1.6f, .scale = 1.10f,
        .is_flying = true, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {150, 134, 174, 255},
        .moves = {
            {"Bite",         TYPE_DARK,   MOVE_STYLE_MELEE,    22,  46, 0.72f, 290, 18, 145, STATUS_NONE, 0.00f, 1, 0},
            {"Crunch",       TYPE_DARK,   MOVE_STYLE_DASH,     30,  96, 1.02f, 440, 20, 195, STATUS_NONE, 0.00f, 1, 25},
            {"Rock Slide",   TYPE_ROCK,   MOVE_STYLE_SPREAD,   34, 215, 1.45f, 340, 15, 185, STATUS_NONE, 0.00f, 4, 75},
            {"Hyper Beam",   TYPE_NORMAL, MOVE_STYLE_BEAM,     56, 280, 2.45f, 540, 22, 270, STATUS_NONE, 0.00f, 1, 160}
        }
    },

    // ==================== TAB 4: LEGEND ====================
    {
        .dex_id = 144, .name = "Articuno", .tab = TAB_LEGEND,
        .type1 = TYPE_ICE, .type2 = TYPE_FLYING,
        .max_hp = 235, .attack = 30, .defense = 25, .speed = 104,
        .radius = 23, .mass = 2.4f, .scale = 1.16f,
        .is_flying = true, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {104, 196, 238, 255},
        .moves = {
            {"Gust",      TYPE_FLYING, MOVE_STYLE_PROJECTILE, 22, 210, 0.92f, 370, 16, 165, STATUS_NONE,   0.00f, 1, 0},
            {"Ice Beam",  TYPE_ICE,    MOVE_STYLE_STREAM,     34, 250, 1.35f, 410, 16, 140, STATUS_FREEZE, 0.38f, 6, 25},
            {"Blizzard",  TYPE_ICE,    MOVE_STYLE_AOE_RING,   48, 190, 2.05f, 300,130, 220, STATUS_FREEZE, 0.55f, 1, 75},
            {"Sheer Cold",TYPE_ICE,    MOVE_STYLE_BEAM,       68, 290, 2.75f, 520, 24, 240, STATUS_FREEZE, 0.85f, 1, 160}
        }
    },
    {
        .dex_id = 145, .name = "Zapdos", .tab = TAB_LEGEND,
        .type1 = TYPE_ELECTRIC, .type2 = TYPE_FLYING,
        .max_hp = 230, .attack = 34, .defense = 22, .speed = 114,
        .radius = 23, .mass = 2.3f, .scale = 1.16f,
        .is_flying = true, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {248, 202, 28, 255},
        .moves = {
            {"Drill Peck",  TYPE_FLYING,   MOVE_STYLE_DASH,      26, 105, 0.88f, 440, 20, 185, STATUS_NONE,     0.00f, 1, 0},
            {"Thunderbolt", TYPE_ELECTRIC, MOVE_STYLE_LIGHTNING, 36, 255, 1.30f, 480, 28, 140, STATUS_PARALYZE, 0.35f, 1, 25},
            {"Thunder",     TYPE_ELECTRIC, MOVE_STYLE_LIGHTNING, 52, 280, 1.95f, 520, 48, 210, STATUS_PARALYZE, 0.55f, 1, 75},
            {"Zap Storm",   TYPE_ELECTRIC, MOVE_STYLE_AOE_RING,  64, 210, 2.55f, 340,135, 250, STATUS_PARALYZE, 0.65f, 1, 160}
        }
    },
    {
        .dex_id = 146, .name = "Moltres", .tab = TAB_LEGEND,
        .type1 = TYPE_FIRE, .type2 = TYPE_FLYING,
        .max_hp = 232, .attack = 34, .defense = 22, .speed = 108,
        .radius = 23, .mass = 2.3f, .scale = 1.16f,
        .is_flying = true, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {246, 118, 36, 255},
        .moves = {
            {"Wing Attack",  TYPE_FLYING, MOVE_STYLE_DASH,       26, 100, 0.88f, 420, 20, 175, STATUS_NONE, 0.00f, 1, 0},
            {"Flamethrower", TYPE_FIRE,   MOVE_STYLE_STREAM,     36, 245, 1.30f, 390, 18, 145, STATUS_BURN, 0.40f, 7, 25},
            {"Fire Blast",   TYPE_FIRE,   MOVE_STYLE_PROJECTILE, 52, 275, 1.90f, 340, 32, 240, STATUS_BURN, 0.60f, 1, 75},
            {"Sky Inferno",  TYPE_FIRE,   MOVE_STYLE_AOE_RING,   66, 185, 2.55f, 300,135, 280, STATUS_BURN, 0.75f, 1, 160}
        }
    },
    {
        .dex_id = 150, .name = "Mewtwo", .tab = TAB_LEGEND,
        .type1 = TYPE_PSYCHIC, .type2 = TYPE_NONE,
        .max_hp = 285, .attack = 40, .defense = 24, .speed = 122,
        .radius = 23, .mass = 2.6f, .scale = 1.18f,
        .is_flying = true, .is_swimmer = false, .is_heavy = true, .faces_left = false,
        .accent = {196, 118, 224, 255},
        .moves = {
            {"Swift",       TYPE_NORMAL,  MOVE_STYLE_SPREAD,     24, 230, 0.95f, 410, 12, 110, STATUS_NONE, 0.00f, 4, 0},
            {"Shadow Ball", TYPE_GHOST,   MOVE_STYLE_PROJECTILE, 40, 265, 1.32f, 370, 24, 210, STATUS_NONE, 0.00f, 1, 25},
            {"Psychic",     TYPE_PSYCHIC, MOVE_STYLE_AOE_RING,   52, 240, 1.75f, 340,115, 340, STATUS_NONE, 0.00f, 1, 75},
            {"Psystrike",   TYPE_PSYCHIC, MOVE_STYLE_BEAM,       72, 320, 2.35f, 580, 28, 360, STATUS_NONE, 0.00f, 1, 160}
        }
    },
    {
        .dex_id = 151, .name = "Mew", .tab = TAB_LEGEND,
        .type1 = TYPE_PSYCHIC, .type2 = TYPE_NONE,
        .max_hp = 215, .attack = 30, .defense = 22, .speed = 124,
        .radius = 17, .mass = 1.4f, .scale = 1.06f,
        .is_flying = true, .is_swimmer = false, .is_heavy = false, .faces_left = true,
        .accent = {246, 152, 186, 255},
        .moves = {
            {"Pound",     TYPE_NORMAL,  MOVE_STYLE_DASH,      20,  78, 0.78f, 420, 16, 130, STATUS_NONE, 0.00f, 1, 0},
            {"Metronome", TYPE_NORMAL,  MOVE_STYLE_METRONOME, 36, 240, 1.30f, 400, 24, 190, STATUS_NONE, 0.00f, 1, 25},
            {"Psychic",   TYPE_PSYCHIC, MOVE_STYLE_AOE_RING,  44, 215, 1.70f, 320, 96, 270, STATUS_NONE, 0.00f, 1, 75},
            {"Metronome", TYPE_PSYCHIC, MOVE_STYLE_METRONOME, 60, 270, 1.85f, 460, 30, 250, STATUS_NONE, 0.00f, 1, 160}
        }
    },
    {
        .dex_id = 95, .name = "Onix", .tab = TAB_LEGEND,
        .type1 = TYPE_ROCK, .type2 = TYPE_GROUND,
        .max_hp = 240, .attack = 25, .defense = 32, .speed = 74,
        .radius = 25, .mass = 3.8f, .scale = 1.18f,
        .is_flying = false, .is_swimmer = false, .is_heavy = true, .faces_left = true,
        .accent = {144, 140, 134, 255},
        .moves = {
            {"Iron Tail",  TYPE_STEEL,  MOVE_STYLE_MELEE,    24,  56, 0.92f, 250, 24, 220, STATUS_NONE, 0.00f, 1, 0},
            {"Rock Throw", TYPE_ROCK,   MOVE_STYLE_PROJECTILE,28, 210, 1.25f, 320, 18, 195, STATUS_NONE, 0.00f, 1, 25},
            {"Rock Slide", TYPE_ROCK,   MOVE_STYLE_SPREAD,   36, 225, 1.65f, 330, 18, 210, STATUS_NONE, 0.00f, 5, 75},
            {"Earthquake", TYPE_GROUND, MOVE_STYLE_AOE_RING, 52, 160, 2.25f, 260,128, 330, STATUS_NONE, 0.00f, 1, 160}
        }
    },
    {
        .dex_id = 132, .name = "Ditto", .tab = TAB_LEGEND,
        .type1 = TYPE_NORMAL, .type2 = TYPE_NONE,
        .max_hp = 115, .attack = 16, .defense = 14, .speed = 86,
        .radius = 15, .mass = 1.0f, .scale = 1.0f,
        .is_flying = false, .is_swimmer = false, .is_heavy = false, .faces_left = false,
        .accent = {224, 132, 198, 255},
        .moves = {
            {"Transform", TYPE_NORMAL, MOVE_STYLE_TRANSFORM, 0,  220, 0.80f, 300, 18,  80, STATUS_NONE, 0.00f, 1, 0},
            {"Transform", TYPE_NORMAL, MOVE_STYLE_TRANSFORM, 0,  240, 0.80f, 300, 18,  80, STATUS_NONE, 0.00f, 1, 25},
            {"Transform", TYPE_NORMAL, MOVE_STYLE_TRANSFORM, 0,  260, 0.80f, 300, 18,  80, STATUS_NONE, 0.00f, 1, 75},
            {"Transform", TYPE_NORMAL, MOVE_STYLE_TRANSFORM, 0,  280, 0.80f, 300, 18,  80, STATUS_NONE, 0.00f, 1, 160}
        }
    },
    {
        .dex_id = 101, .name = "Electrode", .tab = TAB_LEGEND,
        .type1 = TYPE_ELECTRIC, .type2 = TYPE_NONE,
        .max_hp = 96, .attack = 24, .defense = 14, .speed = 144,
        .radius = 17, .mass = 1.1f, .scale = 1.0f,
        .is_flying = false, .is_swimmer = false, .is_heavy = false, .faces_left = false,
        .accent = {232, 74, 58, 255},
        .moves = {
            {"Spark",        TYPE_ELECTRIC, MOVE_STYLE_DASH,      18,  65, 0.72f, 430, 16, 120, STATUS_PARALYZE, 0.20f, 1, 0},
            {"Selfdestruct", TYPE_NORMAL,   MOVE_STYLE_EXPLOSION, 76,  52, 1.50f, 300,108, 380, STATUS_NONE,     0.00f, 1, 25},
            {"Explosion",    TYPE_NORMAL,   MOVE_STYLE_EXPLOSION,105,  58, 1.50f, 320,132, 460, STATUS_NONE,     0.00f, 1, 75},
            {"Explosion",    TYPE_NORMAL,   MOVE_STYLE_EXPLOSION,135,  64, 1.50f, 340,152, 520, STATUS_NONE,     0.00f, 1, 160}
        }
    }
};

void species_load_sprites(const char *sprite_dir) {
    char path[256];
    for (int i = 0; i < MAX_SPECIES; i++) {
        snprintf(path, sizeof(path), "%s/%d.png", sprite_dir, SPECIES[i].dex_id);
        Image img = LoadImage(path);
        if (img.data == NULL) {
            TraceLog(LOG_WARNING, "Failed to load FireRed sprite: %s", path);
            SPECIES_SPRITES[i].loaded = false;
            continue;
        }
        ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);

        // Compute tight alpha bounding box so every Pokemon stands accurately on its shadow
        int min_x = img.width, min_y = img.height, max_x = 0, max_y = 0;
        Color *pixels = (Color *)img.data;
        for (int y = 0; y < img.height; y++) {
            for (int x = 0; x < img.width; x++) {
                if (pixels[y * img.width + x].a > 16) {
                    if (x < min_x) min_x = x;
                    if (y < min_y) min_y = y;
                    if (x > max_x) max_x = x;
                    if (y > max_y) max_y = y;
                }
            }
        }
        if (max_x < min_x) {
            min_x = 0; min_y = 0; max_x = img.width - 1; max_y = img.height - 1;
        }

        SPECIES_SPRITES[i].trim_x = min_x;
        SPECIES_SPRITES[i].trim_y = min_y;
        SPECIES_SPRITES[i].trim_w = max_x - min_x + 1;
        SPECIES_SPRITES[i].trim_h = max_y - min_y + 1;
        SPECIES_SPRITES[i].foot_y = max_y + 1;

        Texture2D tex = LoadTextureFromImage(img);
        SetTextureFilter(tex, TEXTURE_FILTER_POINT); // Razor-sharp authentic GBA pixels!
        UnloadImage(img);

        SPECIES_SPRITES[i].tex = tex;
        SPECIES_SPRITES[i].loaded = true;
    }
}

void species_unload_sprites(void) {
    for (int i = 0; i < MAX_SPECIES; i++) {
        if (SPECIES_SPRITES[i].loaded) {
            UnloadTexture(SPECIES_SPRITES[i].tex);
            SPECIES_SPRITES[i].loaded = false;
        }
    }
}

int species_count_in_tab(PaletteTab tab) {
    int c = 0;
    for (int i = 0; i < MAX_SPECIES; i++) {
        if (SPECIES[i].tab == tab) c++;
    }
    return c;
}

int species_index_in_tab(PaletteTab tab, int slot) {
    int c = 0;
    for (int i = 0; i < MAX_SPECIES; i++) {
        if (SPECIES[i].tab == tab) {
            if (c == slot) return i;
            c++;
        }
    }
    return -1;
}

const char *palette_tab_name(PaletteTab tab) {
    switch (tab) {
        case TAB_STARTERS: return "Starters";
        case TAB_KANTO:    return "Kanto";
        case TAB_SPECIAL:  return "Special";
        case TAB_LEGEND:   return "Legend";
        case TAB_TERRAIN:  return "Terrain";
        default:           return "";
    }
}
