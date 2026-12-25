#ifndef LR2_ANIMHANDLER_H
#define LR2_ANIMHANDLER_H
#include "LayoutCheck.h"

// Anim Handler.cpp — cAnimHandler, a lazy-constructed global singleton (size 0xa404). PS2 oracle: Anim
// Handler.cpp / cAnimHandler (LR2.MAP). PC GetHandler @0x004f63c0. Found via tools/worklist.py, body-confirmed
// vs PS2 0x2d1eb0. The class is modelled sized-only (char pad to 0xa404) so `new cAnimHandler()` emits
// operator new(0xa404) + the null-guarded ctor call, matching the OG.

// One slot of the handler's 0x80-entry table (stride 0x148), starting at cAnimHandler+4:
//   +0x000  char name[0x100]   the anim's name (strcpy'd in)
//   +0x100  String24 file      the source file name
//   +0x118  int used           0 = free slot
//   +0x11c  int refs           reference count
struct String24;

struct sAnimSlot {
    char     name[0x100];   // +0x000
    char     file[0x18];    // +0x100  (a String24 by value)
    int      used;          // +0x118
    int      refs;          // +0x11c
    void    *data;          // +0x120  the loaded anim block; cAnimHandler::FreeAnim releases it at 0 refs
    int      flags;         // +0x124  bit 0: the first bone's own movement is left out [inferred]
    int      numBones;      // +0x128  [inferred: a frame has one 16-byte rotation for each]
    int      numFrames;     // +0x12c  [inferred: UpdateAnim wraps the frame number at it]
    float    numFramesF;    // +0x130  the same as a float
    int      frameSize;     // +0x134  bytes in a frame
    float    frameRate;     // +0x138  [inferred: cWalkerSkeleton::ProcessFootsteps scales the 30.0f reference
                            //         rate by it to turn cAnimPlayer::m_time into footstep time]
    float    frameTime;     // +0x13c  1 / frameRate
    float    unknown140;    // +0x140  from the file header
    float    length;        // +0x144  anim length in seconds [inferred: cScriptActor StartScript/SetNextAnim
                            //         read it via cAnimPlayer::m_entry and divide it by the play speed]
    // `file` is stored as raw chars so sAnimSlot stays POD (a String24 member would give the slot table a
    // compiler-generated construction loop in cAnimHandler's ctor). This is the typed view of it that
    // cAnimMaster::FindAnimationID compares with String24::operator== (inline).
    String24 &File() { return *(String24 *)file; }
};
LR2_CHECK(sizeof(sAnimSlot) == 0x148);

struct cAnimHandler {
    static int           m_ActiveHandlers;   // 0x006e4e98  uses of the handler (LR2.MAP names)
    static cAnimHandler *m_pHandler;         // 0x006e4e9c

    // 2026-11-27 (raw cleanup, matcher-11): the former `char _pad[0xa404]` split into the two members it
    // always covered -- LAYOUT-IDENTICAL (4 + 0x80*0x148 = 0xa404, asserted below), so `new cAnimHandler()`
    // still emits operator new(0xa404). cAnimMaster indexes m_slots[id] (the old `handler + id*0x148 + 4`).
    int       m_head;            // +0x0000  TODO: meaning not attested
    sAnimSlot m_slots[0x80];     // +0x0004  the anim table (0x80 entries, stride 0x148)
    cAnimHandler();                        // 0x004f6440
    ~cAnimHandler();                       // 0x004f6490 (PS2 ~cAnimHandler, non-virtual) FreeAnim every live slot
    static cAnimHandler *GetHandler();     // 0x004f63c0  lazy singleton accessor
    static void FreeHandler();             // 0x004f6410 (PS2 0x002d1f00) drop one use; the last one deletes the handler
    void FreeAnim(int idx);                // 0x004f67e0 [DONE base; ORACLE-ATTESTED t237:
                                           //  FreeAnim__12cAnimHandlerFi] drop one ref on entry
                                           // idx (stride 0x148), free its data via the memory system at 0 refs
    int  SetupAnimation(char *name, String24 *file, int activate);   // 0x004f64d0 (PS2 0x2d2070)
    void ActivateAnim(int idx);            // 0x004f6610 (PS2 0x2d21f0)
};
LR2_CHECK(sizeof(cAnimHandler) == 0xa404);

#endif // LR2_ANIMHANDLER_H
