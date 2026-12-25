// Script Key Value Pairs.cpp -- keyword/value tables for the animation-script parser.
// PS2 oracle: "Script Key Value Pairs.cpp" (LR2.MAP) -- 2 functions, 159 data symbols.
//   cEventList::ValueForKey(int) @ PS2 0x002dde30, PC OG FUN_0047cb60 (0xa8 bytes).
// The authoritative OG retail source (docs/reference/Script Key Value Pairs.cpp, $Revision: 39$)
// gives the KeyValuePair struct + the switch->table->strcmp-scan shape and the symbolic token names.
// The SHIPPED PC tables differ from that early revision (verified by reading the .rdata tables out of
// the binary): NPCTokens renames SAM_SANISTER->SANISTER and appends PLAYER/PIPPIN/THUNDER; PrimaryTokens
// drops $dirlight/$pointlight and adds SMOKE/$looped/$nocancel/$rendersleep/$sparkymenu/$hotspot/$dontfade;
// ActorTokens adds SANISTER/2ND_PLACE/3RD_PLACE; and JibberTokens (case 8) is new. The tables below are
// the exact shipped {key,value} data; the retail source keeps them symbolic (e.g. tNPCSparky).
//
// The scanned token is the class STATIC cEventList::m_Keyword (0x00572f28; PS2 0x004836c0) -- so ValueForKey
// ignores `this`. Backend sp5.

#include <string.h>
#pragma intrinsic(strcmp)

// The current-token buffer is cEventList::m_Keyword (class static, EventList.h; PS2 ValueForKey strcmp(0x4836c0)).

// KeyValuePair -- { keyword string, token id }, null-key terminated. (Retail: struct KeyValuePair.)
struct KeyValuePair { char *Key; int Value; };

// Token category selectors (the switch labels; retail: NPC_TOKENS, SHOT_TOKENS, ...). PRIMARY = default.
enum eTokenCategory {
    NPC_TOKENS        = 0,
    ZOOM_TOKENS       = 2,
    SHOT_TOKENS       = 3,
    EXPRESSION_TOKENS = 4,
    ACTOR_TOKENS      = 5,
    STORY_TOKENS      = 6,
    EFFECT_TOKENS     = 7,
    JIBBER_TOKENS     = 8
};

#define INVALID_KEY (-1)

// -----------------------------------------------------------------------------------------------
// Keyword tables (exact shipped .rdata; addresses in the PC image noted for audit-by-address).
// -----------------------------------------------------------------------------------------------

KeyValuePair NPCTokens[] = {          // 0x00547ae0
    { "SPARKY", 0 },            { "PROF_VOLTAGE", 14 },     { "POSTMAN", 9 },
    { "FIREMAN", 10 },          { "DOCTOR", 16 },           { "POLICEMAN", 11 },
    { "NURSE", 17 },            { "FISHERMAN", 30 },        { "WORKMAN1", 12 },
    { "WORKMAN2", 8 },          { "WORKMAN3", 13 },         { "LIGHTHOUSE_KEEPER", 18 },
    { "BEACH_BABE1", 19 },      { "BEACH_BABE2", 20 },      { "BEACH_BABE3", 21 },
    { "BEACH_DUDE", 22 },       { "GENERIC_MALE1", 23 },    { "GENERIC_MALE2", 24 },
    { "GENERIC_MALE3", 25 },    { "GENERIC_FEMALE1", 26 },  { "GENERIC_FEMALE2", 27 },
    { "GENERIC_FEMALE3", 28 },  { "COASTGUARD", 29 },       { "FOREMAN", 15 },
    { "BB", 47 },               { "DOC", 48 },              { "VEGA", 49 },
    { "ALTAIR", 50 },           { "RIGEL", 46 },            { "SCIENTIST", 51 },
    { "ANTARIES", 52 },         { "SANISTER", 31 },         { "SLYBOOTS", 32 },
    { "ACHU", 33 },             { "MORAT", 34 },            { "BUNGO", 35 },
    { "ALEXIS", 36 },           { "MIKE", 37 },             { "BERG", 38 },
    { "FROSTY", 39 },           { "CHILLY", 40 },           { "ROSS", 41 },
    { "CRYSTAL", 42 },          { "COSMO", 43 },            { "SCOOTER", 44 },
    { "ARCTIC_DOC", 45 },       { "ROCKET_RACER", 53 },     { "LIGHTOR", 54 },
    { "WARRIOR", 55 },          { "GHOST", 56 },            { "CHILL", 57 },
    { "DUSTER", 58 },           { "FREEZE", 59 },           { "SNAKE", 60 },
    { "PLAYER", -1 },           { "PIPPIN", 2 },            { "THUNDER", 4 },
    { 0, 0 }
};

