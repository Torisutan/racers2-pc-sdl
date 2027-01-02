#ifndef LR2_MATERIALRULES_H
#define LR2_MATERIALRULES_H

// What the modern renderers know of a surface beyond the material of the game. That says how its colour and shine are, but not what it is made of;
// the names of the textures often do. Port only.
#include "SystemVector.h"
#include <string>
#include <vector>

struct sSurface {
    float roughness;            // 0 a mirror to 1 chalk, -1 = follows from the shine of the old material
    float metal;                // 0 to 1
    float glow;                 // so many times its colour shines by itself, whatever light it gets
    float clear;                // 0 to 1: so much light goes in and comes out elsewhere, as in ice and snow
    float bump;                 // 0 to 1: so high is what is bright in its texture
    float mist;                 // more than 0 = tiny things in the air, like smoke, that light falls on. Only for particles
    float wet;                  // more than 0 = models of it, like roads, get wet in the rain as the ground does
    bool  isShadow;             // it is the picture of a shadow, which real ones replace
    int   shape;                // eSurfaceShape, only for the modern renderer
    float columns, rows, start; // SHAPE_BRICK: so many bricks side by side (0 = without upright gaps) and above each other in the texture, and where the first
                                // begins, as a part of a brick. In every second row it is 1 - that
    int   liquid;               // eLiquid: what flows where the game has a surface of water. LIQUID_NONE = not said, so it is water, or lava if it glows
    float sight, foam;          // of a liquid: through so much of it two thirds of what is below are gone, and 0 to 1, how much foam it has at its shore
    float shallow[3], deep[3];  // its colour there, red, green and blue from 0 to 1 as on the screen
    int   ground;               // eGround: what wheels leave in it
    float relief;               // as `bump`, but only for the modern renderer with "Surface depth"
};
enum eLiquid { LIQUID_NONE, LIQUID_WATER, LIQUID_LAVA, LIQUID_SLIME, LIQUID_PORTAL };         // PORTAL: the pictures of tracks that one drives into, which ripple like water
enum eGround { GROUND_HARD, GROUND_SNOW, GROUND_SAND, GROUND_MUD, GROUND_GRASS, GROUND_GRAVEL, GROUND_DUST, GROUND_CRYSTAL };      // the number in cMaterialRules::GetRuts. HARD: nothing but rubber, as on roads and rock
// How each of them gives way to wheels, for traces.glsl, without gaps.
struct sRut {
    float deep;                 // in units
    float bank;                 // what is pushed up beside it, as a part of that
    float tread;                // how much of the tyre's pattern stays
    float soft;                 // how wide the step down is. Sand slides in, dust keeps an edge
    float ragged;               // how far the edge wanders
    float lumps;                // what lies around in it, as a part of `deep`
    float often;                // so many of those for each unit
    float bare;                 // how much of `under` shows in patches
    float paleBank, wet, glow;
    float tint[3], under[3];
};
enum eSurfaceShape { SHAPE_NONE, SHAPE_BRICK, SHAPE_STUD, SHAPE_FLAT };       // FLAT: what is bright in the picture is only print, whatever `bump` says
// What nothing is known of
const sSurface PLAIN_SURFACE = { -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, SHAPE_NONE, 0.0f, 0.0f, 0.0f, LIQUID_NONE, 4.0f, 1.0f, { 0.2f, 0.85f, 0.8f }, { 0.0f, 0.42f, 0.8f }, 0, 0.0f };
const float IS_ICE = 0.9f;      // `clear` of ice is more than that, of snow less

// Lines like
//     *TYRE*   roughness 0.9
//     *LAVA*   roughness 1  glow 2
//     *WALL*   shape brick 2 4 0.25         (columns, rows, start; the others are "stud", "flat" and "none")
//     *LAKE*   liquid water                 (or "lava", "slime", "portal", "none")
//     *LAKE*   shallow 0.2 0.8 0.7  deep 0 0.3 0.7  sight 4  foam 1
//     *MUD*    ground mud                   (or "snow", "sand", "grass", "gravel", "hard")
// The first word is compared with the name of a texture without its folder: * stands for anything, ? for one character, big and small letters are the
// same, and a name with spaces is written in quotation marks. A first word with a \ in it is compared with the folder as well. Each line counts for what it names; a later one wins. # begins a remark.
struct cMaterialRules {
    static const cSystemVector<sRut> &GetRuts();        // one for each eGround
    void     AddText(const char *text);
    void     AddBuiltIn();                      // those of this renderer
    void     AddOwn();                          // those of the program, then those of the player: materials.ini beside settings.ini
    sSurface Find(const char *texture) const;   // with its folder
    bool     IsEmpty() const { return m_rules.empty(); }

private:
    enum { ROUGHNESS, METAL, GLOW, CLEAR, BUMP, MIST, WET, SIGHT, FOAM, RELIEF, NUM_VALUES };
    struct sRule {
        std::string pattern;
        float       values[NUM_VALUES];
        bool        given[NUM_VALUES];
        int         shape;              // -1 = not given
        float       bricks[3];
        int         liquid, ground;     // -1 = not given
        float       colours[2][3];      // shallow, deep
        bool        hasColour[2];
    };
    void AddLine(const std::string &line);

    std::vector<sRule> m_rules;
};

// The roughness that looks like the shine of the original: `power` of the material, 0 = it does not shine.
float GetRoughness(float power);

#endif // LR2_MATERIALRULES_H
