// MaterialRules.cpp -- see MaterialRules.h. Port only.
#include "MaterialRules.h"
#include "GameControl.h"
#include "PlatformFile.h"
#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

// Whatever shines in the game is smooth plastic already, and what does not is stone, snow or leaves. These are the exceptions.
static const char s_ownRules[] = R"(
*WHEEL*           roughness 0.7
*TYRE*            roughness 0.9
*TREAD*           roughness 0.9
*TRACKS*          roughness 0.8
SKIDMARK*         roughness 0.35              # rubber on the road
*TENT?_PACKED*    roughness 0.9
TENT_PACKED*      roughness 0.9
*SAIL*            roughness 0.8
*CUSHION*         roughness 0.8
*SEATS*           roughness 0.6
*CHROME*          roughness 0.15  metal 1
*TINROOF*         roughness 0.4   metal 0.7
*METAL_PACKED*    roughness 0.4   metal 0.5
*LAVA*            roughness 1     glow 1
*SCRUB_LAVA*      roughness 1     glow 0      # rock with cracks. The light in them is a layer of its own that lies over it:
*SCRUB_LAVA8*     glow 1
*VOLCANO_TOP8*    glow 1
*LASERF*          roughness 1     glow 1
*LIGHTY*          glow 1
*GLOW*            glow 1
*FLAME*           roughness 1     glow 1
*SCREEN*          roughness 0.15  glow 0.3
*HINGESCREEN*     glow 0                      # of a car
ICE.TGA           roughness 0.15  clear 1
ICEY*             roughness 0.3   clear 1
ICETOP*           clear 0.5
*\ARCTIC\*\TEXTURE5.TGA  roughness 0.18  clear 1       # the ground: ice, and two kinds of snow
*\ARCTIC\*\TEXTURE1.TGA  clear 0.4
*\ARCTIC\*\TEXTURE8.TGA  clear 0.4
TEXTURE?.TGA      bump 0.5                    # the ground of all worlds
TEXTURE10.TGA     bump 0.5
*\ARCTIC\*\TEXTURE5.TGA  bump 0
*ROCK*            bump 0.7
*ROCKET*          bump 0
*STONE*           bump 0.7
*CLIFF*           bump 0.7
*VOLC_CAVE*       bump 0.7
*TEMPLE*          bump 0.6
*SCRUB*           bump 0.5
*ICEYWALL*        bump 0.4
IGLOO*            bump 0.5                    # one has a normal map of its own
SMOKE*            mist 1                      # particles that are no light themselves, as flares and sparks are
WATER_DROPLET*    mist 1
SNOWFLAKE*        mist 1
GEYSER*           mist 1
"RAIN SCALE*"     mist 1
ROAD*             wet 1                       # in the rain, as all ground is
BRICKTILE_*       shape brick 1 2 0.75        # the gaps are where the picture has its lines
BRICKTILE_1_*     shape brick 0 1 0
BRICKTILE_1EDG*   shape brick 1 1 0
BRICKTILE_BIG_*   shape brick 2 4 0.75
BRICKTILE_TREES*  shape none
BRICKTILE_BLACK_* shape none
PIN_*             shape stud
*PIN.TGA          shape stud
LOOPIN.TGA        shape none
PIN_HOLE*         shape none
PIN_CROSS*        shape none
PIN_TRANSP*       shape none
TRANS*            shape none
FRONT_PIN*        shape none
*TEMPLE_0*        shape flat                  # stones and leaves that are printed on LEGO
TEMPLE_STONE*     shape flat
)";

// One word, or what is between quotation marks. Empty = the line is at its end.
static std::string ReadWord(const std::string &line, size_t &at)
{
    while (at < line.size() && isspace((unsigned char)line[at]))
        at++;
    std::string word;
    if (at < line.size() && line[at] == '"') {
        for (at++; at < line.size() && line[at] != '"'; at++)
            word += line[at];
        at++;
        return word;
    }
    for (; at < line.size() && !isspace((unsigned char)line[at]) && line[at] != '#'; at++)
        word += line[at];
    return word;
}

static bool IsSame(char a, char b) { return toupper((unsigned char)a) == toupper((unsigned char)b); }

