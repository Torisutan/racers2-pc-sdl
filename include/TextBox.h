#ifndef LR2_TEXTBOX_H
#define LR2_TEXTBOX_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base methods (InitialiseObject 0x004a2f10 / ShutDownObject 0x004a2fe0)

// Text Box.cpp — the NPC dialogue text-box system (cTextBox / cTextBoxManager). PS2 oracle: Text
// Box.cpp. PC cluster ~0x00437xxx-0x00439xxx (interleaved). Anchored via the "Text Box %d" sprintf
// format (PC 0x00541b58, referenced only inside cTextBoxManager::InitialiseObject @0x00438eb0).
//
// Mostly a thin manager over a cTextBox pool @+0x58 plus a large text-layout/jibber state machine
// (floors). The clean vein is the char-time value accessors modelled here.

// cTextBoxManager — the "Text Box Manager" cObject (0x5c bytes), vtable 0x00530a68, made in the
// game-mode setup near "Foyer Manager". RealDtor 0x00438eb0 stores the vtable + tail-calls the
// cObject base dtor (0x004a2ed0); its InitialiseObject 0x00438ec0 pools cTextBox instances.
void operator delete(void *p);                        // 0x004a41b0

// Teardown callee views (declared-only, reloc-masked): the cObject base + the pooled cTextBox sub-object @+0x58
// (its vtable slot 7 = ShutDownObject, slot 0 = scalar deleting dtor).
// The owned text-string / overlay handles were modelled here as cTBTextString / cTBOverlay; each minted a
// duplicate mangled name for one real function, so both now use the real classes (alias collapse 2026-07-30).
#include "Overlay.h"   // cOverlay (Free 0x004b2e00) + cTextString (Free 0x004b3920) -- spine owner
// The jibber speech @ cTextBox+0x70 is a cSoundEffect (GetRandomJibber returns SfxGetSound's result;
// EndJibber stops it through slot 14 = StopSound). The cTBJibber view was retired 2026-12-11.
#include "SoundEffect.h"   // cSoundEffect: StartSound (slot 13) / StopSound (slot 14)
// (2026-12-02: the cTBSub vtable view of the pooled box is retired -- cTextBox is now a real cObject subclass,
// so the manager reaches slot 0 (deleting dtor) via `delete`, slot 4 / slot 7 via cObject::InitialiseObject/ShutDownObject.)
struct cTextBox;

// cTextBoxManager -- "Text Box Manager" cObject, 0x5c bytes, vtable 0x00530a68 (PS2 __vt__15cTextBoxManager).
struct sInitTextBoxManager : sInitCObject {
    sInitTextBoxManager(const sInitCObject &base) : sInitCObject(base) {}
};

struct cTextBoxManager : cObject {
    // +0x58 the box pool. PS2 InitialiseObject / StartTextBox loop `do {...} while (i < 1)` over it with a
    // 4-byte stride, and GetObjectSize = 0x5c leaves room for exactly ONE slot. [name inferred]
    cTextBox *m_boxes[1];                             // +0x58

    cTextBoxManager(sInitTextBoxManager *init);   // 0x00438e50 (PS2 0x00340780)
    virtual ~cTextBoxManager();                       // 0x00438eb0 (??_G 0x00438e90 is compiler-emitted)
    virtual int   GetObjectSize() { return 0x5c; }                            // 0x00438e80
    void  InitialiseObject();                         // 0x00438ec0 (vtable slot 4) — build the pooled cTextBox @+0x58
    float GetDefaultTextBoxCharTime();                // 0x00439060  return 0.1f
    void  OverrideTextBoxCharTime(float t);           // 0x00439050  textbox[0]->charTime(+0x18dc) = t
    void  ShutDownObject();                           // 0x00438fa0  base shutdown + tear down the pool @+0x58
    cTextBox *StartTextBox(unsigned short *wstr, const void *p1, const void *p2,
                       int type, int flags, int a, int b);  // 0x00438fd0  claim an idle pooled box + Begin() it
    void  EndAllTextBoxes();                          // 0x00439030  end the pooled text box's jibber if active
    void  SetTextSpeed(float f);                      // 0x00439040  forward to the pooled box @+0x58
};

