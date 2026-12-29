// Minifig Bodyparts.cpp — cBodypartManager clean getters (PC reconstruction).
// PS2 oracle: Minifig Bodyparts.cpp. See include/Bodyparts.h for layout/anchors. Backend: base.

#include <stdio.h>
#include <string.h>
#include "GameControl.h"
#include "AsciiParser.h"
#include "Bodyparts.h"
#include "CharacterInfo.h"
#include "File.h"
#include "MemorySystem.h"
#include "Models.h"
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include <iterator>      // std::size

// cBodypartManager::InitialiseObject()  (OG 0x0044cd00, 0xafc bytes; PS2 0x0028c430, slot 4) -- read the eight lists of
// part names: count the lines, make a record for each and give it the full path of its texture or model. A head whose
// name is followed by "store" is marked for caching.
void cBodypartManager::InitialiseObject()
{
    for (int set = 0; set < 8; set++) {
        char *buffer;
        int   size;
        switch (set) {
        case 1: {
            cFile file(m_torsoFile.name, kFileRead, 0);
            size = file.Size();
            buffer = (char *)cMemorySystem::GetMemorySys()->GetMemory((size_t)(size + 0x40), "torso texture names");
            file.Read(buffer, size, 1);
            break;
        }
        case 2: {
            cFile file(m_legFile.name, kFileRead, 0);
            size = file.Size();
            buffer = (char *)cMemorySystem::GetMemorySys()->GetMemory((size_t)(size + 0x40), "leg texture names");
            file.Read(buffer, size, 1);
            break;
        }
        case 3: {
            cFile file(m_faceFile.name, kFileRead, 0);
            size = file.Size();
            buffer = (char *)cMemorySystem::GetMemorySys()->GetMemory((size_t)(size + 0x40), "face texture names");
            file.Read(buffer, size, 1);
            break;
        }
        case 4: {
            cFile file(m_alienHeadFile.name, kFileRead, 0);
            size = file.Size();
            buffer = (char *)cMemorySystem::GetMemorySys()->GetMemory((size_t)(size + 0x40), "alienhead names");
            file.Read(buffer, size, 1);
            break;
        }
        case 5: {
            cFile file(m_alienTorsoFile.name, kFileRead, 0);
            size = file.Size();
            buffer = (char *)cMemorySystem::GetMemorySys()->GetMemory((size_t)(size + 0x40), "alientorso names");
            file.Read(buffer, size, 1);
            break;
        }
        case 6: {
            cFile file(m_ramaHeadFile.name, kFileRead, 0);
            size = file.Size();
            buffer = (char *)cMemorySystem::GetMemorySys()->GetMemory((size_t)(size + 0x40), "Ramahead names");
            file.Read(buffer, size, 1);
            break;
        }
        case 7: {
            cFile file(m_ramaTorsoFile.name, kFileRead, 0);
            size = file.Size();
            buffer = (char *)cMemorySystem::GetMemorySys()->GetMemory((size_t)(size + 0x40), "Ramatorso names");
            file.Read(buffer, size, 1);
            break;
        }
        default: {
            cFile file(m_headFile.name, kFileRead, 0);
            size = file.Size();
            buffer = (char *)cMemorySystem::GetMemorySys()->GetMemory((size_t)(size + 0x40), "head model names");
            file.Read(buffer, size, 1);
            break;
        }
        }

        char *pos = buffer;
        char *end = buffer + size - 1;
        int   lines = 0;
        while (pos < end) {
            int result = cAsciiParser::LineChecker(pos, end);
            if (result == 3)
                break;
            if (result == 0)
                lines++;
        }

        char path[0x100];
        switch (set) {
        case 1:
            strcpy(path, "game data\\characters\\bodies\\textures\\");
            m_torsos = new sBodypartTexture[(size_t)lines];
            break;
        case 2:
            strcpy(path, "game data\\characters\\bodies\\textures\\");
            m_legs = new sBodypartTexture[(size_t)lines];
            break;
        case 3:
            strcpy(path, "game data\\characters\\heads\\textures\\");
            m_faces = new sBodypartTexture[(size_t)lines];
            break;
        case 4:
            strcpy(path, "game data\\Aliens\\alien heads\\models\\");
            m_heads1 = new sBodypartHead[(size_t)lines];
            break;
        case 5:
            strcpy(path, "game data\\Aliens\\Alien Bodies\\textures\\");
            m_torsos1 = new sBodypartTexture[(size_t)lines];
            break;
        case 6:
            strcpy(path, "game data\\Ramas\\Rama heads\\models\\");
            m_heads2 = new sBodypartHead[(size_t)lines];
            break;
        case 7:
            strcpy(path, "game data\\Ramas\\Rama Bodies\\textures\\");
            m_torsos2 = new sBodypartTexture[(size_t)lines];
            break;
        default:
            strcpy(path, "game data\\characters\\heads\\models\\");
            m_heads = new sBodypartHead[(size_t)lines];
            break;
        }

        pos = buffer;
        int i;
        for (i = 0; i < lines; i++) {
            char name[0x100];
            int  cache = 0;
            cAsciiParser::GetNextString(pos, end, name, 1, 1, 1);
            if (set == 0) {
                int length = (int)strlen(name);
                if (length > 5 && strcmp(&name[length - 5], "store") == 0) {
                    cache = 1;
                    char *p = &name[length - 6];
                    int   found = 0;
                    do {
                        if (*p >= '0' && *p <= 'z') {
                            p[1] = 0;
                            found = 1;
                        }
                        p--;
                    } while (p > name && !found);
                }
            }
            cAsciiParser::PreCatString(name, path);
            switch (set) {
            case 1:
                cAsciiParser::PostCatString(name, " torso.TGA");
                m_torsos[i].m_name.SetName(name);
                m_torsos[i].m_texture = -1;
                break;
            case 2:
                cAsciiParser::PostCatString(name, " legs.TGA");
                m_legs[i].m_name.SetName(name);
                m_legs[i].m_texture = -1;
                break;
            case 3:
                cAsciiParser::PostCatString(name, " face.TGA");
                m_faces[i].m_name.SetName(name);
                m_faces[i].m_texture = -1;
                break;
            case 4:
                cAsciiParser::PostCatString(name, ".MD2");
                m_heads1[i].m_name.SetName(name);
                m_heads1[i].m_flags = 0;
                break;
            case 5:
                cAsciiParser::PostCatString(name, " torso.TGA");
                m_torsos1[i].m_name.SetName(name);
                m_torsos1[i].m_texture = -1;
                break;
            case 6:
                cAsciiParser::PostCatString(name, ".MD2");
                m_heads2[i].m_name.SetName(name);
                m_heads2[i].m_flags = 0;
                break;
            case 7:
                cAsciiParser::PostCatString(name, " torso.TGA");
                m_torsos2[i].m_name.SetName(name);
                m_torsos2[i].m_texture = -1;
                break;
            default:
                cAsciiParser::PostCatString(name, ".MD2");
                m_heads[i].m_name.SetName(name);
                m_heads[i].m_flags = 0;
                if (cache)
                    m_heads[i].m_flags = 1;
                break;
            }
        }
        cMemorySystem::GetMemorySys()->FreeMemory(buffer);

        switch (set) {
        case 1:
            m_numTorsos = i;
            break;
        case 2:
            m_numLegs = i;
            break;
        case 3:
            m_numFaceRows = i >> 3;
            m_facesPerRow = 8;
            break;
        case 4:
            m_numHeads1 = i;
            break;
        case 5:
            m_numTorsos1 = i;
            break;
        case 6:
            m_numHeads2 = i;
            break;
        case 7:
            m_numTorsos2 = i;
            break;
        default:
            m_numHeads = i;
            break;
        }
    }
    cObject::InitialiseObject();
}

