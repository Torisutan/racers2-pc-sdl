// ===========================================================================
// reconstructed-BrickBuilder-draft.cpp.draft   -- DRAFT, NOT SOURCE
// Assembled 2026-10-17 by rec1 (read-only evidence agent) after the
// src/brick/BrickBuilder.cpp truncation incident (0 bytes since 02:53:32).
//
// THIS FILE IS NOT AUTHORITATIVE. It is a reconstruction scaffold for the
// lock-holder implementer, ordered by ASCENDING PC ADDRESS (the original file
// was NOT address-ordered -- see the notes file, section "original file order").
//
// MARKER LEGEND (read every one before you compile):
//   [VERBATIM]    body recovered character-for-character from surviving
//                 transcript fragments. Trust the text, still verify the bytes.
//   [SPLICE]      two fragments join mid-line; the join is byte-exact but the
//                 two halves came from separate transcript chunks.
//   [DRAFT]       body appears in transcripts but is not proven to be the
//                 final banked text (row is REIMPLEMENTED, i.e. a floor, no golden).
//   [STUB]        no surviving body. Signature only + TODO. WILL NOT COMPILE.
//                 This is intentional -- a stub that fails is honest.
//   [GOLDEN]      the exact target instruction sequence, quoted from the
//                 .match file named in the row header (evidence, not C).
//   #if 0 blocks  a mechanical reading of a golden, NOT recovered source.
//                 Provided only where the instruction sequence is unambiguous.
//                 Treat as a hypothesis to be re-derived, never as authored code.
//
// NOTHING in this draft was re-decompiled from the binary. Every value here
// cites a fragment byte offset, a golden file, or include/BrickBuilder.h.
// ===========================================================================

// ---------------------------------------------------------------------------
// RECOVERED FILE PREAMBLE  (fragment at abs_off 955861 = corpus frag 276, and
// its duplicate at abs_off 958033 = frag 277; the transcript tool also printed
// the line count "1023" -- the file was 1023 lines when that read happened)
// ---------------------------------------------------------------------------
// BrickBuilder.cpp - cBrickManager grid/brick helpers (PC reconstruction).
// PS2 oracle: Brick Builder.cpp. See include/BrickBuilder.h for layout/anchors. Backend: base /O2.

#include "BrickBuilder.h"
#include "LegoBrickUtils.h" // cLegoBrickUtils::DestroyALegoBrick
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys()->GetMemoryHigh / FreeMemory
#include "Maths.h"          // Vector (cLegoBrickObject::MoveThisBrick delta) -- MoveSelectedBrick
#include "FloatToInt.h"      // FloatToInt -- the round-to-nearest float->int the OG fistp sites use (approved helper)
#include "UniqueBlocks.h"   // cLegoUniqueBlocks::FindSeatPosition (0x00405cf0) -- GetCurrentChassisSeatPos
#include "FileName.h"
#include "FileRecord.h"      // LoadInCarCreationData
#include <float.h>
#include <string.h>
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "WheelData.h"          // WheelData[41] @0x00570e08
#include "GameControl.h"        // gTheGameManager
#include "Secondaries.h"        // cSecondaryManager::m_carBuilder
#include "CarBuilderManager.h"  // GetChassisIndexFromChassisName 0x0046a200
#include "LegoCar.h"            // gLegoWheelModelFileNames

// The brick list of each world, its list of special bricks, and the list used in every world.
sFileName UniqueBrickNamesWorldSpecific[5] = {   // 0x00553140
    sFileName("game data\\objects\\bricks\\UniqueBricksSandy.txt"),
    sFileName("game data\\objects\\bricks\\UniqueBricksArctic.txt"),
    sFileName("game data\\objects\\bricks\\UniqueBricksAdventure.txt"),
    sFileName("game data\\objects\\bricks\\UniqueBricksMars.txt"),
    sFileName("game data\\objects\\bricks\\UniqueBricksCarCraze.txt")
};
static sFileName UniqueBrickNamesWorldSpecificSpecial[5] = {   // 0x005533c0
    sFileName("game data\\objects\\bricks\\UniqueBricksSpecialSandy.txt"),
    sFileName("game data\\objects\\bricks\\UniqueBricksSpecialArctic.txt"),
    sFileName("game data\\objects\\bricks\\UniqueBricksSpecialAdventure.txt"),
    sFileName("game data\\objects\\bricks\\UniqueBricksSpecialMars.txt"),
    sFileName("game data\\objects\\bricks\\UniqueBricksSpecialCarCraze.txt")
};
sFileName UniqueBrickNamesGeneric("game data\\objects\\bricks\\UniqueBricksGeneric.txt");   // 0x005537e8

// TODO(inc): the original file also pulled in these, at a point AFTER line 671
// (grep hit at line 701), i.e. mid-file. Restore at the same point, not the top:
//   #include "Secondaries.h"   // g_secondaryManager @0x00554470 (owns the feedback objects at +0x154)
// TODO(inc): StoreOutCarCreationData uses an open/Write/CloseFile object at
// file scope (lines 905-907) and String24 / sDirectoryName / cGeneralStatic /
// sInitGeneralStatic. The exact headers used for the file object are NOT in the
// surviving evidence -- do not guess them. See notes, "includes the draft needs".

// cBrickManager::InitialiseObject()  (OG 0x004011b0, 0x252 bytes; PS2 0x002bdad0, vtable slot 4) -- read in the bricks
// of every world in the mask, make the 36 bricks and the wheel objects (four for each wheel model, hidden), then the
// collision grid. The wheel part is the one of cCarDisplay::Initialise 0x0046a2e0.
void cBrickManager::InitialiseObject()
{
    uniqueBlocks = gTheGameManager.m_secondaryMgr->m_uniqueBlocks;
    int i;
    for (i = 0; i < 5; i++) {
        if (worldMask & (1 << i))
            uniqueBlocks->SetWorldMask(i, UniqueBrickNamesGeneric, UniqueBrickNamesWorldSpecific[i],
                                       cGameManager::HasRestoredContent() ? UniqueBrickNamesWorldSpecificSpecial[i] : sFileName(""));
    }

    numActiveBricks = 0;
    brickListCount = 0;
    currentBrickIndex = -1;
    currentBrick = 0;
    fadingBrickIdx = -1;
    field_19c = 0;
    brickList = (cLegoBrickObject **)cMemorySystem::GetMemorySys()->GetMemoryHigh(36 * sizeof(cLegoBrickObject *), "lego brick array in brickmanager");
    field_1a4 = 0;
    for (i = 0; i < 36; i++)
        brickList[brickListCount++] = cLegoBrickUtils::CreateALegoBrick();

    sInitGeneralStatic init(sInitCObject(0xe),
                            sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f),
                                             0.0f, 0.0f, 0),
                            gLegoWheelModelFileNames[0]);
    for (i = 0; i < 9; i++) {
        init.modelFile = gLegoWheelModelFileNames[i];
        for (int j = 0; j < 4; j++) {
            wheelObjects[i][j] = new cGeneralStatic(9, &init);
            wheelObjects[i][j]->InitialiseObject();
            wheelObjects[i][j]->m_State.SetFlag22(1);
        }
    }
    InitialiseGrid();
    cObject::InitialiseObject();
}

// ===========================================================================
// ROW 0x00401410  size 0xe  state DONE
//   ps2_name : (eObjType::eObjType(int) -- PC-only out-of-line copy; LR2.MAP carries no standalone symbol)
//   golden   : src/brick/goldens/__0eObjType__QAE_H_Z.match
// ===========================================================================
// [VERBATIM] body + its 11-line authored comment, corpus frag 276 (abs_off 955861)
// and its duplicate frag 277 (abs_off 958033). Homing note is part of the body's
// justification -- keep it: the definition belongs in THIS compiland because under
// /Gy- the address says this TU emitted it.
//
// eObjType::eObjType(int)  (OG 0x00401410, 0xe bytes, ends 0x0040141e then TWO `90`) -- the cObject type
// tag's ctor: id = category << 8.
//
// **HOMED HERE BY ADDRESS, NOT BY TOPIC.** include/Object.h has declared this ctor since the class was
// modelled and every consumer calls it, but nothing ever DEFINED it, so 0x00401410 stayed unrowed while a
// dozen banked TUs relied on the reloc. It sits immediately before cBrickManager::ShutDownObject
// (0x00401420, this file), and this TU is the first to instantiate the tag -- under /Gy- the definition
// lands in the emitting compiland, which is what the address says happened. No header change: the
// declaration was already there.
//
// `mov eax,ecx` then every store through eax is the ctor shape -- a ctor returns `this` in eax. `ret 4`.
eObjType::eObjType(int category)
{
    id = category << 8;
}

// cBrickManager::ShutDownObject()  (OG 0x00401420, 0x6c bytes; PS2 0x002bdf40, vtable slot 7) -- run the cObject
// base teardown and release the collision grid, then walk the 9x4 wheelObjects backwards, shutting each brick object
// down and deleting it; destroy the 36 owned bricks of brickList backwards and free the list.
void cBrickManager::ShutDownObject()
{
    cObject::ShutDownObject();
    ShutDownGrid();
    int i;
    for (i = 8; i >= 0; i--) {
        for (int j = 3; j >= 0; j--) {
            wheelObjects[i][j]->ShutDownObject();
            delete wheelObjects[i][j];
        }
    }
    for (i = 35; i >= 0; i--)
        cLegoBrickUtils::DestroyALegoBrick(brickList[i]);
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(brickList);
}

// ===========================================================================
// ROW 0x00401490  size 0x222  state REIMPLEMENTED
//   ps2_name : cBrickManager::Update(float,sEdgeControlData&)  [PS2 0x2be020, vtable slot 6]
//   golden   : (none)
//   only the NAME survives (obj-label list + LR2.MAP dumps); no body, no comment block
// ===========================================================================
#include "GameControl.h"       // gTheGameManager.m_secondaryMgr
#include "Secondaries.h"       // cSecondaryManager::m_sounds
#include "EdgeControlData.h"
#include "SoundEffect.h"