static bool Matches(const char *pattern, const char *name)
{
    const char *star = 0, *from = 0;            // the last * and where what it stands for begins
    while (*name) {
        if (*pattern == '*') {
            star = pattern++;
            from = name;
        } else if (*pattern && (*pattern == '?' || IsSame(*pattern, *name))) {
            pattern++;
            name++;
        } else if (star) {
            pattern = star + 1;
            name = ++from;
        } else {
            return false;
        }
    }
    while (*pattern == '*')
        pattern++;
    return *pattern == 0;
}

void cMaterialRules::AddLine(const std::string &line)
{
    static const char *const names[NUM_VALUES] = { "roughness", "metal", "glow", "clear", "bump", "mist", "wet" };
    static const float most[NUM_VALUES] = { 1.0f, 1.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    size_t at = 0;
    sRule rule = {};
    rule.shape = -1;
    rule.pattern = ReadWord(line, at);
    if (rule.pattern.empty())
        return;
    for (std::string name = ReadWord(line, at); !name.empty(); name = ReadWord(line, at)) {
        const std::string number = ReadWord(line, at);
        if (Matches("shape", name.c_str())) {
            static const char *const shapes[] = { "none", "brick", "stud", "flat" };        // as in eSurfaceShape
            for (int i = 0; i < 4; i++)
                if (Matches(shapes[i], number.c_str()))
                    rule.shape = i;
            for (int i = 0; i < 3 && rule.shape == SHAPE_BRICK; i++) {
                const float value = strtof(ReadWord(line, at).c_str(), 0);
                rule.bricks[i] = value >= 0.0f && value <= 64.0f ? value : 0.0f;
            }
            if (rule.shape == SHAPE_BRICK && rule.bricks[1] < 1.0f)
                rule.bricks[1] = 1.0f;
            continue;
        }
        for (size_t i = 0; i < NUM_VALUES; i++) {
            if (!Matches(names[i], name.c_str()))
                continue;
            char *end = 0;
            const float value = strtof(number.c_str(), &end);
            if (end == number.c_str() || !(value >= 0.0f))
                continue;
            rule.values[i] = value > most[i] ? most[i] : value;
            rule.given[i] = true;
        }
    }
    m_rules.push_back(rule);
}

void cMaterialRules::AddText(const char *text)
{
    std::string line;
    for (; *text; text++) {
        if (*text != '\n' && *text != '\r') {
            line += *text;
            continue;
        }
        AddLine(line);
        line.clear();
    }
    AddLine(line);
}

void cMaterialRules::AddBuiltIn() { AddText(s_ownRules); }

void cMaterialRules::AddOwn()
{
    AddBuiltIn();
    sDirectoryName path;
    cGameManager::GetLR2DirectoryPath(path, 0);
    cPlatformFile *const file = PlatformOpenFile((std::string(path.path) + "\\materials.ini").c_str(), FILE_MODE_READ);
    if (file == 0)
        return;
    std::string text;
    char part[512];
    int size;
    while ((size = PlatformReadFile(file, part, (int)sizeof(part))) > 0)
        text.append(part, (size_t)size);
    PlatformCloseFile(file);
    AddText(text.c_str());
}

sSurface cMaterialRules::Find(const char *texture) const
{
    const char *name = texture;
    for (const char *at = texture; *at; at++)
        if (*at == '\\' || *at == '/')
            name = at + 1;
    float values[NUM_VALUES] = { -1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    const sRule *shaped = 0;
    for (const sRule &rule : m_rules) {
        if (!Matches(rule.pattern.c_str(), rule.pattern.find('\\') == std::string::npos ? name : texture))
            continue;
        for (size_t i = 0; i < NUM_VALUES; i++)
            if (rule.given[i])
                values[i] = rule.values[i];
        if (rule.shape >= 0)
            shaped = &rule;
    }
    return { values[ROUGHNESS], values[METAL], values[GLOW], values[CLEAR], values[BUMP], values[MIST], values[WET], Matches("*\\SHADOW\\*", texture),
             shaped ? shaped->shape : SHAPE_NONE, shaped ? shaped->bricks[0] : 0.0f, shaped ? shaped->bricks[1] : 0.0f, shaped ? shaped->bricks[2] : 0.0f };
}

float GetRoughness(float power)
{
    if (power <= 0.0f)
        return 1.0f;
    const float roughness = 0.28f * powf(48.0f / power, 0.35f);         // most bricks have 38 or 48
    return roughness < 0.12f ? 0.12f : roughness > 0.6f ? 0.6f : roughness;
}