// PS2 0x0028ccf0
void cBodypartManager::ShutDownObject()
{
    cObject::ShutDownObject();
}

// PS2 0x0028cd00
int cBodypartManager::UpdateObject(float /*dt*/)
{
    return 0;
}

// cBodypartManager::GetHeadModelName(int, int)  (OG 0x0044d870, 0x4c bytes)
// Return the head record for (index, variant) -- its first member is the name, hence the attested name.
sFileName *cBodypartManager::GetHeadModelName(int a, int variant)
{
    if (variant == 1)
        return &m_heads1[a].m_name;
    if (variant == 2)
        return &m_heads2[a].m_name;
    return &m_heads[a].m_name;
}

// cBodypartManager::GetTorsoTextureID(int, int)  (OG 0x0044d8c0, 0x58 bytes)
int cBodypartManager::GetTorsoTextureID(int a, int variant)
{
    if (variant == 1)
        return m_torsos1[a].m_texture;
    if (variant == 2)
        return m_torsos2[a].m_texture;
    return m_torsos[a].m_texture;
}

// cBodypartManager::GetLegTextureID(int)  (OG 0x0044d920, 0x1a bytes)
int cBodypartManager::GetLegTextureID(int i)
{
    return m_legs[i].m_texture;
}

// cBodypartManager::GetFaceTextureID(int, int)  (OG 0x0044d940, 0x27 bytes)
int cBodypartManager::GetFaceTextureID(int a, int b)
{
    return m_faces[m_facesPerRow * a + b].m_texture;
}