// cBrickManager::Update(float, sEdgeControlData&)  (OG 0x00401490, 0x222; PS2 0x2be020) -- move the selected brick one
// cell with the analog edges or turn it with the buttons, let FindBestGridPos settle it, restart its wireframe effect
// and play the front-end sound that fits (2 = refused, 1 = turned, 3 = moved).
void cBrickManager::Update(float /*dt*/, struct sEdgeControlData &edge)
{
    if (currentBrickIndex < 0 || currentBrickIndex == fadingBrickIdx)
        return;

    int dx = 0;
    int dz = 0;
    int rot = 0;
    if (edge.analogEdge) {
        if (edge.analogEdge & 1)
            dz = -1;
        else if (edge.analogEdge & 2)
            dz = 1;
        if (edge.analogEdge & 4)
            dx = -1;
        else if (edge.analogEdge & 8)
            dx = 1;
    } else if (edge.buttonEdge & 0x120) {
        rot = 1;
    } else if (edge.buttonEdge & 0x90) {
        rot = 3;
    }
    if ((rot | dz | dx) == 0)
        return;

    sBCDGridVector old = brickGrid[currentBrickIndex];
    sBCDGridVector pos = old;
    if (dz | dx) {
        int x = pos.x + dx;
        int z = pos.z + dz;
        if (x >= 0 && z >= 0 && x < dims.x && z < dims.z) {
            pos.x = (unsigned char)x;
            pos.z = (unsigned char)z;
        }
    }
    int rotation = currentBrick->m_rotation + rot;
    if (rotation >= 4)
        rotation -= 4;
    int id = currentBrick->m_uniqueId;

    int sound = 2;
    int score = FindBestGridPos(id, rotation, pos, 0);
    if (score >= 2) {
        dx = pos.x - old.x;
        int dy = pos.y - old.y;
        dz = pos.z - old.z;
        MoveSelectedBrick(dx, dy, dz);
        if (rot) {
            sound = 1;
            RotateSelectedBrick(rot);
        }
        if (dz | dx)
            sound = 3;
        if (rot | dz | dx) {
            sBCDGridVector place = pos;
            rotation = currentBrick->m_rotation;
            id = currentBrick->m_uniqueId;
            score = FindBestGridPos(id, rotation, place, 1);
            Vector world;
            GetWorldPosFromGridPos(world, place);
            currentBrick->SetNewWireframeEffectPos(*currentBrick->GetPosition(), world, score == 4);
        }
    }
    if (sound != -1) {
        cSoundEffect *effect = gTheGameManager.m_secondaryMgr->m_sounds[sound];
        if (effect != 0)
            effect->StartSound();
    }
}

// ===========================================================================
// ROW 0x004016c0  size 0x168  state REIMPLEMENTED
//   ps2_name : cBrickManager::ChangeBrickToNewUniqueBlock(int,int)  [PS2 0x2be300]
//   golden   : (none)
// ===========================================================================
// Give the selected brick the model of block `id` in the given rotation and move it to that model's own offset.
// Refused (0) when the block is out of range or not loaded, when the settled brick would become anything but a
// chassis (block type 0), and when any other brick would become one.
int cBrickManager::ChangeBrickToNewUniqueBlock(int id, int rotation)
{
    if (id >= uniqueBlocks->m_numModelBlocks)
        return 0;
    if (!uniqueBlocks->IsBlockActive(id))
        return 0;

    cLegoBrickObject *brick = currentBrick;
    cModel *model = uniqueBlocks->GetUniqueModel(id, rotation);
    if (brick == field_19c) {
        if (uniqueBlocks->m_blocks[id].type != 0)
            return 0;
    } else {
        if (uniqueBlocks->m_blocks[id].type == 0)
            return 0;
    }

    brick->ChangeBrickModel(id, rotation, model);
    Vector offset = brick->m_wireframePos;
    offset *= -1.0f;
    brick->MoveThisBrick(offset);
    offset = uniqueBlocks->m_blocks[id].rot[rotation].seatOffset;
    brick->MoveThisBrick(offset);
    brick->m_wireframePos = offset;
    return 1;
}

// ===========================================================================
// ROW 0x00401830  size 0x343  state IDENTIFIED
//   ps2_name : cBrickManager::ActivateANewBrick(int,int)  [PS2 0x2be4e0]
//   golden   : (none)
//   NEVER IMPLEMENTED -- absent from the compiled-obj label list, so it was declared-only in the lost file
// ===========================================================================
// WRITTEN 2026-12-20 (fresh Tier-2 run from the OG slice + PS2 twin; the "declared-only" note above was about
// the earlier reconstruction's obj, not the retail one, which holds this body between its two neighbours).
// cBrickManager::ActivateANewBrick(int id, int rotation)  (OG 0x00401830, 0x343; PS2 0x002be4e0) -- take the
// first idle brick off the list, make it the selected one and activate it. A CHASSIS block (type 0, the
// gBrickDirNames[0] directory) also becomes the settled brick, and the 9x4 wheel grid is put to sleep and
// then -- for chassis that have wheels (WheelData kind <= 8) -- the four wheels of that chassis' kind are
// placed at the corners of its wheel base (kinds 2..8 use one corner order, the others the mirrored one),
// odd wheels unturned and even ones flipped 180 degrees about Y, and woken. Finally the brick is given the
// requested block, or the next one that fits, wrapping round the block list, for up to 100 tries.
// Returns 0 only when every brick on the list is already active.
int cBrickManager::ActivateANewBrick(int id, int rotation)
{
    cLegoBrickObject **brick = brickList;
    for (int i = 0; i < brickListCount; i++, brick++) {
        if ((*brick)->m_stateFlags & 0x10)
            continue;

        if (currentBrickIndex > -1)
            currentBrick->DeselectBrick();
        currentBrickIndex = i;
        currentBrick = brickList[i];
        currentBrick->Activate();

        if (uniqueBlocks->m_blocks[id].type == 0) {
            fadingBrickIdx = currentBrickIndex;
            field_19c = currentBrick;

            int type;
            sFileName name = *(sFileName *)uniqueBlocks->GetName(id, type);
            cCarBuilderManager *carBuilder = gTheGameManager.m_secondaryMgr->m_carBuilder;
            sWheelData *wheels = &WheelData[carBuilder->GetChassisIndexFromChassisName(name.name)];
            Vector offset = uniqueBlocks->m_blocks[id].rot[rotation].seatOffset;

            int j, k;
            for (j = 0; j < 9; j++) {
                for (k = 0; k < 4; k++) {
                    cGeneralStatic *wheel = wheelObjects[j][k];
                    wheel->m_State.SetSleepingRender(1);
                }
            }

            if (wheels->m_kind <= 8) {
                Quaternion flipped(Vector(0.0f, 1.0f, 0.0f), 0.0f);
                Quaternion straight(Vector(0.0f, 0.0f, 0.0f), 1.0f);
                for (k = 0; k < 4; k++) {
                    Vector pos;
                    wheels->GetWheelOffset(k, pos);
                    pos += gridPos;
                    pos += offset;

                    cGeneralStatic *wheel = wheelObjects[wheels->m_kind][k];
                    wheel->SetPosition(pos);
                    if (k & 1)
                        wheel->SetOrientation(straight);
                    else
                        wheel->SetOrientation(flipped);

                    wheel->m_State.SetSleepingRender(0);
                }
            }
        }

        int tries = 0;
        while (tries <= 100 && !ChangeBrickToNewUniqueBlock(id, rotation)) {
            id++;
            tries++;
            if (id >= uniqueBlocks->m_numModelBlocks)
                id = 0;
        }
        numActiveBricks++;
        return 1;
    }
    return 0;
}

// ===========================================================================
// ROW 0x00401b80  size 0x41  state DONE
//   ps2_name : cBrickManager::DeselectCurrentBrick()  [PS2 0x2bea90]
//   golden   : src/brick/goldens/cBrickManager.DeselectCurrentBrick.match
// ===========================================================================
// Authored comment [VERBATIM] (corpus frag 280 abs_off 961849):
// cBrickManager::DeselectCurrentBrick()  (OG 0x00401b80, 0x41 bytes; PS2 0x2bea90) -- if a brick is selected
// (@+0x100 >= 0): end its fade wireframe effect (unless it is the fading brick @+0x198), deselect it, and clear
// the selection (@+0x100 = -1, @+0x104 = 0). Body-confirmed == PS2.
// [GOLDEN] cBrickManager.DeselectCurrentBrick.match (#match-v2, 14 instructions):
//   push esi | mov esi,ecx | mov eax,[esi+256] | test eax,eax | jl # |
//   cmp eax,[esi+408] | jz # | mov ecx,[esi+260] | call # | mov ecx,[esi+260] |
//   call # | mov dword ptr [esi+256],# | mov dword ptr [esi+260],# | pop esi | ret
//   (the two call targets resolve to 0x00403f90 and 0x00403db0 -- status.json banks those as
//    cLegoBrickObject::EndFadingWireframeEffect and cLegoBrickObject::DeselectBrick, both DONE.)
// ENABLED + MEASURED 2026-10-17 by the lock holder: re-derived from the v2 golden (bytes AND exact
// operands), NOT recovered source. Verified byte-identical with match_function_2 (no --bless: goldens are
// the target). The two separate `mov ecx,[esi+260]` loads are what force the two separate casts below --
// one cached receiver local would emit ONE load and diverge.
void cBrickManager::DeselectCurrentBrick()
{
    if (currentBrickIndex >= 0) {
        if (currentBrickIndex != fadingBrickIdx)
            currentBrick->EndFadingWireframeEffect();
        currentBrick->DeselectBrick();
        currentBrickIndex = -1;
        currentBrick = 0;
    }
}

// cBrickManager::DeactivateCurrentBrick()  (OG 0x00401bd0, 0xd8 bytes; PS2 0x002beae0) -- take the selected brick out
// of play and select the previous one that is left. The settled brick can only be taken when it is the last one; its
// wheels are hidden with it. Returns 0 when nothing was deactivated.
int cBrickManager::DeactivateCurrentBrick()
{
    int index = currentBrickIndex;
    if (index < 0)
        return 0;
    if (index != fadingBrickIdx)
        currentBrick->EndFadingWireframeEffect();
    if (index == fadingBrickIdx) {
        if (numActiveBricks != 1)
            return 0;
        fadingBrickIdx = -1;
        field_19c = 0;
        for (int i = 0; i < 9; i++)
            for (int j = 0; j < 4; j++)
                wheelObjects[i][j]->m_State.SetSleepingRender(1);
    }
    brickList[index]->Deactivate();
    numActiveBricks--;
    if (numActiveBricks == 0) {
        currentBrickIndex = -1;
        currentBrick = 0;
        return 1;
    }
    CycleThruActiveBricks(-1);
    return 1;
}

