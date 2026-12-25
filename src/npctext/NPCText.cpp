// NPC Text.cpp — cNPCTextManager (NPC subtitle/jibber text manager) PC reconstruction.
// PS2 oracle: NPC Text.cpp (LR2.MAP), class cNPCTextManager : cObject-derived game object.
// Located on PC via the "NPC Text Manager" object-name string @0x53e538 (factory @0x407240),
// which constructs it through `new` -> ctor FUN_0045f9e0 (base ctor FUN_004a2e20, vtable
// PTR_FUN_00532628). TU cluster begins at 0x45f9e0. Backend sp5/8966 /O2 (File/Debug/Timing cohort).
// Byte-match target: --bytes PASS.

// mywcslen — free __cdecl helper (LR2.MAP: mywcslen(unsigned short*)). Returns wide-string
// length + 5 (header slack). OG FUN_0045fe80, 0x0045fe80, 0x21 bytes.
extern "C" int mywcslen(unsigned short *s)
{
    int count = 0;
    while (*s++)
        count++;
    return count + 5;
}

// cNPCTextManager::GetObjectSize() — virtual (vtable slot 20 @0x532628+0x50). Returns the
// object size 0x70 (this-in-ecx unused -> plain ret, codegen identical to a __cdecl leaf).
// OG FUN_0045fa20, 0x0045fa20, 0x6 bytes.
extern "C" int NPCText_GetObjectSize()
{
    return 0x70;
}

// cObject base (offset 0 of cNPCTextManager). This flat TU reinterpret-casts `this` to cObject* so
// the __thiscall passes the same ecx into the base InitialiseObject (FUN_004a2f10). Spine base.
#include "Object.h"
#include "NPC.h"      // sJibberInfo gJibberInfo[6] @0x005436e0 (LR2.MAP JibberInfo, NPC.cpp)
#include "MathsConstants.h"

// A 24-byte name/string key (String24 in the LR2.MAP mangling == sFileName-shaped 24-byte buffer).
// LoadNPCs constructs these (default ctor FUN_004a2170 = zero; char* ctor FUN_004a2130 = zero+copy).
#include "String24.h"   // 24-byte fixed name buffer (spine value type; ctors FUN_004a2170/2130)

#include "InitSoundEffect.h"   // sInitSoundEffect (0x118 sound-registration descriptor) + sFileName (FileName.h)

// An 8-byte colour/tag record returned by the tag-lookup table (two dwords).
struct sColourPair {
    unsigned int a;
    unsigned int b;
};


#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem 0x004af2f0 (SfxAddSound/SfxRemoveSound/SfxGetSound)
#include "TextBox.h"   // cTextBoxManager (renderer @+0x58) / cTextBox (text @+0x60)

// The 0x554480+0x64 lookup table this file reads for its two colour records used to be declared here as a
// local `sTagTable::GetTag` view. COLLAPSED 2026-07-31: that is the attested
// cHUDPositions::GetHUDPosition (0x0042dd40), embedded at cHUDManager+0x64 -- see Hud.h. The two names
// were one function, so this view cost an extra mangled symbol for nothing. What this file reads out of
// the returned record (an 8-byte colour pair) is retained as a cast: the record's field meaning is still
// open, since cHUD::UpdateBonusTimer reads its first dword as a float scale instead.
#include "Hud.h"   // cHUDManager (+ cHUDPositions @+0x64) + g_hudManager @0x00554480

// The Localisation strings manager singleton (cLocalisationStringsManager*). StartNPCText resolves the
// String24 key to a wide string via GetString(const String24&, unsigned short*&) 0x004b7910.
#include "Localisation.h"
// gLocStringsMgr: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// Lead-in slack subtracted from the requested duration when pacing the per-character time (0x52f408).

// Default text-render object stashed into renderer by InitialiseObject (dword from 0x55448c).

// Per-category NPC id lists + their entry counts (extern data; content-independent for the match).

// The per-category jibber table is gJibberInfo (include/NPC.h, LR2.MAP JibberInfo); both loops index it by
// category bit exactly as the PS2 twins do (LoadNPCs 0x277eb0 upward, DestroyNPCs 0x278150 downward).

#include "OverlayTextures.h"   // g_overlayTexMgr @0x00554488

#include <stdio.h>