// cBodypartManager::CacheAllHeadsThatNeedIt()  (OG 0x0044d970, 0x6e bytes; expanded in place on PS2, LR2.MAP name) -- load the model of
// every head marked for caching.
void cBodypartManager::CacheAllHeadsThatNeedIt()
{
    for (int i = 0; i < m_numHeads; i++) {
        if ((m_heads[i].m_flags & 1) || cGameManager::HasRestoredContent()) {
            m_heads[i].m_model = cModel::Read(m_heads[i].m_name.name, 0, 1, 0);
            m_heads[i].m_flags |= 2;
        }
    }
}

// cBodypartManager::ClearHeadCache()  (OG 0x0044d9e0, 0x89 bytes; expanded in place on PS2, LR2.MAP name) -- delete the loaded
// head models, last one first.
void cBodypartManager::ClearHeadCache()
{
    for (int i = m_numHeads - 1; i >= 0; i--) {
        if (m_heads[i].m_flags & 2) {
            delete m_heads[i].m_model;
            m_heads[i].m_model = 0;
            m_heads[i].m_flags &= ~2u;
        }
    }
}

// cBodypartManager::GetHeadModel(int)  (OG 0x0044da70, 0x2d bytes)
// Return the head model if the record is loaded (flag &2), else 0.
cModel *cBodypartManager::GetHeadModel(int i)
{
    sBodypartHead *rec = &m_heads[i];
    if (rec->m_flags & 2)
        return rec->m_model;
    return 0;
}

// GetSmallerName(char *, sFileName &)  (OG 0x0044daa0, 0x52 bytes; PS2 0x0028ce70) -- the file name without its
// directory and extension.
void GetSmallerName(char *out, sFileName &file)
{
    char *p = strrchr(file.name, '\\');
    if (p == 0)
        p = file.name;
    else
        p++;
    strcpy(out, p);
    p = strrchr(out, '.');
    if (p != 0)
        *p = 0;
}

// cBodypartManager::GetHeadID(const char *, int &)  (OG 0x0044db00, 0x1ec bytes; PS2 0x0028cee0) -- find the character's
// head. The default heads are named after the character alone, the two variant sets "<character> head".
int cBodypartManager::GetHeadID(const char *name, int &variant)
{
    char full[64];
    char small[64];
    int  i;

    snprintf(full, std::size(full), "%s head", name);
    for (i = 0; i < m_numHeads; i++) {
        GetSmallerName(small, m_heads[i].m_name);
        if (strcmp(small, name) == 0) {
            variant = 0;
            return i;
        }
    }
    for (i = 0; i < m_numHeads1; i++) {
        GetSmallerName(small, m_heads1[i].m_name);
        if (strcmp(small, full) == 0) {
            variant = 1;
            return i;
        }
    }
    for (i = 0; i < m_numHeads2; i++) {
        GetSmallerName(small, m_heads2[i].m_name);
        if (strcmp(small, full) == 0) {
            variant = 2;
            return i;
        }
    }
    return -1;
}

// cBodypartManager::GetTorsoID(const char *, int &)  (OG 0x0044dcf0, 0x1c7 bytes; PS2 0x0028d100)
int cBodypartManager::GetTorsoID(const char *name, int &variant)
{
    char full[64];
    char small[64];
    int  i;

    snprintf(full, std::size(full), "%s torso", name);
    for (i = 0; i < m_numTorsos; i++) {
        GetSmallerName(small, m_torsos[i].m_name);
        if (strcmp(small, full) == 0) {
            variant = 0;
            return i;
        }
    }
    for (i = 0; i < m_numTorsos1; i++) {
        GetSmallerName(small, m_torsos1[i].m_name);
        if (strcmp(small, full) == 0) {
            variant = 1;
            return i;
        }
    }
    for (i = 0; i < m_numTorsos2; i++) {
        GetSmallerName(small, m_torsos2[i].m_name);
        if (strcmp(small, full) == 0) {
            variant = 2;
            return i;
        }
    }
    return -1;
}