// cTextBox — a single dialogue box (0x18e0 bytes), made per-index ("Text Box %d") by
// cTextBoxManager::InitialiseObject. vtable 0x00530a10, cObject-derived. RealDtor 0x00437a20
// stores the vtable and tail-calls the cObject base dtor (0x004a2ed0).
// --- cTextBox::CheckForButtonString support ---------------------------------------------------
// The 3 special button-token strings the scan compares against (table @0x00541b1c, end 0x00541b28).
struct sLegoControllerMappings;             // opaque; only passed by const-ref
#include "Secondaries.h"   // cSecondaryManager + g_secondaryManager @0x00554470

// --- cTextBox::SplitUpText support -------------------------------------------------------------
// Layout constants and the two scratch buffers the word-wrapper works through. Names are the PS2
// oracle's (LR2.MAP rodata/bss labels), addresses are PC.
// The per-character name table gpGameData indexes (stride 0x14, wide name at +4) -- what "XXX" expands to.
#include "GameData.h"   // gpGameData @0x0053e3bc -- CANONICAL; do NOT re-declare (it is not a char*)
#include "Font.h"    // cLegoFontManager + g_legoFontMgr @0x005544c4 (m_fonts[4] @ +0x00)
#include "Fonts.h"   // cFont::GetCharacterWidth 0x004c3e30

#include "Point.h"   // sPoint { float x, y; }

// cTextBox -- a real cObject subclass (vtable 0x00530a10, PS2 __vt__8cTextBox), 0x18e0 bytes. Fields modelled
// 2026-12-02 from this TU's own accesses; names [inferred] from use unless noted. Unread gaps stay padding.
struct cTextBox : cObject {
    int            m_active;              // +0x058  non-zero while the box is open (End clears; pool scan tests)
    int            m_npc;                 // +0x05c  speaking NPC, a gNPCInfoTable row; -1 = none [inferred]
    int            m_jibberOnce;          // +0x060  non-zero: no new jibber when one ends [inferred]
    int            m_npcType;             // +0x064  eNPCType-ish: 2 -> JibberAngry (GetRandomJibber)
    int            m_character;           // +0x068  character index (gpGameData name/mapping rows)
    float          m_jibberPitch;         // +0x06c  1.0f by default [inferred]
    cSoundEffect  *m_jibber;              // +0x070  current jibber speech object (EndJibber stops + nulls)
    int            m_jibberIndex;         // +0x074  last jibber pick (GetRandomJibber `io`)
    float          m_jibberTime;          // +0x078  time since the last status check (EndJibber clears) [inferred]
    cOverlay      *m_overlays[11];        // +0x07c..+0xa4  freed backward by End/ShutDownObject
    cTextString   *m_extraString;         // +0x0a8
    cTextString   *m_strings[4];          // +0x0ac..+0xb8  freed backward by End/ShutDownObject
    int            m_currentString;       // +0x0bc  m_strings entry the newest line is in (UpdateObject) [inferred]
    unsigned short m_lines[0x18][0x80];   // +0x0c0  word-wrapped lines (SplitUpText, 0x100 bytes each)
    int            m_maxLines;            // +0x18c0 visible-line cap (SplitUpText clamps to it)
    int            m_numLines;            // +0x18c4 lines produced by SplitUpText
    int            m_nextLine;            // +0x18c8 next m_lines entry to show; the four are UpdateObject's [inferred]
    sPoint         m_position;            // +0x18cc top left corner
    float          m_lineTime;            // +0x18d4 time the newest line has been on
    float          m_lineDuration;        // +0x18d8 time it takes to spell it out
    float          m_charTime;            // +0x18dc per-character reveal time (InitialiseObject seeds 0.1f)

