#ifndef POKE_TERRAIN_H
#define POKE_TERRAIN_H

#include "raylib.h"
#include <stdbool.h>

// Expanded Kanto Battlefield (3072x1920) for massive Heckswarm-scale battles & Tactical Zoom!
#define WORLD_W 3072
#define WORLD_H 1920

// Continuous 3px-GBA pixel-art surface field covering the entire 3072x1920 arena
#define SURF_PX_SCALE 3
#define SURF_W 1024
#define SURF_H 640
#define BURN_CELL 32
#define MAX_BURN_W 96
#define MAX_BURN_H 60
#define MAX_PROPS 1024
#define MAX_GRASS_TUFTS 3600

typedef enum {
    TERRAIN_TOOL_WALL = 0,
    TERRAIN_TOOL_WATER,
    TERRAIN_TOOL_ICE,
    TERRAIN_TOOL_LAVA,
    TERRAIN_TOOL_GRASS,
    TERRAIN_TOOL_BERRY,
    TERRAIN_TOOL_TRAP,
    TERRAIN_TOOL_TREE,
    TERRAIN_TOOL_COUNT
} TerrainTool;

typedef enum {
    SURF_NONE = 0,
    SURF_WATER,
    SURF_ICE,
    SURF_LAVA,
    SURF_GRASS,
    SURF_CHARRED
} SurfaceType;

typedef enum {
    PROP_NONE = 0,
    PROP_WALL,
    PROP_BERRY,
    PROP_TRAP,
    PROP_TREE
} PropType;

typedef struct {
    bool active;
    float x, y;
    int variant;    // 0..2 blade style
    float phase;
    float scale;
} GrassTuft;

typedef struct {
    bool active;
    PropType type;
    float x, y;         // Base/foot world position
    float radius;
    float hp, max_hp;
    int variant;        // 0..2 visual variety
    float scale;        // Subtle organic size variation
    float sway_phase;
    float hit_flash;
    float burn_timer;   // Burning trees!
    float regrow_timer; // For eaten berry bushes (0 = berries ready)
    bool berries_ready;
    bool armed;         // For traps
    float arm_timer;
    float shake;
    bool charred;       // Burnt leafless tree skeleton (classic Battle Draw detail!)
} TerrainProp;

typedef struct {
    int view_w, view_h;
    int surf_w, surf_h;
    int grid_w, grid_h; // Coarse grid for wildfire tracking

    unsigned char surface[SURF_H][SURF_W];
    float burn[MAX_BURN_H][MAX_BURN_W];
    float steam[MAX_BURN_H][MAX_BURN_W];

    // Continuous organic baked pixel-art surface textures (3 animated frames!)
    Color *surf_pixels[3];
    Texture2D surf_tex[3];
    bool surf_dirty;
    int dirty_x0, dirty_y0, dirty_x1, dirty_y1;

    // Organic scattered non-gridded Viridian Tall Grass tufts
    GrassTuft tufts[MAX_GRASS_TUFTS];
    int tuft_count;

    // Y-sorted World Props
    TerrainProp props[MAX_PROPS];
    int prop_count;

    // Handcrafted FireRed pixel-art prop & icon textures
    Texture2D grass_tuft_tex[3];
    Texture2D tree_tex[3];         // Broad Viridian Oak, Tall Kanto Pine, Twin-Crown Oak
    Texture2D tree_burnt_tex;
    Texture2D rock_tex[3];         // Angular chiseled Kanto Rock Tunnel boulders
    Texture2D berry_full_tex[2];   // 0=Oran (vivid cobalt), 1=Sitrus (vivid gold)
    Texture2D berry_empty_tex;
    Texture2D trap_tex;
    Texture2D tool_icons[TERRAIN_TOOL_COUNT];
    bool textures_ready;
} TerrainWorld;

void terrain_init(TerrainWorld *tw, int view_w, int view_h);
void terrain_resize(TerrainWorld *tw, int view_w, int view_h);
void terrain_clear(TerrainWorld *tw);
void terrain_unload(TerrainWorld *tw);

void terrain_paint(TerrainWorld *tw, TerrainTool tool, float wx, float wy, float brush_radius);
void terrain_erase(TerrainWorld *tw, float wx, float wy, float brush_radius);
SurfaceType terrain_surface_at(const TerrainWorld *tw, float wx, float wy);
void terrain_ignite_area(TerrainWorld *tw, float wx, float wy, float radius);
void terrain_freeze_area(TerrainWorld *tw, float wx, float wy, float radius);
void terrain_cool_lava_area(TerrainWorld *tw, float wx, float wy, float radius);

void terrain_update(TerrainWorld *tw, float dt);
void terrain_draw_surfaces(TerrainWorld *tw, float time);
void terrain_draw_prop(const TerrainWorld *tw, const TerrainProp *p, float time);

const char *terrain_tool_name(TerrainTool t);
const char *terrain_tool_desc(TerrainTool t);
Color terrain_tool_accent(TerrainTool t);

#endif