KeyValuePair PrimaryTokens[] = {      // 0x00547cb0
    { "$global", 0 },           { "$time", 1 },             { "$sound", 2 },
    { "$subtitle", 3 },         { "$actor", 4 },            { "$cinematic", 5 },
    { "$shot", 6 },             { "$zoom", 7 },             { "$length", 8 },
    { "$startrelative", 11 },   { "$endrelative", 12 },     { "$targetoffset", 13 },
    { "$carposition", 9 },      { "$figposition", 10 },     { "$trigger", 14 },
    { "DELAY", 16 },            { "ONCE", 15 },             { "$animation", 18 },
    { "$setactor", 17 },        { "$setsound", 19 },        { "$sample", 20 },
    { "$bindto", 22 },          { "$looped", 21 },          { "$expression", 23 },
    { "$name", 24 },            { "$position", 25 },        { "$motion", 26 },
    { "$yesno", 27 },           { "$savepositions", 28 },   { "$effect", 29 },
    { "FADE", 30 },             { "SHAKE", 31 },            { "SMOKE", 32 },
    { "$story", 33 },           { "$spinner", 34 },         { "$tracking", 35 },
    { "$linkto", 36 },          { "$mobile", 37 },          { "$jibber", 38 },
    { "$nocancel", 39 },        { "$rendersleep", 40 },     { "$sparkymenu", 41 },
    { "$hotspot", 42 },         { "$dontfade", 43 },
    { 0, 0 }
};

KeyValuePair ShotTokens[] = {         // 0x00547e18
    { "FIXED_TARGET", 1 },      { "FIXED_OBJECT", 2 },      { "FIXED_PATH", 3 },
    { "OBJECT_STATIC", 4 },     { "OBJECT_OBJECT", 5 },     { "OBJECT_PATH", 6 },
    { "PATH_TARGET", 7 },       { "PATH_OBJECT", 8 },       { "PATH_PATH", 9 },
    { 0, 0 }
};

KeyValuePair ZoomTokens[] = {         // 0x00547e68
    { "DEFAULT_SIZE", 7 },      { "CUSTOM_SIZE", 8 },       { "VALUE", 6 },
    { "ZOOM_IN_HOLD", 2 },      { "ZOOM_IN", 3 },           { "HOLD_ZOOM_OUT", 4 },
    { "ZOOM_OUT", 5 },
    { 0, 0 }
};

KeyValuePair ActorTokens[] = {        // 0x00547ea8
    { "PLAYER", 0 },            { "SPARKY", 1 },            { "BOSS_ALIEN", 3 },
    { "BOSS_MECH", 2 },         { "BERG", 5 },              { "ROCKET_RACER", 4 },
    { "SANISTER", 6 },          { "2ND_PLACE", 7 },         { "3RD_PLACE", 8 },
    { 0, 0 }
};

KeyValuePair ExpressionTokens[] = {   // 0x00547ef8
    { "HAPPY1", 0 },            { "HAPPY2", 1 },            { "SAD1", 2 },
    { "SAD2", 3 },              { "ANGRY1", 4 },            { "ANGRY2", 5 },
    { "SURPRISED1", 6 },        { "SURPRISED2", 7 },        { "TALK", 8 },
    { "TALK_SAD", 9 },
    { 0, 0 }
};

KeyValuePair StoryTokens[] = {        // 0x00547f50
    { "INTRO", 0 },             { "PRE_TOWN_HALL", 1 },     { "TOWN_HALL", 2 },
    { "WORKMAN_CHALLENGE", 3 }, { "POSTMAN_CHALLENGE", 4 }, { "FIREMAN_CHALLENGE", 5 },
    { "POLICEMAN_CHALLENGE", 6 },
    { 0, 0 }
};

KeyValuePair EffectTokens[] = {       // 0x00547f90
    { "UP", 2 }, { "DOWN", 3 }, { "IDLE", 0 },
    { 0, 0 }
};

KeyValuePair JibberTokens[] = {       // 0x00547fb0
    { "NONE", 1 }, { "DEFAULT", 0 }, { "ANGRY", 2 },
    { 0, 0 }
};

// cEventList view -- ValueForKey is a __thiscall member whose body ignores `this` (it scans the
// file-scope cEventList::m_Keyword). Modelled as a member so call sites thread `this` through ecx as the OG does.
#include "EventList.h"   // cEventList spine (this TU defines ValueForKey)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"

// cEventList::ValueForKey  (OG FUN_0047cb60, PS2 cEventList::ValueForKey @0x2dde30, 0xa8 bytes).
// Select the keyword table for `token_type`, linear-scan for cEventList::m_Keyword, return its id or INVALID_KEY.
int cEventList::ValueForKey(int token_type)
{
    KeyValuePair *pairs;
    switch (token_type) {
    case NPC_TOKENS:        pairs = NPCTokens;        break;
    case SHOT_TOKENS:       pairs = ShotTokens;       break;
    case ZOOM_TOKENS:       pairs = ZoomTokens;       break;
    case EXPRESSION_TOKENS: pairs = ExpressionTokens; break;
    case ACTOR_TOKENS:      pairs = ActorTokens;      break;
    case STORY_TOKENS:      pairs = StoryTokens;      break;
    case EFFECT_TOKENS:     pairs = EffectTokens;     break;
    case JIBBER_TOKENS:     pairs = JibberTokens;     break;
    default:                pairs = PrimaryTokens;    break;
    }

    while (pairs->Key) {
        if (strcmp(cEventList::m_Keyword, pairs->Key) == 0)
            return pairs->Value;
        pairs++;
    }
    return INVALID_KEY;
}