// cNPCTextManager — cObject-derived NPC subtitle/jibber manager (sizeof == 0x70, per GetObjectSize).
// Base cObject body occupies [0..0x57]; own fields follow.
#include "NPCText.h"   // cNPCTextManager : cObject spine definition (flat __vftable/base == cObject base)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)

// cNPCTextManager::GetNPCList(int type, int& count)  (OG FUN_004600a0, 0x004600a0, 0x90 bytes)
// Return the NPC id list for a category and its entry count. `this` is unused (the body reads only
// the stack args); jump-table switch over categories 0..4 with a default. Byte-match target.
void *__stdcall cNPCTextManager::GetNPCList(int type, int &count)
{
    // PS2 twin shape: a result local filled per case, one return at the end.
    void *list;
    count = 0;
    switch (type) {
    case 0: list = SandyNPCs; count = NumSandyNPCs; break;
    case 1: list = ArcticNPCs; count = NumArcticNPCs; break;
    case 2: list = DinoNPCs; count = NumDinoNPCs; break;
    case 3: list = MarsNPCs; count = NumMarsNPCs; break;
    case 4: list = XalaxNPCs; count = NumXalaxNPCs; break;
    default: list = SecondaryNPCs; count = NumSecondaryNPCs; break;
    }
    return list;
}

// cNPCTextManager::GetJibberMask(int type)  (OG FUN_00460130, 0x00460130, 0x53 bytes)
// Build a bitmask of the jibber bits used by the NPCs in a category's list; categories other than
// the sentinel also OR in 0x26. `this` is unused.
int cNPCTextManager::GetJibberMask(int type)
{
    int count;
    int *list = (int *)GetNPCList(type, count);
    int mask = 0;
    for (int i = 0; i < count; i++) {
        int bit = NPCInfo[*list].jibberBit;
        if (bit != -1)
            mask |= 1 << bit;
        list++;
    }
    return type == -1 ? 0 : mask | 0x26;
}

// cNPCTextManager::InitialiseObject()  (OG FUN_0045fa60, 0x0045fa60, 0x12 bytes)
// Chain the base initialiser, then seed field58 with the default NPC-text handle.
void cNPCTextManager::InitialiseObject()
{
    cObject::InitialiseObject();
    renderer = gTheGameManager.m_textBoxMgr;
}

// cNPCTextManager::SetTimerSpeed(float s)  (OG FUN_0045fad0, 0x0045fad0, 0x15 bytes)
// Store the per-second countdown rate and forward it to the render sub-object. The float is a pure
// copy (no arithmetic), so the OG bit-moves it through integer registers.
void cNPCTextManager::SetTimerSpeed(float s)
{
    timerSpeed = s;
    renderer->SetTextSpeed(s);
}

// cNPCTextManager::UpdateObject(float dt)  (OG FUN_0045fa80, 0x0045fa80, 0x45 bytes)
// Per-frame tick: while an NPC text is active with a non-negative timer, count the timer down by
// dt*timerSpeed; when it reaches zero remove the text. Returns 1 while active, 0 when idle.
int cNPCTextManager::UpdateObject(float dt)
{
    if (npcType != -1 && timer >= 0.0f) {
        timer = timer - dt * timerSpeed;
        if (timer <= 0.0f)
            RemoveNPCText(npcType);
        return 1;
    }
    return 0;
}

// cNPCTextManager::RemoveNPCText()  (OG FUN_00460070, 0x00460070, 0x2c bytes)
// Tear down the active NPC text: if a text object exists and is active, release it; clear npcType.
void cNPCTextManager::RemoveNPCText()
{
    if (npcType != -1) {
        if (text != 0 && text->m_active != 0) {
            text->End();
            text = 0;
        }
        npcType = -1;
    }
}

// cNPCTextManager::RemoveNPCText(eNPCType type)  (OG FUN_00460050, 0x00460050, 0x11 bytes)
// Remove the active text only if it belongs to the given NPC type.
void cNPCTextManager::RemoveNPCText(int type)
{
    if (npcType == type)
        RemoveNPCText();
}

#include "Secondaries.h"         // m_carBuilder, m_charBuilder
#include "CarBuilderManager.h"   // cCarBuilderManager::GetState
#include "CharacterBuilder.h"    // cCharacterBuilderManager::m_mode
#include "RaceData.h"            // gpRaceData