// cBodypartManager::GetLegsID(const char *)  (OG 0x0044dec0, 0xae bytes; PS2 0x0028d320)
int cBodypartManager::GetLegsID(const char *name)
{
    char full[64];
    char small[64];

    snprintf(full, std::size(full), "%s legs", name);
    for (int i = 0; i < m_numLegs; i++) {
        GetSmallerName(small, m_legs[i].m_name);
        if (strcmp(small, full) == 0)
            return i;
    }
    return -1;
}

// cBodypartManager::GetCharacterInfo(const char *, sCharacterInfo &)  (OG 0x0044df70, 0x67 bytes; PS2 0x0028d400) -- all
// four part ids of a character. Only the default torso set goes with a separate face and legs.
void cBodypartManager::GetCharacterInfo(const char *name, sCharacterInfo &info)
{
    int variant;

    info.head = GetHeadID(name, variant);
    info.torso = GetTorsoID(name, variant);
    if (variant == 0) {
        info.legs = GetLegsID(name);
        info.face = info.head;
    } else if (variant == 1) {
        info.face = -1;
    } else {
        info.face = -2;
    }
}

// The shared renderer singleton (@0x00549dfc). CacheFace's texture load/unload used to go through a local
// cBPRenderer view, which minted duplicate mangled names for cRenderer::LoadTexture/UnloadTexture; it now
// calls the real class (alias collapse 2026-07-30).
#include "Renderer.h"   // cRenderer spine -- LoadTexture 0x004c0b70 / UnloadTexture 0x004c0ee0 + gpRenderer

// cBodypartManager::CacheFace(int set, int slot, int flag)  (OG 0x0044e190, 0x7b bytes) — for face record
// `set*rowStride(@+0x474) + slot`: if flag, load its texture (LoadTexture on the record @faces(@+0x478)+idx*0x84)
// and store the handle @+0x80; else unload the stored handle. Called cross-TU by cGameManager.
void cBodypartManager::CacheFace(int set, int slot, int flag)
{
    int idx = m_facesPerRow * set + slot;
    if (flag != 0) {
        int tex = gpRenderer->LoadTexture(m_faces[idx].m_name.name, 0, -1, 1, 1);
        m_faces[idx].m_texture = tex;
    } else {
        gpRenderer->UnloadTexture(m_faces[idx].m_texture, 1);
    }
}

// cBodypartManager::CacheLegs(int idx, int flag)  (OG 0x0044dfe0, 0x72 bytes, `ret 8` at 0x0044e04f then
// FOURTEEN `90`) -- the same load/unload pair as CacheFace above, one tier simpler: the legs array @+0x46c
// is indexed DIRECTLY by `idx` (no row-stride multiply), same 0x84 record, same handle @+0x80, same
// LoadTexture(name,0,-1,1,1) / UnloadTexture(handle,1).
//
// **WHICH ARGUMENT IS WHICH IS DECIDED BY WHERE ESP WAS WHEN EACH WAS READ.** The OG reads `[esp+8]`
// TWICE and they are DIFFERENT VARIABLES: the first read is at the very first instruction, before any
// push, so it is arg2 (the flag it branches on); the second is after `push edi`, so the same displacement
// now names arg1 (the index). Reading those two as one re-read value would invert the signature.
void cBodypartManager::CacheLegs(int idx, int flag)
{
    if (flag != 0) {
        int tex = gpRenderer->LoadTexture(m_legs[idx].m_name.name, 0, -1, 1, 1);
        m_legs[idx].m_texture = tex;
    } else {
        gpRenderer->UnloadTexture(m_legs[idx].m_texture, 1);
    }
}

