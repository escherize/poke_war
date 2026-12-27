#ifndef POKE_UI_H
#define POKE_UI_H

#include "sim.h"
#include "raylib.h"
#include <stdbool.h>

typedef struct {
    Font font_ui;
    Font font_bold;
    Font font_title;
    bool fonts_loaded;

    PaletteTab active_tab;
    int selected_species;       // Index into SPECIES[]
    TerrainTool selected_terrain;
    bool eraser_mode;
    bool ui_hidden;
    bool show_type_chart;

    float brush_radius;
    float team_toggle_anim;     // 0..1 smooth switch slide

    // Hover state for tooltips
    int hovered_tab;
    int hovered_slot;
    int hovered_btn;            // 0=eraser, 1=clear, 2=play, 3=sound, 4=typechart

    // Whether mouse is currently over any UI widget (blocks canvas painting)
    bool mouse_over_ui;
    bool hide_cursor;
} UiState;

void ui_init(UiState *ui, const char *font_dir);
void ui_unload(UiState *ui);
Vector2 ui_get_mouse(void);
void ui_update_and_handle(UiState *ui, BattleSim *sim);
void ui_draw(const UiState *ui, const BattleSim *sim);

#endif