// ===========================================================================
// ROW 0x00401cb0  size 0xfa  state REIMPLEMENTED
//   ps2_name : cBrickManager::CycleThruActiveBricks(int)  [PS2 0x2bec40]
//   golden   : (none)
// ===========================================================================
// Authored comment [VERBATIM] (corpus frag 283 abs_off 965214):
// cBrickManager::CycleThruActiveBricks(int)  (OG 0x00401cb0, 0xfa bytes; PS2 0x002bec40) -- step the
// selected brick forward/backward by `dir`, skipping any brick that is not selectable (flag bit 4 clear
// @brick+0xb4, or a positive count @brick+0xdc), wrapping at both ends against the slot count @+0x64.
// The previously selected brick is deselected first (and its wireframe fade ended unless it IS the
// fading brick). Once landed: if the new brick's type has no entry @(+0x1a0)[type*0x13c + 0x284] it
// simply becomes the fading brick, otherwise the fade is restarted from the brick's world position
// (embedded sub-object @brick+0x58, vtable slot 5). Finally the new brick is selected.
// Body-confirmed vs PS2 0x2bec40 (which calls SelectBrick ONCE after the if/else; MSVC tail-duplicates it).
// [VERBATIM] body -- corpus frag 284 abs_off 966241. Keep the inline warning: it is a measured result.
void cBrickManager::CycleThruActiveBricks(int dir)
{
    if (numActiveBricks == 0)
        return;

    int idx = currentBrickIndex;
    // `> -1`, NOT `>= 0`: the OG emits `cmp esi,-1 / jle`; `>= 0` emits `test esi,esi / jl`.
    if (idx > -1) {
        currentBrick->DeselectBrick();
        if (idx != fadingBrickIdx)
            currentBrick->EndFadingWireframeEffect();
    }

    while (1) {
        idx += dir;
        if (idx >= brickListCount)
            idx = 0;
        else if (idx < 0)
            idx = brickListCount - 1;
        currentBrick = brickList[idx];
        if ((currentBrick->m_stateFlags & 0x10) && currentBrick->m_coveredCount <= 0)
            break;
    }

    currentBrickIndex = idx;
    if (uniqueBlocks->m_blocks[currentBrick->m_uniqueId].type == 0) {
        fadingBrickIdx = currentBrickIndex;
        field_19c = currentBrick;
    } else {
        Vector pos = *currentBrick->GetPosition();
        currentBrick->StartFadingWireframeEffect(pos, pos, 1);
    }
    currentBrick->SelectBrick();
}

// ===========================================================================
// ROW 0x00401db0  size 0x50  state DONE
//   ps2_name : (ApplyBrickPosition -- name is OURS; no LR2.MAP row, PS2 inlined it into PositionCurrentBrickInBestPos)
//   golden   : src/brick/goldens/_ApplyBrickPosition_cBrickManager__QAEXPAXH_Z.match
// ===========================================================================
// Authored comment [VERBATIM, 19 lines] -- corpus frag 213 abs_off 715905. This is the
// strongest surviving evidence for the row; it carries the size re-derivation and both shape
// constraints, so reproduce it in the file. (Its signature line says `const Vector&`; the
// BANKED signature -- obj label + golden filename + include/BrickBuilder.h -- is
// `void ApplyBrickPosition(void *pos, int alsoMove)`. The comment text is 1 revision older.)
// cBrickManager::ApplyBrickPosition(const Vector&, int)  (OG 0x00401db0, 0x50) -- NAME IS OURS.
// Push a world position into the currently-selected brick: bail if nothing is selected (@+0x100 < 0);
// otherwise position the brick object (@+0x104) at `pos`, optionally re-apply its own stored offset
// (@brick+0xb8) via cLegoBrickObject::MoveThisBrick when `alsoMove` is set, and finally hand `pos` plus the
// brick's own grid-slot record (@this+0x70 + idx*4) to the grid updater at 0x00402770.
//
// **THE NAME IS OURS AND BOTH SEARCHES FAILED.** LR2.MAP's Brick Builder.cpp (34 rows) has NO row between
// CycleThruActiveBricks and MoveSelectedBrick(int,int,int) -- exactly this address's slot -- and the PC
// order matches the oracle on BOTH sides (CycleThruActiveBricks 0x00401cb0, MoveSelectedBrick 0x00401e00).
// The address-less route is empty too: all 35 cBrickManager entries in tools/ps2_symbols.json carry
// addresses. Its ONLY caller image-wide is 0x004022b8, inside the still-unrowed function beginning at
// 0x00402220 -- PositionCurrentBrickInBestPos by oracle order -- so the PS2 inlined this there.
//
// SIZE 0x50 RE-DERIVED: `c2 08 00` at 0x00401dfd, and the next function (MoveSelectedBrick) begins
// immediately at 0x00401e00 with NO padding.
//
// TWO SHAPE POINTS: (1) the brick pointer is loaded ONCE inside the `alsoMove` block and serves as both the
// receiver and the base of the `+0xb8` argument -- writing two separate reads would emit two loads.
// (2) the selected index is RE-READ from +0x100 for the final call rather than reusing the guard's value.
// [GOLDEN] _ApplyBrickPosition_cBrickManager__QAEXPAXH_Z.match (#match-v2, 26 instructions):
//   push esi | mov esi,ecx | mov eax,[esi+256] | test eax,eax | jl # | mov ecx,[esi+260] | push edi |
//   mov edi,dword ptr [esp+12] | push edi | call # | mov eax,dword ptr [esp+16] | test eax,eax | jz # |
//   mov ecx,[esi+260] | lea eax,[ecx+184] | push eax | call # | mov ecx,[esi+256] | lea edx,[esi+ecx*4+112] |
//   mov ecx,esi | push edx | push edi | call # | pop edi | pop esi | ret 8
//   Resolved targets of the three calls (rel32 is post-relocation in a v2 golden):
//     0x00403850 cLegoBrickObject::PositionThisBrick(Vector&)        [IDENTIFIED]
//     0x004037f0 cLegoBrickObject::MoveThisBrick(Vector&)            [IDENTIFIED]
//     0x00402770 cBrickManager::GetGridPosFromWorldPos(const Vector&,sBCDGridVector&)  [IDENTIFIED]
// DERIVED-BY-BYTES 2026-10-17 by the lock holder: the three masked calls in the golden resolve by
// rel32 to 0x00403850, 0x004037f0 and 0x00402770 (see the [GOLDEN] block above); both
// callees on the brick are now declared in include/LegoBricks.h and the grid helper in
// include/BrickBuilder.h. The body below is the shape the bytes force, and it is now MATCHED.
void cBrickManager::ApplyBrickPosition(void *pos, int alsoMove)
{
    if (currentBrickIndex >= 0) {
        currentBrick->PositionThisBrick(*(Vector *)pos);
        if (alsoMove) {
            cLegoBrickObject *b = (cLegoBrickObject *)currentBrick;
            b->MoveThisBrick(b->m_wireframePos);                 // +0xb8
        }
        GetGridPosFromWorldPos(*(Vector *)pos, brickGrid[currentBrickIndex]);   // +0x70 + idx*4
    }
}

// ===========================================================================
// ROW 0x00401e00  size 0x8c  state DONE
//   ps2_name : cBrickManager::MoveSelectedBrick(int,int,int)  [PS2 0x2beda0]
//   golden   : src/brick/goldens/cBrickManager.MoveSelectedBrick.match
// ===========================================================================
// Authored comment [VERBATIM] (corpus frag 214 abs_off 717614):
// cBrickManager::MoveSelectedBrick(int, int, int)  (OG 0x00401e00, 0x8c bytes; PS2 0x2beda0) -- nudge the
// currently-selected brick by (dx,dy,dz) grid steps: skip if none selected (@+0x100 < 0) or it is the fading
// brick (@+0x198). Move the brick object (@+0x104) by (dx,dy,dz)*gridScale (@+0x58 X/Z, @+0x5c Y), then bump
// the brick's stored grid voxel coord (bytes @+0x70/+0x71/+0x72, per-brick stride 4). Body-confirmed == PS2.
// [SPLICE] body: first half corpus frag 278 abs_off 960314, second half frag 279 abs_off 960775
// (and independently again in frag 286 abs_off 971285). The break is mid-expression:
// 278 ends `((cLegoBrickObject *)*(` and 279 begins `**)((char *)this + 0x104))->MoveThisBrick(...)` --
// an exact byte join.
void cBrickManager::MoveSelectedBrick(int dx, int dy, int dz)
{
    int idx = currentBrickIndex;
    if (idx >= 0 && idx != fadingBrickIdx) {
        Vector delta;
        delta.x = (float)dx * gridStepXZ;
        delta.y = (float)dy * gridStepY;
        delta.z = (float)dz * gridStepXZ;
        currentBrick->MoveThisBrick(delta);
        int i = currentBrickIndex;
        unsigned newY = (unsigned int)(brickGrid[i].y + dy);
        unsigned newZ = (unsigned int)(brickGrid[i].z + dz);
        brickGrid[i].x = (unsigned char)(brickGrid[i].x + dx);
        brickGrid[currentBrickIndex].y = (unsigned char)newY;
        brickGrid[currentBrickIndex].z = (unsigned char)newZ;
    }
}

// ===========================================================================
// ROW 0x00401e90  size 0x43  state DONE
//   ps2_name : cBrickManager::RotateSelectedBrick(int)  [PS2 0x2bee90]
//   golden   : src/brick/goldens/cBrickManager.RotateSelectedBrick.match
// ===========================================================================
// Authored comment [VERBATIM] (corpus frag 279 abs_off 960775, dup 286 abs_off 971285):
// cBrickManager::RotateSelectedBrick(int)  (OG 0x00401e90, 0x43 bytes; PS2 0x2bee90) -- rotate the selected
// brick by `delta` quarter-turns: skip if none selected (@+0x100 < 0) or it is the fading brick (@+0x198).
// Add delta to the brick's current rotation (@brick+0xd0), wrap to [0,3], then rebuild it at that rotation via
// ChangeBrickToNewUniqueBlock(uniqueId @brick+0xcc, rotation). Body-confirmed == PS2.
// [VERBATIM] body -- corpus frag 280 abs_off 961849.
void cBrickManager::RotateSelectedBrick(int delta)
{
    int idx = currentBrickIndex;
    if (idx >= 0 && idx != fadingBrickIdx) {
        cLegoBrickObject *brick = currentBrick;
        int id = brick->m_uniqueId;
        int r = brick->m_rotation + delta;
        if (r < 0)
            r += 4;
        if (r > 3)
            r -= 4;
        ChangeBrickToNewUniqueBlock(id, r);
    }
}