// Where the car builder's box stands and how large it is. Names [inferred].
const float CarBuilderTextX = 0.15f;        // 0x00532618
const float CarBuilderTextY = 0.8275f;      // 0x0053261c
const float CarBuilderTextWidth = 0.7f;     // 0x00532620
const float CarBuilderTextHeight = 0.0f;    // 0x00532624

// cNPCTextManager::StartNPCText(eNPCType, eNPCTextType, float, int)  (OG 0x0045faf0, 0x324; PS2 0x002775a0) -- let the
// guide (type 0) say the text that belongs to a situation: 0 the menus, 1 a race, 2 the character builder, 3 the car
// builder, 4 a bonus game.
void cNPCTextManager::StartNPCText(eNPCType type, eNPCTextType textType, float dur, int arg5)
{
    sPoint position(0.0f, 0.0f);
    sPoint size(0.0f, 0.0f);
    int jibber = 0;
    int id;

    switch (type) {
    case 0:
        switch (textType) {
        case 0:
            id = 0x35;
            position = sPoint(0.2f, 0.2f);
            size = sPoint(0.6f, 0.0f);
            break;

        case 1: {
            id = 0x34;
            cHUDManager *hud = gTheGameManager.m_hudMgr;
            position = hud->GetHUDPosition(10);
            size = hud->GetHUDPosition(11);
            break;
        }

        case 4: {
            id = 0x8a;
            cHUDManager *hud = gTheGameManager.m_hudMgr;
            position = hud->GetHUDPosition(10);
            size = hud->GetHUDPosition(11);
            break;
        }

        case 2:
            switch (gTheGameManager.m_secondaryMgr->m_charBuilder->m_mode) {
            case 0: id = 0x36; break;
            case 1: id = 0x37; break;
            case 2: id = 0x38; break;
            case 3: id = 0x39; break;
            case 4: id = 0x3a; break;
            case 5: id = 0x3b; break;
            default: return;
            }
            position = sPoint(0.45f, 0.8f);
            size = sPoint(0.5f, 0.0f);
            jibber = 1;
            break;

        case 3: {
            int state;
            cCarBuilderManager *carBuilder = gTheGameManager.m_secondaryMgr->m_carBuilder;
            switch (carBuilder->GetState(state)) {
            case 0:
                if (gpRaceData->m_storyActive) {
                    switch (gpRaceData->m_world) {
                    case 1: id = 0x214; break;
                    case 2: id = 0x212; break;
                    case 3: id = 0x213; break;
                    case 4: id = 0x215; break;
                    default: id = 0x3c; break;
                    }
                } else {
                    id = 0x3c;
                }
                break;
            case 1: id = (state & 0x10) ? 0x3e : 0x3d; break;
            case 2: id = (state & 0x20) ? 0x40 : 0x3f; break;
            case 3: id = (state & 0x80) ? 0x44 : 0x43; break;
            case 4: id = (state & 0x400) ? 0x46 : 0x45; break;
            case 5: id = (state & 0x800) ? 0x48 : 0x47; break;
            case 6: id = (state & 0x800) ? 0x4a : 0x49; break;
            case 7: id = (state & 4) ? 0x4b : 0x41; break;
            case 10: id = (state & 4) ? 0x4c : 0x42; break;
            case 8: id = 0x219; break;
            case 9: id = 0x21a; break;
            default: return;
            }
            position = sPoint(CarBuilderTextX, CarBuilderTextY);
            size = sPoint(CarBuilderTextWidth, CarBuilderTextHeight);
            jibber = 1;
            break;
        }

        default:
            return;
        }

        RemoveNPCText();
        unsigned short *wstr = 0;
        gTheGameManager.m_localisationMgr->GetString(id, wstr);
        npcType = type;
        timer = dur;
        text = renderer->StartTextBox(wstr, &position, &size, type, jibber, 2, arg5);
        break;
    }
}

// cNPCTextManager::StartNPCText(eNPCType type, const String24& str, float dur, int arg5)
// (OG FUN_0045feb0, 0x0045feb0, 0x100/241 bytes)
// Begin displaying an NPC subtitle: fetch its two tag/colour records, drop any current text, resolve
// the localised wide string, stash the timer/type, build the on-screen text object, and pace the
// per-character reveal so the whole string is shown within (dur - leadIn).
void cNPCTextManager::StartNPCText(int type, const String24 &str, float dur, int arg5)
{
    cHUDPositions *tags = &gTheGameManager.m_hudMgr->hudPositions;
    sColourPair c0 = *(sColourPair *)tags->GetHUDPosition(10);
    sColourPair c1 = *(sColourPair *)tags->GetHUDPosition(11);
    RemoveNPCText();
    unsigned short *wstr = 0;
    gTheGameManager.m_localisationMgr->GetString(str, wstr);
    timer = dur;
    npcType = type;
    text = renderer->StartTextBox(wstr, &c0, &c1, type, field6c, 2, arg5);
    float charTime = renderer->GetDefaultTextBoxCharTime();
    int len = mywcslen(wstr);
    float flen = (float)len;
    float lead = dur - 0.5f;
    if (flen * charTime > lead)
        renderer->OverrideTextBoxCharTime(lead / flen);
}

