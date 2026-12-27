#include "types.h"

static const char *TYPE_NAMES[TYPE_COUNT] = {
    "Normal", "Fire", "Water", "Electric", "Grass", "Ice",
    "Fighting", "Poison", "Ground", "Flying", "Psychic", "Bug",
    "Rock", "Ghost", "Dragon", "Dark", "Steel"
};

static const char *TYPE_SHORTS[TYPE_COUNT] = {
    "NOR", "FIR", "WAT", "ELC", "GRS", "ICE",
    "FGT", "PSN", "GRD", "FLY", "PSY", "BUG",
    "RCK", "GHO", "DRG", "DRK", "STL"
};

// Authentic Pokemon FireRed / GBA vibrant type badge colors
static const Color TYPE_COLORS[TYPE_COUNT] = {
    {168, 168, 120, 255}, // Normal
    {240, 120,  48, 255}, // Fire
    { 72, 144, 240, 255}, // Water
    {248, 200,  32, 255}, // Electric
    { 96, 192,  72, 255}, // Grass
    {120, 212, 216, 255}, // Ice
    {196,  52,  44, 255}, // Fighting
    {164,  68, 164, 255}, // Poison
    {216, 176,  88, 255}, // Ground
    {148, 144, 240, 255}, // Flying
    {244,  84, 136, 255}, // Psychic
    {164, 184,  32, 255}, // Bug
    {184, 156,  64, 255}, // Rock
    {112,  88, 156, 255}, // Ghost
    {112,  64, 244, 255}, // Dragon
    {112,  88,  72, 255}, // Dark
    {168, 168, 196, 255}  // Steel
};

// Generation III (Pokemon FireRed / LeafGreen) exact 17x17 Type Effectiveness Chart
// Row = Attacking Type, Col = Defending Type
// Values encoded as: 0 = 0x, 1 = 0.5x, 2 = 1x, 4 = 2x
static const unsigned char GEN3_CHART[TYPE_COUNT][TYPE_COUNT] = {
    //        NOR FIR WAT ELC GRS ICE FGT PSN GRD FLY PSY BUG RCK GHO DRG DRK STL
    /*NOR*/ {  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  1,  0,  2,  2,  1 },
    /*FIR*/ {  2,  1,  1,  2,  4,  4,  2,  2,  2,  2,  2,  4,  1,  2,  1,  2,  4 },
    /*WAT*/ {  2,  4,  1,  2,  1,  2,  2,  2,  4,  2,  2,  2,  4,  2,  1,  2,  2 },
    /*ELC*/ {  2,  2,  4,  1,  1,  2,  2,  2,  0,  4,  2,  2,  2,  2,  1,  2,  2 },
    /*GRS*/ {  2,  1,  4,  2,  1,  2,  2,  1,  4,  1,  2,  1,  4,  2,  1,  2,  1 },
    /*ICE*/ {  2,  1,  1,  2,  4,  1,  2,  2,  4,  4,  2,  2,  2,  2,  4,  2,  1 },
    /*FGT*/ {  4,  2,  2,  2,  2,  4,  2,  1,  2,  1,  1,  1,  4,  0,  2,  4,  4 },
    /*PSN*/ {  2,  2,  2,  2,  4,  2,  2,  1,  1,  2,  2,  2,  1,  1,  2,  2,  0 },
    /*GRD*/ {  2,  4,  2,  4,  1,  2,  2,  4,  2,  0,  2,  1,  4,  2,  2,  2,  4 },
    /*FLY*/ {  2,  2,  2,  1,  4,  2,  4,  2,  2,  2,  2,  4,  1,  2,  2,  2,  1 },
    /*PSY*/ {  2,  2,  2,  2,  2,  2,  4,  4,  2,  2,  1,  2,  2,  2,  2,  0,  1 },
    /*BUG*/ {  2,  1,  2,  2,  4,  2,  1,  1,  2,  1,  4,  2,  2,  1,  2,  4,  1 },
    /*RCK*/ {  2,  4,  2,  2,  2,  4,  1,  2,  1,  4,  2,  4,  2,  2,  2,  2,  1 },
    /*GHO*/ {  0,  2,  2,  2,  2,  2,  2,  2,  2,  2,  4,  2,  2,  4,  2,  1,  1 },
    /*DRG*/ {  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  4,  2,  1 },
    /*DRK*/ {  2,  2,  2,  2,  2,  2,  1,  2,  2,  2,  4,  2,  2,  4,  2,  1,  1 },
    /*STL*/ {  2,  1,  1,  1,  2,  4,  2,  2,  2,  2,  2,  2,  4,  2,  2,  2,  1 }
};

const char *poke_type_name(PokeType t) {
    if (t < 0 || t >= TYPE_COUNT) return "None";
    return TYPE_NAMES[t];
}

const char *poke_type_short(PokeType t) {
    if (t < 0 || t >= TYPE_COUNT) return "---";
    return TYPE_SHORTS[t];
}

Color poke_type_color(PokeType t) {
    if (t < 0 || t >= TYPE_COUNT) return (Color){140, 140, 140, 255};
    return TYPE_COLORS[t];
}

Color poke_type_dark_color(PokeType t) {
    Color c = poke_type_color(t);
    return (Color){
        (unsigned char)(c.r * 0.68f),
        (unsigned char)(c.g * 0.68f),
        (unsigned char)(c.b * 0.68f),
        255
    };
}

float poke_type_single_multiplier(PokeType move_type, PokeType def_type) {
    if (move_type < 0 || move_type >= TYPE_COUNT) return 1.0f;
    if (def_type < 0 || def_type >= TYPE_COUNT) return 1.0f;
    unsigned char v = GEN3_CHART[move_type][def_type];
    if (v == 0) return 0.0f;
    if (v == 1) return 0.5f;
    if (v == 4) return 2.0f;
    return 1.0f;
}

float poke_type_multiplier(PokeType move_type, PokeType def1, PokeType def2) {
    float m = poke_type_single_multiplier(move_type, def1);
    if (def2 != TYPE_NONE && def2 != def1) {
        m *= poke_type_single_multiplier(move_type, def2);
    }
    return m;
}