// ===========================================================================
// ROW 0x00401ee0  size 0x93  state REIMPLEMENTED
//   ps2_name : cBrickManager::ClearBrickManager()  [PS2 0x2beef0]
//   golden   : (none)
// ===========================================================================
// Authored comment [VERBATIM, 12 lines] -- corpus frag 281 abs_off 962640. The floor note in it is
// part of the record; keep it.
// cBrickManager::ClearBrickManager()  (OG 0x00401ee0, 0x93 bytes; PS2 0x2beef0) -- reset the brick manager to the
// empty state. Walk the 36-entry brickList (@+0x6c): every brick whose "placed" flag (bit4 @brick+0xb4) is set is
// Deactivated and drops the active count (@+0x68). Then force the collision "active" flag (bit3 @grid-brick+0x8)
// on every brick of the 9x4 grid (@+0x108). Finally ClearGrid and reset selection (@+0x100/104), fading
// (@+0x198/19c) and escape-ready (@+0x49c). Body-confirmed == PS2 ClearBrickManager.
//
// REIMPLEMENTED (51/51, 98.0% skel, 100% CF; base=pack=pack5=sp5). ONE instruction diverges -- the exact
// SIB base/index canonicalization floor already documented on ShutDownObject's brick-destroy loop in this TU:
// the OG addresses the reloaded brick-list entry as `[eax+esi]` (SIB base = the pointer *(this+0x6c), index =
// the byte counter i), whereas MSVC6 canonicalizes our `brickList[i]` to `[esi+eax]` (base = the counter).
// Same effective address; backend-invariant 1-byte ModRM encoding divergence (operand-swap reformulation also
// reproduces it). Behaviorally exact. No golden.
// [SPLICE] body: head corpus frag 282 abs_off 964294 (ends `*(int *)((char *)this + 0x100) = -1;` then
// the fragment cuts at `*(`), tail corpus frag 283 abs_off 965214 (begins `**)((char *)this + 0x104) = 0;`).
// The join is byte-exact; the resulting body ends exactly where the comment says it does.
void cBrickManager::ClearBrickManager()
{
    for (int k = 0; k < 36; k++) {
        if (brickList[k]->m_stateFlags & 0x10) {
            brickList[k]->Deactivate();
            numActiveBricks--;
        }
    }
    // 9 x 4 grid: render-sleep every slot (the inlined cObjectControl::SetSleepingRender(1); PS2 nests 9/4)
    for (int i = 0; i < 9; i++) {
        for (int j = 0; j < 4; j++)
            wheelObjects[i][j]->m_State.SetSleepingRender(1);
    }
    ClearGrid();
    currentBrickIndex = -1;
    currentBrick = 0;
    fadingBrickIdx = -1;
    field_19c = 0;
    escapeReady = 0;
}

// ===========================================================================
// cBrickManager::GetCurrentChassisSeatPos(Vector&, int)  (OG 0x00401f80, 0xc2 bytes; PS2 0x2bf020
// GetCurrentChassisSeatPos__13cBrickManagerFR6Vectori) -- the seat position of the current chassis: the last
// entry of the escape list once that is built, otherwise the settled brick. With addOffset the block record's
// own seat offset is added. The PS2 twin has the same two arms and the same guard on the add.
int cBrickManager::GetCurrentChassisSeatPos(Vector &out, int addOffset)
{
    int block, rotation;
    if (escapeReady) {
        block = escapeList[escapeCount - 1]->m_uniqueId;
        rotation = escapeList[escapeCount - 1]->m_rotation;
    } else {
        if (fadingBrickIdx < 0)
            return 0;
        block = field_19c->m_uniqueId;
        rotation = field_19c->m_rotation;
    }
    int found = uniqueBlocks->FindSeatPosition(block, rotation, out, 0);
    if (addOffset && found) {
        Vector offset = uniqueBlocks->m_blocks[block].rot[rotation].seatOffset;
        out += offset;
    }
    return found;
}

// ===========================================================================
// ROW 0x00402050  size 0x1b  state DONE
//   ps2_name : cBrickManager::GetCurrentBrickUniqueID()  [PS2 0x2bf140]
//   golden   : src/brick/goldens/cBrickManager.GetCurrentBrickUniqueID.match
// ===========================================================================
// [GOLDEN] cBrickManager.GetCurrentBrickUniqueID.match (v1, masked):
//   mov eax,dword ptr [ecx+#] | test eax,eax | jge # | or eax,# | ret |
//   mov eax,dword ptr [ecx+#] | mov eax,dword ptr [eax+#] | ret
// [GOLDEN-BYTES] 8b8100010000 85c0 7d04 83c8ff c3 8b8104010000 8b80cc000000 c3
// DERIVED-BY-BYTES 2026-10-17 by the lock holder from the v1 golden's .bytes sidecar, NOT recovered source:
// every offset below comes from the sidecar (8b 81 00010000 / 85c0 / 7d04 / 83c8ff / c3 /
// 8b 81 04010000 / 8b 80 cc000000 / c3), i.e. [this+0x100] = currentBrickIndex, [this+0x104] =
// currentBrick, [brick+0xcc] = the uniqueID. The +0xcc read is spelled as a raw offset cast so NO layout
// is claimed for the opaque cBrick. MEASURED against the golden, not blessed (goldens are the target).
int cBrickManager::GetCurrentBrickUniqueID()
{
    if (currentBrickIndex < 0)
        return -1;
    return currentBrick->m_uniqueId;   // +0xcc
}

// ===========================================================================
// ROW 0x00402070  size 0x4e  state DONE
//   ps2_name : cBrickManager::InitialiseGrid()  [PS2 0x2bf170]
//   golden   : src/brick/goldens/cBrickManager.InitialiseGrid.match
// ===========================================================================
// [GOLDEN] cBrickManager.InitialiseGrid.match (v1, masked) + [GOLDEN-BYTES] (78 B, matches pc_size exactly):
//   push esi | mov esi,ecx | xor eax,eax | xor ecx,ecx | mov al,[esi+0x546] | mov cl,[esi+0x545] |
//   imul eax,ecx | xor edx,edx | mov dl,[esi+0x544] | imul eax,edx | mov [esi+0x548],eax |
//   call 0x004a3ed0            cMemorySystem::GetMemorySys()               [DONE]
//   mov ecx,[esi+0x548] | push 0x53e1a4 | push ecx | mov ecx,eax |
//   call 0x004a4050            cMemorySystem::GetMemoryHigh(uint,char*)    [DONE]
//   mov ecx,esi | mov [esi+0x54c],eax | call 0x004020c0   (ClearGrid -- rel32 resolves exactly to the next row) |
//   pop esi | ret
//   The pushed 0x53e1a4 is the GetMemory tag "Voxel array for brick builder collision" -- the same
//   literal include/BrickBuilder.h names as this TU's anchor ("ref 0x004020a2 in InitialiseGrid").
//   Offsets 0x544/0x545/0x546 are dims.x/dims.y/dims.z and 0x548/0x54c are gridSize/grid (include/BrickBuilder.h).
// The GetMemoryHigh tag string this row passes to the allocator. ADDRESS-NAMED VIEW: the literal 0x0053e1a4
// is in the golden bytes (`68 a4e15300`) and include/BrickBuilder.h attests its CONTENTS -- "Voxel array for
// brick builder collision" -- which is also how that header anchors this whole TU. Written as the string
// literal the dev wrote (Rule 9: was an address-named extern view); reloc_target_check proves its VALUE.

// DERIVED-BY-BYTES 2026-10-17 by the lock holder from the v1 golden's .bytes sidecar + the resolved
// rel32 targets recorded in the golden comment, NOT recovered source. The imul ORDER is pinned by the
// bytes (al=[+0x546] dims.z, cl=[+0x545] dims.y, dl=[+0x544] dims.x), the store to gridSize happens BEFORE the
// allocator calls, and the third call resolves exactly to the next row (ClearGrid at 0x004020c0).
// Measured against the golden with match_function_2 (no --bless).
void cBrickManager::InitialiseGrid()
{
    gridSize = (unsigned int)dims.z * (unsigned int)dims.y * (unsigned int)dims.x;
    // The allocator handle is taken through a NAMED LOCAL, not nested in the call: nested, VC6 pushes both
    // arguments BEFORE the GetMemorySys() call and reuses the multiply result, so the size is never re-read
    // from +0x548 and the sequence is one instruction short of the golden. Measured 88.4 -> 100.
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    grid = (unsigned char *)ms->GetMemoryHigh(gridSize, "Voxel array for brick builder collision");   // 0x0053e1a4
    ClearGrid();
}

// ===========================================================================
// ROW 0x004020c0  size 0x24  state DONE
//   ps2_name : cBrickManager::ClearGrid()  [PS2 0x2bf1d0]
//   golden   : src/brick/goldens/cBrickManager.ClearGrid.match
// ===========================================================================
// [GOLDEN] cBrickManager.ClearGrid.match (v1, masked) + [GOLDEN-BYTES] (22 B = pc_size):
//   mov edx,[ecx+0x54c] | push esi | mov esi,[ecx+0x548] | xor eax,eax | test esi,esi | jle # |
//   mov byte ptr [edx],0 | mov esi,[ecx+0x548] | inc eax | inc edx | cmp eax,esi | jl # | pop esi | ret
//   The gridSize load appears TWICE (before the loop and inside it) -- the bound is re-read every
//   iteration, which is the tell that must survive the re-derivation.
// DERIVED-BY-BYTES 2026-10-17 by the lock holder from the v1 golden's .bytes sidecar
// (8b914c050000 56 8bb148050000 33c0 85f6 7e0f c60200 8bb148050000 40 42 3bc6 7cf1 5e c3), NOT recovered
// source. Three things the bytes force: grid is loaded BEFORE gridSize; the loop advances a POINTER
// (`inc edx`), not base+index; and the gridSize bound is RE-READ inside the loop every iteration -- which
// is what a plain `i < (int)gridSize` gives, because VC6 must assume the byte store can alias the int.
// Signed compare (`jle` on the entry guard, `jl` in the loop) fixes the bound as `int`.
// STEERED-BY-BYTES 2026-10-17: `*p++ = 0` inside the body puts the POINTER in EAX and the counter in
// EDX (4-instruction REGISTER_ALLOC diff vs the OG). Moving the pointer bump into the increment
// expression -- `for (i = 0; i < (int)gridSize; i++, p++) *p = 0;` -- flips the allocation to the OG's
// (EDX = pointer, EAX = counter) and is now byte-identical. Nine other spellings measured 71.4/92.9.
void cBrickManager::ClearGrid()
{
    unsigned char *p = grid;
    for (int i = 0; i < (int)gridSize; i++, p++)
        *p = 0;
}

