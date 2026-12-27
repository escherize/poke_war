#ifndef POKE_SPECIES_H
#define POKE_SPECIES_H

#include "types.h"
#include "raylib.h"
#include <stdbool.h>

#define MAX_SPECIES 32
#define MOVES_PER_SPECIES 4

typedef enum {
    TAB_STARTERS = 0,
    TAB_KANTO,
    TAB_SPECIAL,
    TAB_LEGEND,
    TAB_TERRAIN,
    TAB_COUNT
} PaletteTab;

typedef struct {
    int dex_id;
    const char *name;
    PaletteTab tab;
    PokeType type1;
    PokeType type2;

    // Combat stats (derived from FireRed base stats, tuned for real-time battles)
    float max_hp;
    float attack;
    float defense;
    float speed;       // Movement speed px/sec
    float radius;      // Collision / separation radius px
    float mass;        // Resistance to knockback
    float scale;       // Display scale factor for 64x64 FireRed sprite
    bool is_flying;    // Glides over water/lava/walls/trees
    bool is_swimmer;   // Fast & boosted in water
    bool is_heavy;     // Can shatter boulders & topple trees
    bool faces_left;   // Native sprite orientation
    Color accent;      // Cursor ring / UI highlight tint

    MoveDef moves[MOVES_PER_SPECIES];
} SpeciesDef;

typedef struct {
    Texture2D tex;
    int trim_x, trim_y, trim_w, trim_h;
    int foot_y; // Bottom-most opaque pixel row in 64x64 sprite
    bool loaded;
} SpeciesSprite;

extern const SpeciesDef SPECIES[MAX_SPECIES];
extern SpeciesSprite SPECIES_SPRITES[MAX_SPECIES];

void species_load_sprites(const char *sprite_dir);
void species_unload_sprites(void);
int species_count_in_tab(PaletteTab tab);
int species_index_in_tab(PaletteTab tab, int slot);
const char *palette_tab_name(PaletteTab tab);

#endif