// cBodypartManager::CacheTorso(int idx, int which, int flag)  (OG 0x0044e060, 0x124 bytes, `ret 0xc` at
// 0x0044e181 then TWELVE `90`, with CacheFace starting at 0x0044e190) -- the third and widest member of
// the Cache family: same 0x84 record and same handle @+0x80, but `which` picks one of THREE torso arrays.
// 1 -> @+0x488, 2 -> @+0x498, anything else -> @+0x464, which confirms the header's "+0x464 torso(default)".
//
// **THE TWO PATHS HAVE DIFFERENT SHAPES AND THAT IS SOURCE, NOT SCHEDULING.** The load path TAIL-DUPLICATES:
// each of the three arms computes its own offset, makes its own LoadTexture call and has its OWN `ret 0xc`.
// The unload path CONVERGES: the three arms select nothing but the base pointer, then fall into ONE shared
// load-handle / UnloadTexture / return tail at 0x0044e16c.
//
// **THE FRAME SHIFTS THREE TIMES HERE (the CacheLegs lever, thrice).** `[esp+0xc]` is read at entry with no
// pushes (arg3, the flag), again after `push esi` (arg2, `which`), and again after `push edi` (arg1, `idx`)
// -- three reads of ONE displacement naming THREE DIFFERENT ARGUMENTS. The unload arm for `which == 1` then
// reads `[esp+0x10]` because a `push eax` precedes it; MSVC pushes the mode through EAX there because the
// `cmp eax,1` already proved EAX holds 1.
void cBodypartManager::CacheTorso(int idx, int which, int flag)
{
    if (flag != 0) {
        if (which == 1) {
            int tex = gpRenderer->LoadTexture(m_torsos1[idx].m_name.name, 0, -1, 1, 1);
            m_torsos1[idx].m_texture = tex;
        } else if (which == 2) {
            int tex = gpRenderer->LoadTexture(m_torsos2[idx].m_name.name, 0, -1, 1, 1);
            m_torsos2[idx].m_texture = tex;
        } else {
            int tex = gpRenderer->LoadTexture(m_torsos[idx].m_name.name, 0, -1, 1, 1);
            m_torsos[idx].m_texture = tex;
        }
    } else {
        if (which == 1)
            gpRenderer->UnloadTexture(m_torsos1[idx].m_texture, 1);
        else if (which == 2)
            gpRenderer->UnloadTexture(m_torsos2[idx].m_texture, 1);
        else
            gpRenderer->UnloadTexture(m_torsos[idx].m_texture, 1);
    }
}

// Of n parts the menus need the last nine. Port: all, if one can choose the people of the story.
static int FirstCached(int n)
{
    return cGameManager::HasRestoredContent() ? 0 : n - 9;
}

// cBodypartManager::CacheAllTheThingsThatNeedCaching()  (OG 0x0044e210, 0x7e bytes; PS2 0x0028d7b0) -- load the flagged
// head models and the textures of the last nine torsos, legs and faces (expressions 0, 1 and 6).
void cBodypartManager::CacheAllTheThingsThatNeedCaching()
{
    int i, n;

    CacheAllHeadsThatNeedIt();
    n = m_numTorsos;
    for (i = FirstCached(n); i < n; i++)
        CacheTorso(i, 0, 1);
    n = m_numLegs;
    for (i = FirstCached(n); i < n; i++)
        CacheLegs(i, 1);
    n = m_numFaceRows;
    for (i = FirstCached(n); i < n; i++) {
        CacheFace(i, 0, 1);
        CacheFace(i, 1, 1);
        CacheFace(i, 6, 1);
    }
}

// cBodypartManager::TrashAllTheThingsThatNeedTrashing()  (OG 0x0044e290, 0x89 bytes; PS2 0x0028d9e0) -- the exact
// reverse of CacheAllTheThingsThatNeedCaching.
void cBodypartManager::TrashAllTheThingsThatNeedTrashing()
{
    int i, n;

    n = m_numFaceRows;
    for (i = n - 1; i >= FirstCached(n); i--) {
        CacheFace(i, 6, 0);
        CacheFace(i, 1, 0);
        CacheFace(i, 0, 0);
    }
    n = m_numLegs;
    for (i = n - 1; i >= FirstCached(n); i--)
        CacheLegs(i, 0);
    n = m_numTorsos;
    for (i = n - 1; i >= FirstCached(n); i--)
        CacheTorso(i, 0, 0);
    ClearHeadCache();
}

// PS2 0x0028dbd0
cBodypartManager::~cBodypartManager()
{
}