// ===========================================================================
// ROW 0x004020f0  size 0x18  state DONE
//   ps2_name : cBrickManager::ShutDownGrid()  [PS2 0x2bf200]
//   golden   : src/brick/goldens/cBrickManager.ShutDownGrid.match
// ===========================================================================
// [GOLDEN] cBrickManager.ShutDownGrid.match (v1: push esi | mov esi,ecx | call # |
//   mov ecx,[esi+#] | push ecx | mov ecx,eax | call # | pop esi | ret)
// [GOLDEN-BYTES] 56 8bf1 e8d81d0a00 8b8e4c050000 51 8bc8 e84a200a00 5e c3
// DERIVED-BY-BYTES 2026-10-17 by the lock holder. The earlier reading of this row mis-added BOTH
// rel32s (it named 0x004aced0 and 0x004a4350, neither of which is a rowed address). Corrected
// arithmetic against the retail image: 0x004020f8 + 0x000a1dd8 = 0x004a3ed0 = cMemorySystem::
// GetMemorySys() [DONE, src/memory/Memory.cpp] and 0x00402106 + 0x000a204a = 0x004a4150 =
// cMemorySystem::FreeMemory(void*) [DONE, same TU]. The singleton call comes FIRST and its result is
// parked in EAX, then grid (@+0x54c) is loaded and pushed, then EAX becomes the receiver -- which is
// what the single-expression spelling produces (unlike InitialiseGrid, this one needs NO named
// `ms` local because there is only one allocation site).
void cBrickManager::ShutDownGrid()
{
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(grid);
}

// ===========================================================================
// ROW 0x00402110  size 0xbf  state DONE
//   ps2_name : cBrickManager::PlaceCurrentBrick()  [PS2 0x2bf230]
//   golden   : src/brick/goldens/cBrickManager.PlaceCurrentBrick.match
// ===========================================================================
// Authored comment [VERBATIM, 8 lines] (corpus frag 284 abs_off 966241):
// cBrickManager::PlaceCurrentBrick()  (OG 0x00402110, 0xbf bytes; PS2 0x002bf230) -- commit the brick the
// player is holding. Nothing to do (return 0) when no brick is selected (@+0x100 < 0). Take a copy of the
// brick's grid coord (the 4-byte sBCDGridVector @+0x70 + idx*4) and the held brick's collision id/flags
// (@+0x104 -> +0xcc/+0xd0). If this is not already the settled brick (@+0x198), ask FindBestGridPos for a
// legal spot -- bail out returning 0 unless it answers 4 -- then write the chosen coord back, convert it
// to world space and move the brick there, and end its wireframe fade. Finally add the brick to the grid
// and flag the bricks it now covers, returning 1. Body-confirmed vs PS2 0x2bf230 (which copies the grid
// coord as FOUR BYTE loads/stores where the PC moves a single dword).
// [SPLICE] body: head corpus frag 284 abs_off 966241 (ends `((cLegoBrickObject *)*(`), tail corpus
// frag 285 abs_off 969185 (begins `**)(b + 0x104))->EndFadingWireframeEffect();`). Byte-exact join.
int cBrickManager::PlaceCurrentBrick()
{
    int idx = currentBrickIndex;
    if (idx < 0)
        return 0;

    int col   = currentBrick->m_uniqueId;
    int flags = currentBrick->m_rotation;
    sBCDGridVector gv = brickGrid[idx];

    if (idx != fadingBrickIdx) {
        if (FindBestGridPos(col, flags, gv, 1) != 4)
            return 0;
        brickGrid[currentBrickIndex] = gv;

        Vector world;
        GetWorldPosFromGridPos(world, gv);
        PositionCurrentBrickInBestPos(world, 1);
        currentBrick->EndFadingWireframeEffect();
    }

    AddBrickToGrid(col, flags, gv);
    FlagCoveredBricks(col, flags, gv, 1);
    return 1;
}

// ===========================================================================
// ROW 0x004021d0  size 0x4d  state DONE
//   ps2_name : cBrickManager::RemoveCurrentBrick()  [PS2 0x2bf390]
//   golden   : src/brick/goldens/cBrickManager.RemoveCurrentBrick.match
// ===========================================================================
// [VERBATIM] body -- corpus frag 281 abs_off 962640. Its authored comment block did NOT
// survive (the fragment starts mid-file); the row records "BYTE-MATCH 100% (base; 31/31,
// byte-identical, FIRST TRY)". Cross-check: the same two calls survive as grep hits at file
// lines 366/375 (corpus frag 432 abs_off 1419789), which is exactly where this body has them.
void cBrickManager::RemoveCurrentBrick()
{
    int idx = currentBrickIndex;
    if (idx >= 0) {
        cLegoBrickObject *brick = currentBrick;
        int id = brick->m_uniqueId;
        int rot = brick->m_rotation;
        sBCDGridVector gv = brickGrid[idx];
        RemoveBrickFromGrid(id, rot, gv);
        FlagCoveredBricks(id, rot, gv, 0);
    }
}

// ===========================================================================
// ROW 0x00402220  size 0x12c  state REIMPLEMENTED
//   ps2_name : cBrickManager::PositionCurrentBrickInBestPos(const Vector&,int)  [PS2 0x2BF430]
//   golden   : (none)
//   best-evidenced row in the file (257 fragments); body below is a transcript DRAFT, not golden-verified
// ===========================================================================
// Evidence, in descending authority -- read all of it before touching this row:
//   * docs/evidence/brickbuilder/evidence-00402220-PositionCurrentBrickInBestPos.md (24 KB packet,
//     6 implementer facts, PS2 twin 0x002BF430 = MATCH; the row says all six were confirmed against the bytes).
//   * The row's own floor note: 83.67 skel / 83.67 reg / 100.0 CF, 98 v 98 instructions, RECORD-ONLY
//     (no golden, nothing blessed). Backend sweep base=sp5=rtm 83.67, pack=pack5 79.6 -> DEEP
//     REGISTER-ALLOCATION floor, NOT loop rotation. 10 source reformulations all land on 83.67.
//     Every evidence tell is listed there and each one must survive: sub esp,1Ch; xor ebx,ebx +
//     cmp eax,ebx guard; the 3-byte grid inits via BL; frame slots g1 [esp+0Ch] / target [esp+10h] /
//     best [esp+1Ch] / g2 in the DEAD arg1 slot [esp+2Ch]; four separate [esi+104h] reloads; near jl
//     at the idx<0 guard; ret 8.
//   * Authored comment block [VERBATIM, 21 lines] -- corpus frag 334 abs_off 1094304:
// cBrickManager::PositionCurrentBrickInBestPos(const Vector&, int)  (OG 0x00402220, 0x12c bytes;
// PS2 0x002BF430 / LR2.MAP:16878, Brick Builder.cpp) -- place the brick the player is holding at the best
// legal grid position near `pos`. Bail when nothing is selected (@+0x100 < 0). If the selected brick IS the
// fading brick (@+0x198) the requested position is used verbatim; otherwise convert `pos` to a grid coord,
// ask FindBestGridPos to nudge it (result DISCARDED here) and convert the answer back to world space.
// Commit that with ApplyBrickPosition(target, 1) -- ALWAYS alsoMove=1 on both paths. Then, unless the held
// brick is already the settled one (@+0x19c), re-derive the grid coord of `pos` a second time, this time
// letting FindBestGridPos COMMIT (store=1), convert that back to world space and restart the brick's
// wireframe fade from the vtable GetPos() of the cBrickPosSource sub-object at brick+0x58 (slot 5, +0x14,
// ZERO stack args, returns Vector*), with the flag `(score == 4)`.
//
// FOUR SHAPE POINTS the byte layer depends on (all attested in
// docs/evidence/brickbuilder/evidence-00402220-PositionCurrentBrickInBestPos.md):
//  (1) the 3-byte zero-init of BOTH grid locals (`x=y=z=0`, the 4th pad byte w stays dirty) is what keeps a
//      zero in a register: the OG opens `xor ebx,ebx` and the idx guard is `cmp eax,ebx`, not `test eax,eax`.
//  (2) the second grid local lives in the DEAD arg1 slot ([esp+0x2c] after the pushes) because both arms
//      capture &pos into a register (EDI) before it is allocated.
//  (3) the brick pointer is RELOADED from +0x104 at every use (four loads: 0x22e6, 0x231b, 0x2337 and the
//      guard's 0x22bd) -- a `b` local kept live in a register collapses them and breaks the byte layer.
//  (4) the GetPos() vcall must stay NESTED inside the StartFadingWireframeEffect argument list; a named
//      temp reorders the pushes (the two pushes before it are args 3 and 2 of StartFading, NOT vcall args).
//   * Call site 0x004022b8 inside THIS body is the only caller of ApplyBrickPosition image-wide.
// [DRAFT] body -- reproduced verbatim from corpus frag 268 (abs_off 910288) and independently
// again in frag 274 (abs_off 948677); identical text in both, which is why it is worth more than
// a guess. It is NOT proven to be the final banked text. Two known-open decisions:
//   (a) `currentBrick->f_cc` / `->f_d0` need those member views to exist on the brick type --
//       include/BrickBuilder.h declares currentBrick as `cBrick *` (opaque). Decide: f_cc/f_d0
//       views on cLegoBrickObject, or raw `*(int *)(... + 0xcc)` reads as in the other bodies here.
//   (b) `field_19c` is `int` in the header; the draft casts it. A transcript at abs_off 973826
//       debates retyping it to a pointer and rejects it (re-gate cost). Keep the cast.
// IMPLEMENTED 10.12.2026 from the draft above with its open decisions settled by the types that now exist:
// (a) the brick's +0xcc/+0xd0 are cLegoBrickObject::m_uniqueId / m_rotation; (b) field_19c is retyped to the
// brick pointer it holds (its only writer stores `cur`, a cLegoBrickObject*); (c) the +0x58 "cBrickPosSource"
// is the cGeneralStatic's cAtomPhysics base, slot 5 = GetPosition(). sBCDGridVector's ctor gives the 3-byte
// zero-init (shape point 1).
void cBrickManager::PositionCurrentBrickInBestPos(const Vector &pos, int snap)
{
    if (currentBrickIndex >= 0) {
        Vector target;
        if (currentBrickIndex == fadingBrickIdx) {
            target = pos;
        } else {
            sBCDGridVector g1;
            GetGridPosFromWorldPos(pos, g1);
            FindBestGridPos(currentBrick->m_uniqueId, currentBrick->m_rotation, g1, snap);   // result discarded
            GetWorldPosFromGridPos(target, g1);
        }
        ApplyBrickPosition(&target, 1);
        if (currentBrick != field_19c) {
            sBCDGridVector g2;
            GetGridPosFromWorldPos(pos, g2);
            int rotation = currentBrick->m_rotation;
            int id = currentBrick->m_uniqueId;
            int score = FindBestGridPos(id, rotation, g2, 1);
            Vector best;
            GetWorldPosFromGridPos(best, g2);
            currentBrick->StartFadingWireframeEffect(*currentBrick->GetPosition(), best, score == 4);
        }
    }
}

