#ifndef LR2_NPCTEXT_H
#define LR2_NPCTEXT_H

// NPC Text.cpp — cNPCTextManager, the cObject-derived NPC-subtitle manager. PS2 oracle: NPC Text.cpp
// (LR2.MAP), class cNPCTextManager : cObject. PC cluster 0x0045f9e0-0x004603ff; global instance
// @0x00554490. Size 0x70.
//
// SPINE HEADER: previously defined 4x — the flat-model leaf TU (NPCText.cpp), the polymorphic ctor TU
// (NPCTextCtor.cpp, `: cObject`), and two thin views (BonusGames.h StartNPCText, ScriptedEventList.cpp
// SetTimerSpeed). Unified here as the real `cNPCTextManager : cObject` (leveraging the cObject spine):
// the flat model's `void* __vftable; char base[0x54]` IS the cObject base (vptr@0 + 0x54 body, same
// offsets), and the leaf TU's `((cObject*)this)->InitialiseObject()` becomes a no-op upcast.
#include "Object.h"      // cObject base (0x58, polymorphic)
#include "String24.h"    // StartNPCText(const String24&) param

struct cTextBoxManager;      // the text-box pool manager (TextBox.h)

// mywcslen(unsigned short*) -- LR2.MAP-named free helper (NPC Text.cpp, PS2 0x00277a40; PC 0x0045fe80):
// the wide-string length. Defined in src/npctext/NPCText.cpp.
extern "C" int mywcslen(unsigned short *s);
struct cTextBox;             // one dialogue box          (TextBox.h)
struct sInitNPCTextManager : sInitCObject {
    sInitNPCTextManager(const sInitCObject &base) : sInitCObject(base) {}
};

// eNPCType / eNPCTextType — the attested enum parameter types of the PUBLIC StartNPCText entry
// (LR2.MAP: cNPCTextManager::StartNPCText(eNPCType,eNPCTextType,float,int), PC 0x0045faf0 / PS2
// 0x002775a0). The enumerators are NOT reconstructed — these are defined minimally ONLY so the public
// overload has a type identity distinct from the internal StartNPCText(int,int,float,int); int does not
// implicitly convert to an enum, so a call resolves to the right one by argument type.
enum eNPCType     { eNPCType_unreconstructed };
enum eNPCTextType {   // spellings [inferred]
    NPC_TEXT_TYPE_0,
    NPC_TEXT_TYPE_1,
    NPC_TEXT_TYPE_CHARACTER_BUILDER,
    NPC_TEXT_TYPE_CAR_BUILDER,
    NPC_TEXT_TYPE_4
};

struct cNPCTextManager : cObject {
    cTextBoxManager *renderer;      // +0x58  the text-box manager
    int   npcType;                  // +0x5c  (eNPCType tag; -1 = none)
    cTextBox *text;                 // +0x60  the open dialogue box
    float timer;                    // +0x64
    float timerSpeed;               // +0x68
    int   field6c;                  // +0x6c
    // size 0x70

    cNPCTextManager(sInitNPCTextManager *init);   // FUN_0045f9e0 (PS2 0x2773f0)
    virtual ~cNPCTextManager();                   // FUN_0045fa50 (PS2 0x277480; own vtable @0x532628)
    int  GetObjectSize();                         // 0x0045fa20 (PS2 0x00278270) -- returns 0x70

    static void *__stdcall GetNPCList(int type, int &count);  // FUN_004600a0
    int  GetJibberMask(int type);   // FUN_00460130
    void InitialiseObject();        // FUN_0045fa60 (PS2 0x2774e0; virtual slot 4, modelled non-virtual)
    void SetTimerSpeed(float s);    // FUN_0045fad0 (PS2 0x277590)
    int  UpdateObject(float dt);    // FUN_0045fa80 (PS2 0x277510; virtual slot 6, modelled non-virtual)
    void RemoveNPCText();           // FUN_00460070
    void RemoveNPCText(int type);   // FUN_00460050
    // Public entry (external; e.g. cBonusGameManager calls it). Enum params keep it distinct from the
    // internal int/int overload below.
    void StartNPCText(eNPCType type, eNPCTextType textType, float dur, int arg5);  // FUN_0045faf0 (PS2 0x2775a0)
    void StartNPCText(int type, const String24 &str, float dur, int arg5);         // FUN_0045feb0
    void StartNPCText(int type, int strId, float dur, int arg5);                   // FUN_0045ffb0
    void DestroyNPCs(int ctx);      // FUN_004603e0
    void LoadNPCs(int ctx);         // FUN_00460190
};

// The singleton POINTER. Name is REPO-LOCAL: LR2.MAP carries no data symbol for it (NPC Text.cpp's data is
// all anonymous @NNNN literals), so only the CLASS name is attested. `g_npcTextMgr` chosen over the equally
// equally common alternative spelling, on use count (7 sites vs 5) and to match the tree's other *Mgr names.
// FOUR symbols used to sit on this one address, in four different TUs (collapsed 2026-07-30):
//   g_npcTextMgr       cNPCTextManager *  StoryControl.h + ScriptedEventList.cpp   <- kept
//   g_npcTextManager   cNPCTextManager *  BonusGames.h + CarBuilderManager.cpp
//   g_cbNpcTextMgr     cCBNpcTextMgr *    CharacterBuilder.h   (names +0x5c "busy")
//   g_jibberSink       void *             ScriptedEvents.h     (writes the jibber flag to +0x6c)
// The cCBNpcTextMgr view is retained as a cast: it NAMES +0x5c, which CarBuilderManager.cpp otherwise reads
// as a raw `*(int *)((char *)ptr + 0x5c)` -- the same field, so the view is the only place it has a name.
// 0x00554490 is gTheGameManager.m_npcTextMgr (+0x98): the stand-alone g_npcTextMgr extern is gone
// (split-variable debt closed 2026-12-16).

#endif // LR2_NPCTEXT_H