    virtual ~cTextBox();                              // 0x00437a20 (??_G 0x00437a00 is compiler-emitted)
    // 0x00438b50 -- the callee cTextBoxManager::SetTextSpeed forwards to by a DIRECT call. Named after the
    // PS2 same-TU symbol SetTextSpeed__8cTextBoxFf (LR2.MAP, Text Box.cpp), whose body the PS2 manager
    // forwarder inlines. [name inferred from the forwarder; was Fn438b50]
    void  SetTextSpeed(float f);
    // ADDED 2026-08-13 (tick 13r). Declared-only; the call site is a masked reloc.
    // **THE ORACLE NAMES THE PARAMETER TYPE `sInitTextBox`** (PS2 __ct__8cTextBoxFP12sInitTextBox), not
    // sInitCObject. Its layout is identical -- 0x34 = int + two String24 -- and cTextBoxManager::InitialiseObject
    // builds it with sInitCObject, which is what makes the codegen right. Whether sInitTextBox is a class
    // derived from sInitCObject, a typedef, or an independent declaration of the same shape is UNRESOLVED;
    // spelling it here would be an unattested guess about the relationship, so the real layout is used and the
    // oracle's name is recorded. Compare cLapTimerManager, whose twin really does say sInitCObject.
    cTextBox(sInitCObject *init);                     // 0x00437970
    virtual int   GetObjectSize() { return 0x18e0; }                            // 0x004379f0
    int   UpdateObject(float dt);                     // 0x00437ac0 [slot 6]
    // 0x00438940 (PS2 CopyOverText__8cTextBoxFPUsPUsiRiRi) -- NAMED 2026-08-01 from the SplitUpText twin.
    // Copy up to `max` wide chars of `src` into `dst`, reporting how many source units were consumed
    // (`consumed`) and how many landed in the buffer (`written`).
    void  CopyOverText(unsigned short *src, unsigned short *dst, int max, int &consumed, int &written);
    // 0x004385c0 (PS2 SplitUpText__8cTextBoxFPUsRC6sPoint) -- word-wrap `text` into the box's line array
    // (+0xc0, 0x18 lines @ 0x100 bytes); returns the total height the wrapped text needs.
    float SplitUpText(unsigned short *text, const sPoint &size);
    // 0x00438ac0 (PS2 0x00340210) scan `text` against the special-token table; on a hit, hand back that
    // token's button string through `out` and return the matched length. 0 when nothing matches.
    int   CheckForButtonString(const unsigned short *text, unsigned short *&out);
    void  End();                                      // 0x00438540 (PS2 0x33fa90)  full teardown: clear + EndJibber + free
    void  StartJibber();                              // 0x00438c40 (PS2 0x00340380)
    void  UpdateJibber(float dt);                     // 0x00438cb0 (PS2 0x00340480)
    int   CheckForDownPress();                        // 0x00438be0 (PS2 0x003402d0)
    void  EndJibber();                                // 0x00438c90 (PS2 0x340430)  stop the jibber speech object @+0x70
    // 0x00438d60 (PS2 GetRandomJibber__8cTextBoxFiRi @0x3405f0 -- LR2.MAP:4366 symbol row + LR2.MAP:18660
    // .text row, owner Text Box.cpp, size 0x188). Picks the jibber sound for NPC index `idx` and hands it
    // to a slot-17 vcall (`ff 52 44` call [edx+0x44] @0x00438e39 -- the repo's unnamed vp17,
    // include/SoundInterface.h:26). RET 8 follows that vcall immediately, so its EAX IS the result.
    // ARITY from its own tail: `c2 08 00` RET 0x8 @0x00438e42 = TWO stack args, and the mangling gives
    // their types (int, int&); `io` is both read and rewritten (3 loads + 1 store, 0x00438dc7..0x00438e01)
    // so the draw cannot repeat the previous pick. The callers pass this+0x74 (lea edx,[esi+0x74] @0x00438c63).
    // THE POINTER RETURN IS LOAD-BEARING: both callers store EAX into this+0x70 (`89 46 70` @0x00438c72 and
    // @0x00438d36) and then vcall it (`8b 10` mov edx,[eax] + `ff 52 1c` call [edx+0x1c`) -- EAX is an
    // OBJECT. It is the SAME object the byte-DONE EndJibber above models at +0x70, hence cSoundEffect * and NOT
    // a cTextBox: the value comes back from the slot-17 vcall above, never from the box pool.
    cSoundEffect *GetRandomJibber(int idx, int &io);
    // 0x00437dc0 (PS2 Begin__8cTextBoxFPUsRC6sPointRC6sPointi19eTextBoxJibberFlagsii); parameter names [inferred]
    void  Begin(unsigned short *text, const sPoint &position, const sPoint &size, int npc, int jibberFlags,
                int maxLines, int character);
    void  InitialiseObject();                         // 0x00437a30  base init + set the default char time @+0x18dc
    void  ShutDownObject();                           // 0x00437a50  free the text strings + overlays, then base shutdown
    virtual int ReInitialisable() { return 0; }   // slot 5, 0x00403910 (folded)
};

LR2_CHECK(sizeof(cTextBox) == 0x18e0);
LR2_CHECK(sizeof(cTextBoxManager) == 0x5c);

#endif // LR2_TEXTBOX_H