// ===========================================================================
// ROW 0x00402350  size 0x11f  state REIMPLEMENTED
//   ps2_name : cBrickManager::FlagCoveredBricks(int,int,const sBCDGridVector&,int)  [PS2 0x2bf5a0]
//   golden   : (none)
// ===========================================================================
// Authored comment [VERBATIM, 9 lines] -- corpus frag 960 abs_off 3697425:
// cBrickManager::FlagCoveredBricks(int, int, const sBCDGridVector &, int)
// (OG 0x00402350, 0x11f; PS2 FlagCoveredBricks__13cBrickManagerFiiRC14sBCDGridVectori 0x2bf5a0)
// -- body-confirmed. Adjust the "covered by" count on every OTHER placed brick this one overlaps in XZ.
//
// Walks the brick list, skipping the brick currently being placed (+0x100) and anything without the
// placed flag (0x10 at brick+0xb4). For each candidate it takes both AABBs and does the cheap 2D
// separating-axis test first, only calling the exact BricksCoincideInXZ when the boxes actually overlap.
// A hit bumps that brick's counter at +0xdc by +1 when `add` is set and -1 when it is clear -- which the
// OG materialises branchlessly as ((add != 0) ? 2 : 0) - 1.
// [VERBATIM] body -- corpus frag 961 abs_off 3698250, brace-complete.
void cBrickManager::FlagCoveredBricks(int a, int b, const sBCDGridVector &g, int add)
{
    int delta = add != 0 ? 1 : -1;

    sBrickBounds mine;
    sBrickBounds other;
    GetBrickBounds(a, b, g, mine);

    cLegoBrickObject **p = brickList;
    for (int i = 0; i < brickListCount; i++, p++) {
        if (i != currentBrickIndex) {
            cLegoBrickObject *br = *p;
            if (br->m_stateFlags & 0x10) {
                int u = br->m_uniqueId;
                int v = br->m_rotation;
                GetBrickBounds(u, v, brickGrid[i], other);
                if (other.minX <= mine.maxX && other.maxX >= mine.minX
                    && other.minZ <= mine.maxZ && other.maxZ >= mine.minZ
                    && BricksCoincideInXZ(a, b, g, u, v, brickGrid[i]) != 0)
                    br->m_coveredCount += delta;
            }
        }
    }
}

// ===========================================================================
// ROW 0x00402d70  size 0x11d  state REIMPLEMENTED
//   ps2_name : cBrickManager::FindBestGridPos(int,int,sBCDGridVector&,int)  [PS2 0x2c04e0]
//   golden   : (none)
//   body survives only up to the end of the switch -- loop tail and return are LOST
// ===========================================================================
// Corpus frag 320 (abs_off 1056303) and frag 321 (abs_off 1057723) carry the same body, both
// CUT OFF at the end of `case 3:` by the fragment boundary. What is below is verbatim from those
// two; the closing of the do/while and the `return score` are NOT in the corpus.
// One source line also survives as a grep hit at file line 223 (corpus frag 969 abs_off 3743379):
//     223:    int rec = *(int *)(*(int *)(*(int *)((char *)this + 0x1a0) + 0x27a04) + 0xc + col * 4);
// -- same text as the third line below, which independently confirms the excerpt is real file content.
// NOTE: the row's own match note says 48.2 skel / 65.1 CF, "behaviorally-exact grid-walk", AMENDED at
// tick 3 -- so this draft is far from the banked shape. Treat as a floor plan, not a candidate.
// RECONSTRUCTED 10.12.2026 from the OG listing 0x00402d70..0x00402e8c and its 5-entry jump table
// (0x00402e90: case 0 -> 0x402df9, 1 -> 0x402e1e, 2 -> 0x402e29, 3 -> 0x402e4b, 4 -> 0x402e6d; default/ja
// lands on `stop = 1` -- the corpus excerpt above supplies the first half verbatim). Drop the brick from the
// top of its column (gridDimY + block extent.y) one row at a time, scoring each CheckBrickCollision result:
// 0 = free (stop once below the block's own height), 1 = blocked (score 2 if nothing better yet; stop),
// 2/3 = resting contact of increasing quality, 4 = best. A contact at or above the grid floor row always
// commits `pos`; below it only when `store` is set. `ext` is the block's collision extent, rotated (x/z
// swapped) for orientation flag 1 -- only .y survives, so that branch reads the single byte at +5.
int cBrickManager::FindBestGridPos(int col, int flags, sBCDGridVector &pos, int store)
{
    int score = 0;
    sBlockCollisionHeader *hdr = uniqueBlocks->m_collision->m_headers[col];
    sBCDGridVector ext;
    if (flags & 1) {
        ext.x = hdr->extent.z;
        ext.y = hdr->extent.y;
        ext.z = hdr->extent.x;
    } else
        ext = hdr->extent;
    pos.y = (unsigned char)(dims.y + ext.y);
    sBCDGridVector work = pos;
    unsigned char baseRow = dims.y;
    work.y--;
    int stop = 0;
    do {
        switch (CheckBrickCollision(col, flags, work)) {
        case 0:
            if (work.y <= ext.y)
                stop = 1;
            break;
        case 1:
            if (score == 0)
                score = 2;
            [[fallthrough]];
        default:
            stop = 1;
            break;
        case 2:
            if (score <= 2) {
                score = 2;
                if (work.y >= baseRow || store)
                    pos = work;
            }
            break;
        case 3:
            if (score <= 3) {
                score = 3;
                if (work.y >= baseRow || store)
                    pos = work;
            }
            break;
        case 4:
            score = 4;
            if (work.y >= baseRow || store)
                pos = work;
            break;
        }
        if (work.y <= 0)
            break;
        work.y--;
    } while (!stop);
    return score;
}

// The chassis is the last brick of the record. [inferred] helper.
static inline sBrickCreationBrick &GetChassis(sBrickCreationWrapper &car)
{
    return car.m_bricks[car.m_lead - 1];
}

// cBrickManager::StoreOutCarCreationData(int)  (OG 0x00403060, 0x172; PS2 0x002c09e0) -- pack the placed bricks into
// m_creation, positions relative to the chassis (the last in the list), look up the chassis index and bounds, and
// with `save` also write the record to a file.
void cBrickManager::StoreOutCarCreationData(int save)
{
    Vector base = *escapeList[escapeCount - 1]->GetPosition();
    m_creation[0].m_lead = escapeCount;
    m_creation[0].m_f04 = 0x13;
    sBrickCreationBrick *rec = m_creation[0].m_bricks;
    for (int i = 0; i < escapeCount; i++, rec++) {
        cLegoBrickObject *brick = escapeList[i];
        rec->pos = *brick->GetPosition();
        rec->pos -= base;
        rec->uniqueId = brick->m_uniqueId;
        rec->rotation = brick->m_rotation;
    }

    int type;
    sBrickCreationBrick &chassis = GetChassis(m_creation[0]);
    sFileName name = *(sFileName *)uniqueBlocks->GetName(chassis.uniqueId, type);
    cCarBuilderManager *carBuilder = gTheGameManager.m_secondaryMgr->m_carBuilder;
    m_creation[0].m_f08 = carBuilder->GetChassisIndexFromChassisName(name.name);
    CalcCarBounds(m_creation);

    if (save != 0) {
        cFile file("Game Data\\Car Builder\\saved.ccd", kFileWrite, 0);   // 0x0053e1cc
        ConvertFileInts(m_creation, sizeof(m_creation) / 4);        // the other way round it is the same
        file.Write(m_creation, sizeof(m_creation));
        ConvertFileInts(m_creation, sizeof(m_creation) / 4);
        file.CloseFile();
    }
}

// ===========================================================================
// ROW 0x004033c0  size 0x62  state DONE
//   ps2_name : cBrickManager::CreateEscapeList()  [PS2 0x002c0d90]
//   golden   : src/brick/goldens/cBrickManager.CreateEscapeList.match
//   body and authored comment both LOST. The golden is #match-v2 (self-consistent: 33 insn
//   lengths sum to 0x62), so its displacements are LITERAL -- do not re-mask them.
// ===========================================================================
// DERIVED-BY-BYTES 2026-10-17 by the lock holder from the OG slice at 0x004033c0 (0x62 B read out
// of the retail image), NOT recovered source. The bytes pin all of it:
//   mov eax,[esi+0x68] / test / mov [esi+0x4a0],eax / jle  -> escapeCount = numActiveBricks, bail if <= 0
//   the 4-instruction tail is present TWICE, and the two copies differ (`pop ebx` in the loop exit only),
//     so `push ebx` is deferred until the loop and `escapeReady = 1` is ONE statement that MSVC had to
//     duplicate. `push edi`/`xor edi,edi` sit BEFORE the count load, so the counter is initialised in the
//     entry block -- which also means the loop has no separate entry test: it is a do-while.
//   lea ebx,[esi+0x4a4] before the loop and `add ebx,4` in the increment block -> a POINTER walk, and
//     `push ebx`/`pop ebx` sit INSIDE the taken branch (ebx is only live in the loop) while edi is saved
//     at entry, so the counter is zeroed BEFORE the guard.
//   the loop head is `6a ff` = PUSH IMM8 0xff, i.e. the argument is -1, not 255 (a 5-byte imm32 push
//     would have been emitted for 255) -> CycleThruActiveBricks(-1).
//   rel32 resolves the three calls to 0x00401cb0 CycleThruActiveBricks(int), 0x004021d0
//     RemoveCurrentBrick() and 0x00401bd0 DeactivateCurrentBrick(); between the last two sits
//     `mov eax,[esi+0x104]` / `mov dword ptr [ebx],eax` -> *slot = currentBrick.
//   the bound is RE-READ (`mov eax,[esi+0x4a0]`) every iteration -> a member, not a local.
//   both exits store `mov dword ptr [esi+0x49c],1`; the golden masks that immediate, the image bytes are
//     01 00 00 00, so escapeReady = 1 on both paths.
void cBrickManager::CreateEscapeList()
{
    int i = 0;

    escapeCount = numActiveBricks;
    if (escapeCount > 0)
    {
        cLegoBrickObject **slot = escapeList;
        do
        {
            CycleThruActiveBricks(-1);
            *slot = currentBrick;
            RemoveCurrentBrick();
            DeactivateCurrentBrick();
            i++;
            slot++;
        } while (i < escapeCount);
    }
    escapeReady = 1;
}

// OG scalar deleting destructor 0x00467db0; PAL 0x0026ef30.
// A real virtual destructor generates ??_G, including the conditional delete.
cBrickManager::~cBrickManager() {}