// cNPCTextManager::StartNPCText(eNPCType type, int strId, float dur, int arg5)
// (OG FUN_0045ffb0, 0x0045ffb0, 0x9b/155 bytes)
// The int-keyed sibling of the String24 overload: resolves the localised text by string index and
// omits the per-character pacing tail (fixed reveal). Fetch tag/colour records, drop current text,
// resolve the wide string, stash timer/type, build the on-screen text object.
void cNPCTextManager::StartNPCText(int type, int strId, float dur, int arg5)
{
    cHUDPositions *tags = &gTheGameManager.m_hudMgr->hudPositions;
    sColourPair c0 = *(sColourPair *)tags->GetHUDPosition(10);
    sColourPair c1 = *(sColourPair *)tags->GetHUDPosition(11);
    RemoveNPCText();
    unsigned short *wstr = 0;
    gTheGameManager.m_localisationMgr->GetString(strId, wstr);
    timer = dur;
    npcType = type;
    text = renderer->StartTextBox(wstr, &c0, &c1, type, field6c, 2, arg5);
}

// cNPCTextManager::DestroyNPCs(int ctx)  (OG FUN_004603e0, 0x004603e0, 0xbf/191 bytes)
// Tear down the jibber sounds loaded for a context: for each category whose jibber-mask bit is set,
// format each per-index sound name and, if the sound manager has it loaded, release it. Finishes by
// notifying the load helper.
void cNPCTextManager::DestroyNPCs(int ctx)
{
    unsigned int mask = GetJibberMask(ctx);
    cSoundInterface *snd = cSoundInterface::GetSoundSystem(1);
    String24 tmp;
    for (int bit = 5; bit >= 0; bit--) {
        if ((mask & (1 << bit)) != 0) {
            int n = gJibberInfo[bit].count;
            while (--n >= 0) {
                sprintf(tmp.d, "%s%d", gJibberInfo[bit].fmtName, n + 1);
                cSoundEffect *sound = snd->SfxGetSound(this, &tmp);
                if (sound != 0)
                    snd->SfxRemoveSound(sound);
            }
        }
    }
    gTheGameManager.m_overlayTextureMgr->RemoveCharacterFaceTextures(ctx);
}

// cNPCTextManager::LoadNPCs(int ctx)  (OG FUN_00460190, 0x00460190, 0x242/578 bytes)
// Register every jibber sound for a context: for each category whose mask bit is set, format the
// per-index sound name and .vag path, marshal a sound-registration record (header, name, path,
// "Empty" placeholder, parameter block), and hand it to the sound manager.
void cNPCTextManager::LoadNPCs(int ctx)
{
    gTheGameManager.m_overlayTextureMgr->LoadCharacterFaceTextures(ctx);
    unsigned int mask = GetJibberMask(ctx);
    cSoundInterface *snd = cSoundInterface::GetSoundSystem(1);
    String24 nameBuf;
    sFileName pathBuf;
    for (int bit = 0; bit < 6; bit++) {
        if ((mask & (1 << bit)) != 0) {
            int count = gJibberInfo[bit].count;
            for (int i = 0; i < count; i++) {
                sprintf(nameBuf.d, "%s%d", gJibberInfo[bit].fmtName, i + 1);
                if (i + 1 < 10)
                    sprintf(pathBuf.name, "Game Data\\Sounds\\Voices\\%s0%d.vag", gJibberInfo[bit].altName, i + 1);
                else
                    sprintf(pathBuf.name, "Game Data\\Sounds\\Voices\\%s%d.vag", gJibberInfo[bit].altName, i + 1);
                sInitSoundEffect desc(nameBuf, pathBuf, m_objName);
                snd->SfxAddSound(&desc, this, 0);
            }
        }
    }
}
