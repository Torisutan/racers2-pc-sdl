#ifndef LR2_CHARACTERINFO_H
#define LR2_CHARACTERINFO_H

// sCharacterInfo — the engine's 16-byte minifig part-selection record (LR2.MAP `14sCharacterInfo`).
// SPINE HEADER (canonical home). It is a param-only data struct with NO single owning method — it is
// passed across many TUs: cBodypartManager::GetCharacterInfo (Minifig Bodyparts.cpp, builds it),
// cMenuManager::GetMiniFigInfo (Menu.cpp), cSecondaryManager::ChooseAIPlayers (Secondaries.cpp),
// cMiniFigSelect::AddMiniFig/GetMiniFigInfo (Select Racer.cpp), cOverlayTextureManager::*PlayerFace*
// (Overlay Textures.cpp). Like sPoint, a dedicated header is the canonical home (no LR2.MAP owner .cpp).
//
// Size 0x10 is SOLID and the field ROLES are CONFIRMED by the record's BUILDER, cBodypartManager::
// GetCharacterInfo (PS2 0x0028d400): out[0]=GetHeadID (HEAD), out[1]=head-copy/sentinel (FACE), out[2]=
// GetTorsoID (TORSO), out[3]=legs name-search (LEGS). PS2 cMiniFigSelect::PickMiniFigParts (0x31efe0) then
// feeds +0x00->PickHead / +0x04->PickFace / +0x08->PickTorso / +0x0c->PickLegs, consistent with the builder.
// The PC methods consuming head/face are 0x44f570 (PickHead) / 0x44f690 (PickFace) respectively -- now
// reflected in Minifigs.h (the earlier swapped attribution there was RESOLVED 2026-08-01 via the PS2 map).
struct sCharacterInfo {
    int head;    // +0x00  head part index  (GetHeadID)
    int face;    // +0x04  face part index  (head-copy / -1 / -2 sentinel)
    int torso;   // +0x08  torso part index (GetTorsoID)
    int legs;    // +0x0c  legs part index  (name-search)
    // Inline zeroing default ctor (2026-12-04). EVIDENCE, both builds: PC cMiniFigSelect ctor 0x0042c410
    // zeroes m_miniFigs[10] BEFORE its own vptr store (= member-construction phase; this ctor reproduces it
    // byte-identically, 38/38). PS2 __ct__14cMiniFigSelectFv 0x0031ea70 shows the source shape: the array is
    // zeroed by an END-POINTER loop placed between m_isSubItem and the next members in declaration order (a
    // compiler-generated member-array construction), while the dirLight loop in the body is INDEX-counted
    // (`i < 2`, a hand-written for). LR2.MAP has no out-of-line ctor symbol -> it was inline. Containers
    // checked: sRaceData::m_players[].m_character (RaceData.h notes it zeroed) and sStoryData; their owners'
    // ctors (cGameManager 0x00406fa0, cStoryManager) are declared-only, so no reconstructed body changed.
    // No `= {...}` aggregate inits of this type exist (it is no longer an aggregate).
    sCharacterInfo() : head(0), face(0), torso(0), legs(0) {}
    // [inferred] cMenuManager::CreateMenu builds one as a temporary for each figure of the menu: 0x0041fa6e, a stack slot of
    // its own like the sPoint temporaries of that function.
    sCharacterInfo(int headId, int faceId, int torsoId, int legsId) : head(headId), face(faceId), torso(torsoId), legs(legsId) {}
};

#endif // LR2_CHARACTERINFO_H