// ===========================================================================
// APPENDIX A -- cBrickManager::GetBrickBounds @ 0x00402680, 0xe9  (LEDGER ROW 0x00402680, DONE)
// ===========================================================================
// When this appendix was written the row set for this src jumped from
// 0x00402350 to 0x00402d70 with no row for 0x00402680 (that is no longer true -- see RESOLVED
// below; the row was added at t744). It WAS in the lost file: the archived sweep scripts
// (docs/evidence/_audit/incident-2026-10-17-brickbuilder/sweep1.py, sweep2.py,
// sweep3.py, tryv.py, ins_a.py) all rewrite its body, and those sweeps are the most
// likely cause of the truncation. include/BrickBuilder.h declares it.
// Its full authored comment + body survive in ins_a.py; the same body appears verbatim
// in corpus frag 974 (abs_off 3753691) and frag 976 (abs_off 3757347).
// DECISION FOR THE IMPLEMENTER -- two shapes for the last six lines existed:
//   (i)  shift-expression locals `extent` / `dims` (the ins_a.py / frag 974 form, below),
//   (ii) a `scratch[]` byte-view form (`(*(unsigned int *)&scratch[0] & 0xff)` etc.), which is
//        what sweep1/2/3.py assert as CUR and what those scripts RESTORED on exit
//        ("restored D/mins+view"). So the file's last-known state was form (ii).
// Both forms are in the corpus; sweep2.py's own output shows form (i) scored worse, which is
// why (ii) was restored. Use (ii) if you want the file back exactly as it was; (i) is the more
// readable reading. Do NOT re-run those sweep scripts -- they are the thing that deleted the file.
// RESOLVED 2026-10-20 (boole-ix): a row DOES exist now -- status.json 0x00402680 was added at t744 by
// the rank-alignment vein, and this body is BYTE-IDENTICAL against it (70/70, all three similarity
// scores 100.0%, RESULT PASS) and blessed. The two surviving shapes were both WRONG about which
// triple feeds minY/minZ: retail subtracts the EXTENT (frame slots +1/+2) for the mins and adds the
// DIMS (+9/+a) for the maxes, so the shipped draft was a behaviour bug, not a style choice.
// NOTE: 0x00402680/0xe9 is asserted by every sweep script's --og-va/--og-size arguments and by
// docs/evidence/brickbuilder/evidence-00402680-GetBrickBounds.md. PS2 twin 0x002bfa90 (0xdc).
void cBrickManager::GetBrickBounds(int id, int rot, const sBCDGridVector &gv, sBrickBounds &out)
{
    sBlockCollisionHeader *rec = uniqueBlocks->m_collision->m_headers[id];
    sBCDGridVector extent;
    sBCDGridVector size;

    if (rot & 1) {
        extent.x = rec->extent.z;
        extent.y = rec->extent.y;
        extent.z = rec->extent.x;
    } else {
        extent = rec->extent;
    }
    if (rot & 1) {
        size.x = rec->dims.z;
        size.y = rec->dims.y;
        size.z = rec->dims.x;
    } else {
        size = rec->dims;
    }

    out.minX = gv.x - extent.x;
    out.minY = gv.y - extent.y;
    out.minZ = gv.z - extent.z;
    out.maxX = out.minX + size.x - 1;
    out.maxY = out.minY + size.y - 1;
    out.maxZ = out.minZ + size.z - 1;
}


// ===========================================================================
// APPENDIX B -- what the ORIGINAL file also referenced but this draft does not contain
// ===========================================================================
// TODO(struct): `stageA`-style staging struct at file lines ~962-969 (POD on purpose;
//   int nameA[6] @+0x04 from 0x0053e178, int nameB[6] @+0x1c from 0x00553888). Name + other
//   members lost. Needed by StoreOutCarCreationData.
// TODO(view): struct sBrickMgrScalarDtor (line 84) and the cBrickMgrGrid2770 placeholder-virtual
//   view for 0x00402770 (mentioned corpus abs_off 973826). Neither body survived.
// TODO(global): extern char g_vtblBrickManager;  // 0x00532930  (file line 82, verbatim in the
//   grep hit corpus frag 889 / abs_off 3408832). Restore it if the dtor view needs it.
// TODO(lit): the heap tag literal for InitialiseGrid is 0x0053e1a4 ("Voxel array for brick
//   builder collision", attested as a use at file line 110 in corpus frag 863). The five
//   g_brick* externs above are DIFFERENT literals -- do not merge them.
// TODO(callee): functions this TU calls that are NOT rows here and stay [declared-only]:
//   0x00402770 GetGridPosFromWorldPos, 0x00402820
//   GetWorldPosFromGridPos, 0x004028b0 AddBrickToGrid, 0x00402a10 RemoveBrickFromGrid,
//   0x00402b70 CheckBrickCollision, 0x004031e0 CalcCarBounds -- all declared in
//   include/BrickBuilder.h, none defined in this file.


// cBrickManager::BricksCoincideInXZ(int, int, const sBCDGridVector &, int, int, const sBCDGridVector &)
// (OG 0x00402470, 0x20f bytes; PS2 0x002bf740) -- do two bricks cover a common grid column, whatever their heights?
// The columns of the first brick are marked, then the second brick is tested against the marks.
int cBrickManager::BricksCoincideInXZ(int a, int b, const sBCDGridVector &g, int c, int d, const sBCDGridVector &h)
{
    static unsigned char XZGridFlags[30][14];   // 0x00553640
    cBrickCollisionData *cd = uniqueBlocks->m_collision;
    sBrickBounds bounds;

    memset(XZGridFlags, 0, sizeof(XZGridFlags));

    GetBrickBounds(a, b, g, bounds);

    sBCDGridVector size;
    bounds.GetSize(size);

    sBCDGridVector cur;
    for (cur.y = 0; cur.y < size.y; cur.y++) {
        for (cur.z = 0; cur.z < size.z; cur.z++) {
            for (cur.x = 0; cur.x < size.x; cur.x++) {
                if (cd->GetVoxelFlagsByte(a, b, cur) != 0)
                    XZGridFlags[bounds.minZ + cur.z][bounds.minX + cur.x] = 1;
            }
        }
    }

    GetBrickBounds(c, d, h, bounds);

    bounds.GetSize(size);

    for (cur.y = 0; cur.y < size.y; cur.y++) {
        for (cur.z = 0; cur.z < size.z; cur.z++) {
            for (cur.x = 0; cur.x < size.x; cur.x++) {
                if (cd->GetVoxelFlagsByte(c, d, cur) != 0 && XZGridFlags[bounds.minZ + cur.z][bounds.minX + cur.x] != 0)
                    return 1;
            }
        }
    }
    return 0;
}

// ===========================================================================
// ROW 0x004028b0  size 0x15b  state DONE (BYTE-IDENTICAL 2026-10-20 boscowich-ix)
//   ps2_name : cBrickManager::AddBrickToGrid(int,int,const sBCDGridVector&)  [PS2 0x2bfd80, 0x234]
//   golden   : src/brick/goldens/_AddBrickToGrid_cBrickManager__QAEXHHABUsBCDGridVector___Z.match
// ROW 0x00402a10  size 0x15c  state DONE (BYTE-IDENTICAL 2026-10-20 boscowich-ix)
//   ps2_name : cBrickManager::RemoveBrickFromGrid(int,int,const sBCDGridVector&)  [PS2 0x2bffc0, 0x234]
//   golden   : src/brick/goldens/_RemoveBrickFromGrid_cBrickManager__QAEXHHABUsBCDGridVector___Z.match
// ===========================================================================
// Byte-for-byte decode of both rows (112 / 112 insns) against the packets
// docs/evidence/brickbuilder/evidence-004028b0-AddBrickToGrid.md and ...-00402a10-..., whose 2026-10-20
// boole-ix corrections are CONFIRMED instruction by instruction and are the reason these two bodies could be
// written at all. The two functions share everything but the per-cell operation: same prologue, same
// GetBrickBounds call, same extent triple, same grid-base expression, same y -> z -> x nest with the GRID
// POINTER advanced by the COUNT rather than the counter, same epilogue.
//
// THE RECEIVER OF THE PER-CELL QUERY IS THE SPILLED cBrickCollisionData. `8b 4c 24 1c`
// mov ecx,[esp+0x1c] (three arg pushes in flight, so the slot is the frame's first local) immediately
// precedes both calls -- `e8 e50d0000` @0x00402986 and `e8 850c0000` @0x00402ae6 -- and both rel32s resolve
// to 0x00403770, the 25-byte thiscall forwarder now declared as cBrickCollisionData::GetVoxelFlagsByte
// (include/UniqueBlocks.h:50). Its own `ret 0xc` fixes three stack args; it hands ECX straight to
// GetVoxelFlags 0x004036d0 and returns `mov al,[eax]`, the flag BYTE. That byte is what makes the two rows
// differ: Add does `mov cl,[esi] / or cl,al / mov [esi],cl` (OR the flag in, @0x0040298d) while Remove does
// `test al,al / jz +3 / mov byte ptr [esi],0` @0x00402aeb -- a CLEAR of the cell, and the `inc esi` sits
// OUTSIDE the taken branch (0x00402af3), so the walk advances whether or not the cell was flagged.
//
// EVERY COUNTER AND EVERY EXTENT IS `unsigned char`: guards are `test r,r / jbe`, back edges are
// `inc r / cmp r,r8 / mov [slot],r8 / jb`, and the int promotions at 0x004029b4 / 0x004029d8 are the
// `dword load + and 0xff` idiom MSVC uses to widen a byte local. A signed char would need sign extension
// and would emit jle/jl. That is also why the coord is a MEMORY local: its address escapes as the `const
// sBCDGridVector &pos` argument (`lea eax,[esp+0x44]` @0x0040297b), so MSVC cannot keep it in a register.
//
// THE FRAME QUESTION THAT STOPPED EVERY EARLIER ATTEMPT IS SOLVED, and it was never a codegen floor. The
// mutable coord DOES land at [esp+0x44/45/46] = entry+0xc, the INCOMING `gv` ARGUMENT SLOT -- MSVC 6 /O2 does
// that on its own once the body is spelled right. The local area is exactly 0x28 (sBrickBounds 24 + the
// extent union 4 + the collisionData spill 4) and the address-escaped 4-byte coord is placed ABOVE the return
// address into the dead arg slot, which is why frame+0x14 is a 4-byte HOLE. Prior attempts got
// `sub esp,0x20/0x24`, and because the strict skeleton keeps every [reg+disp] displacement LITERAL one slot
// of drift makes all 20-odd loop displacements disagree (measured: 108 insns, 52.7 pct).
//
// THREE SPELLINGS CARRY THE WHOLE DIFFERENCE, each measured against the live slice, none optional:
//   1. UNSIGNED byte arithmetic: the OG emits `jb`/`jbe` at every one of the six tests, so sBCDGridVector's
//      members are `unsigned char`. Extent and coord are both plain sBCDGridVector locals.
//   2. SOURCE ORDER: bounds, extents, collisionData, grid pointer. The cd load is at 0x004028e5, AFTER the
//      six byte-loads that form the extents. Assigning cd before GetBrickBounds hoists it over the call and
//      shifts the head (80.7 pct); assigning it after the extents gives 98.2 pct.
//   3. THE COORD IS DECLARED RIGHT BEFORE THE NEST. The OG zeroes its three bytes (0x0040294a / 0x00402950 /
//      0x00402956) before the outer entry test, then again in each for-init: the first set is
//      sBCDGridVector's inline default ctor. Declared at the top of the body it does not match (86.6 pct).
// Everything else falls out of the plain for-nest: the `test r,r / jbe` guards, the `inc/cmp/mov/jb` back
// edges, the pointer advanced by the COUNT (`add esi, dims.x - xCount` @0x004029b9, `add esi, (dims.z - zCount) *
// dims.x` @0x004029ee) and the `dword load + and 0xff` promotions of a byte local.

void cBrickManager::AddBrickToGrid(int col, int flags, const sBCDGridVector &gv)
{
    sBrickBounds bounds;

    GetBrickBounds(col, flags, gv, bounds);

    sBCDGridVector size;
    bounds.GetSize(size);

    cBrickCollisionData *cd = uniqueBlocks->m_collision;

    unsigned char *p = grid + dims.x * (bounds.minZ + dims.z * bounds.minY) + bounds.minX;
    sBCDGridVector cur;
    for (cur.y = 0; cur.y < size.y; cur.y++) {
        for (cur.z = 0; cur.z < size.z; cur.z++) {
            for (cur.x = 0; cur.x < size.x; cur.x++)
                *p++ |= cd->GetVoxelFlagsByte(col, flags, cur);
            p += dims.x - size.x;
        }
        p += (dims.z - size.z) * dims.x;
    }
}

// See the row block above -- identical walk, per-cell CLEAR instead of per-cell OR.
void cBrickManager::RemoveBrickFromGrid(int id, int rot, const sBCDGridVector &gv)
{
    sBrickBounds bounds;

    GetBrickBounds(id, rot, gv, bounds);

    sBCDGridVector size;
    bounds.GetSize(size);

    cBrickCollisionData *cd = uniqueBlocks->m_collision;

    unsigned char *p = grid + dims.x * (bounds.minZ + dims.z * bounds.minY) + bounds.minX;
    sBCDGridVector cur;
    for (cur.y = 0; cur.y < size.y; cur.y++) {
        for (cur.z = 0; cur.z < size.z; cur.z++) {
            for (cur.x = 0; cur.x < size.x; cur.x++) {
                if (cd->GetVoxelFlagsByte(id, rot, cur) != 0)
                    *p = 0;
                p++;
            }
            p += dims.x - size.x;
        }
        p += (dims.z - size.z) * dims.x;
    }
}

// cBrickManager::GetWorldPosFromGridPos(Vector&, const sBCDGridVector&) (OG 0x00402820) -- the cell's
// distance from the origin cell in grid steps, added to the grid's own position. Grid bytes are unsigned.
void cBrickManager::GetWorldPosFromGridPos(Vector &out, const sBCDGridVector &gv)
{
    int x = gv.x - originCell.x;
    int y = gv.y - originCell.y;
    int z = gv.z - originCell.z;
    out = gridPos;
    out.x += (float)x * gridStepXZ;
    out.y += (float)y * gridStepY;
    out.z += (float)z * gridStepXZ;
}

// cBrickManager::CheckBrickCollision(int, int, const sBCDGridVector &)  (OG 0x00402b70, 0x1f6 bytes; PS2
// 0x002c0200) -- can a brick go at this grid position? 0 = outside the grid, 1 = overlaps another brick,
// 2 = sticks out of the top, 3 = fits but is not held by any pin, 4 = fits.
int cBrickManager::CheckBrickCollision(int id, int rot, const sBCDGridVector &pos)
{
    int result = 4;
    sBrickBounds bounds;

    GetBrickBounds(id, rot, pos, bounds);
    if (bounds.minX < 0 || bounds.minY < 0 || bounds.minZ < 0)
        return 0;
    if (bounds.maxX >= dims.x || bounds.maxZ >= dims.z)
        return 0;
    if (bounds.maxY >= dims.y) {
        bounds.maxY = dims.y - 1;
        result = 2;
    }

    sBCDGridVector size;
    bounds.GetSize(size);

    cBrickCollisionData *cd = uniqueBlocks->m_collision;

    unsigned char *p = grid + dims.x * (bounds.minZ + dims.z * bounds.minY) + bounds.minX;
    sBCDGridVector cur;
    for (cur.y = 0; cur.y < size.y; cur.y++) {
        for (cur.z = 0; cur.z < size.z; cur.z++) {
            for (cur.x = 0; cur.x < size.x; cur.x++) {
                if (*p != 0 && cd->GetVoxelFlagsByte(id, rot, cur) != 0)
                    return 1;
                p++;
            }
            p += dims.x - size.x;
        }
        p += (dims.z - size.z) * dims.x;
    }

    if (result == 4 && CheckBrickPins(id, rot, pos) == 0)
        result = 3;
    return result;
}

// cBrickManager::CheckBrickPins(int, int, const sBCDGridVector &)  (OG 0x00402eb0, 0x1a7 bytes; PS2 0x002c0770) --
// does at least one hole in the underside of the brick (voxel flag 4) sit on a pin (grid flag 2)?
int cBrickManager::CheckBrickPins(int id, int rot, const sBCDGridVector &pos)
{
    sBrickBounds bounds;
    sBlockCollisionHeader *rec = uniqueBlocks->m_collision->m_headers[id];

    GetBrickBounds(id, rot, pos, bounds);
    if (bounds.minY < 0)
        return 0;

    // On the ground plane the lowest layer has nothing below it.
    unsigned char firstY = 0;
    if (bounds.minY == 0)
        firstY = 1;

    cBrickCollisionData *cd = uniqueBlocks->m_collision;
    unsigned char *voxels = grid;
    sBCDGridVector size;
    if (rot & 1) {
        size.x = rec->dims.z;
        size.y = rec->dims.y;
        size.z = rec->dims.x;
    } else {
        size = rec->dims;
    }

    int pins = 0;
    int layer = dims.z * dims.x;
    unsigned char *row = voxels + (dims.x * bounds.minZ + (bounds.minX + (firstY + bounds.minY - 1) * layer));
    sBCDGridVector cur;
    for (cur.z = 0; cur.z < size.z; cur.z++) {
        for (cur.x = 0; cur.x < size.x; cur.x++) {
            unsigned char *p = row;
            for (cur.y = firstY; cur.y < size.y; cur.y++) {
                unsigned char flags = cd->GetVoxelFlagsByte(id, rot, cur);
                if (flags & 1) {
                    if ((flags & 4) && (*p & 2))
                        pins++;
                    break;
                }
                p += layer;
            }
            row++;
        }
        row += dims.x - size.x;
    }
    if (pins > 0)
        return 1;
    return 0;
}

// cBrickManager::CalcCarBounds(sBrickCreationWrapper *)  (OG 0x004031e0, 0x19f bytes; PS2 0x002c0bd0) -- the box
// around every brick of a creation record.
void cBrickManager::CalcCarBounds(sBrickCreationWrapper *car)
{
    Vector low(FLT_MAX, FLT_MAX, FLT_MAX);
    Vector high(-FLT_MAX, -FLT_MAX, -FLT_MAX);

    for (int i = 0; i < car->m_lead; i++) {
        Vector lo = uniqueBlocks->m_blocks[car->m_bricks[i].uniqueId].rot[car->m_bricks[i].rotation].boundsMin;
        lo.x += car->m_bricks[i].pos.x;
        lo.y += car->m_bricks[i].pos.y;
        lo.z += car->m_bricks[i].pos.z;
        Vector hi = uniqueBlocks->m_blocks[car->m_bricks[i].uniqueId].rot[car->m_bricks[i].rotation].boundsMax;
        hi.x += car->m_bricks[i].pos.x;
        hi.y += car->m_bricks[i].pos.y;
        hi.z += car->m_bricks[i].pos.z;
        if (lo.x < low.x)
            low.x = lo.x;
        if (lo.y < low.y)
            low.y = lo.y;
        if (lo.z < low.z)
            low.z = lo.z;
        if (hi.x > high.x)
            high.x = hi.x;
        if (hi.y > high.y)
            high.y = hi.y;
        if (hi.z > high.z)
            high.z = hi.z;
    }
    car->m_boundsMin = low;
    car->m_boundsMax = high;
}

// cBrickManager::LoadInCarCreationData(const sFileName &, sBrickCreationWrapper *)  (OG 0x00403380, 0x40 bytes;
// PS2 0x002c0d30)
void cBrickManager::LoadInCarCreationData(const sFileName &name, sBrickCreationWrapper *car)
{
    cFile file(name.name, kFileRead, 0);
    static_assert(sizeof(sBrickCreationWrapper) == 0x2f4, "the file holds the structure as it is, all numbers of 4 bytes");
    if (file.Read(car, sizeof(sBrickCreationWrapper), 1))
        ConvertFileInts(car, sizeof(sBrickCreationWrapper) / 4);
    file.CloseFile();
}

// cBrickManager::GetGridPosFromWorldPos(const Vector&, sBCDGridVector&)  (OG 0x00402770, 0xaf bytes, ret 8;
// PS2 0x002bfb70) -- the world point is taken relative to the grid origin (gridPos, +0x534..+0x53c), each
// axis is scaled by the reciprocal of its grid step (1.0 / gridStepXZ for X and Z, 1.0 / gridStepY for Y),
// rounded to the nearest cell with FloatToInt, and added to the origin cell's byte coordinates (+0x540..+0x542).
void cBrickManager::GetGridPosFromWorldPos(const Vector& pos, sBCDGridVector& out)
{
    Vector p = pos;
    p -= gridPos;
    float invXZ = 1.0f / gridStepXZ;
    float invY = 1.0f / gridStepY;
    int cellX = FloatToInt(p.x * invXZ);
    int cellY = FloatToInt(p.y * invY);
    int cellZ = FloatToInt(p.z * invXZ);
    out.x = (unsigned char)(originCell.x + cellX);
    out.y = (unsigned char)(originCell.y + cellY);
    out.z = (unsigned char)(originCell.z + cellZ);
}
