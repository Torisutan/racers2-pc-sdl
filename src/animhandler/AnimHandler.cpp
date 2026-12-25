// Anim Handler.cpp — cAnimHandler (lazy-constructed global singleton). PS2 twin Anim Handler.cpp /
// cAnimHandler. Backend base. See include/AnimHandler.h. Found via tools/worklist.py; body-confirmed.

#include "AnimHandler.h"
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys()->FreeMemory (FreeAnim frees the anim data)
#include "File.h"           // cFile
#include "MathsConstants.h"

int cAnimHandler::m_ActiveHandlers;   // 0x006e4e98
cAnimHandler *cAnimHandler::m_pHandler;   // 0x006e4e9c

// The singleton's global state (counter @0x006e4e98, handler ptr @0x006e4e9c) now lives in
// include/AnimHandler.h, so src/anim/AnimMaster.cpp reaches the SAME two symbols through the header
// instead of re-declaring them under its own names.

// cAnimHandler::GetHandler()  (OG 0x004f63c0, 0x49 bytes; PS2 0x002d1eb0) — lazy singleton: on the FIRST call
// (counter @0x6e4e98 == 0) construct the handler via `new cAnimHandler()` (operator new 0x4a4190 (0xa404 bytes)
// + null-guarded ctor 0x4f6440), cache it @0x6e4e9c, bump the counter, and return the new ptr; on later calls
// just bump the counter and return the cached ptr. Body-confirmed vs PS2 0x2d1eb0.
cAnimHandler *cAnimHandler::GetHandler()
{
    if (m_ActiveHandlers == 0) {
        cAnimHandler *p = new cAnimHandler();
        m_pHandler = p;
        m_ActiveHandlers++;
        return p;
    }
    m_ActiveHandlers++;
    return m_pHandler;
}

// cAnimHandler::FreeAnim(int idx)  (OG 0x004f67e0, 0x36 bytes) — drop one reference on anim-cache entry `idx`
// (entries @+0x4, stride 0x148); when its refcount (@entry+0x11c) reaches 0, free the entry's data (@entry+0x120).
void cAnimHandler::FreeAnim(int idx)
{
    sAnimSlot *entry = &m_slots[idx];
    int rc = entry->refs - 1;
    entry->refs = rc;
    if (rc == 0) {
        cMemorySystem *sys = cMemorySystem::GetMemorySys();
        sys->FreeMemory(entry->data);
    }
}

#include "String24.h"   // String24 -- the 24-byte file-name value type
#include <string.h>
#pragma intrinsic(strcmp)   // the OG inlines the 2-bytes-at-a-time compare
#pragma intrinsic(strlen)
#pragma intrinsic(strcpy)   // and the strlen + rep-movsd copy

// cAnimHandler::SetupAnimation(char*, String24*, int)  (OG 0x004f64d0, 0x13a; PS2
// SetupAnimation__12cAnimHandlerFPcP8String24i 0x2d2070) -- body-confirmed.
// Two passes over the 0x80-slot table at +4 (stride 0x148). FIRST: look for a live slot whose name AND
// file name both already match -- that is a cache hit, so optionally activate it and return its index.
// SECOND: take the first free slot, copy the file name in, strcpy the name, mark it live with one
// reference, optionally activate, bump the handler count and return the index. -1 if the table is full.
// PS2 0x2d2070 shape: the file test is the attested inline String24::operator== (*file == slot file; the
// OG/PS2 compare slot char vs argument char and stop on the argument's NUL), the free-slot search a counted
// loop that returns from inside.
int cAnimHandler::SetupAnimation(char *name, String24 *file, int activate)
{
    sAnimSlot *e = m_slots;
    int        i = 0;
    do {
        if (e->used != 0 && strcmp(name, e->name) == 0 && *file == e->File()) {
            if (activate != 0)
                ActivateAnim(i);
            return i;
        }
        i++;
        e++;
    } while (i < 0x80);

    e = m_slots;
    for (i = 0; i < 0x80; i++, e++) {
        if (e->used == 0) {
            e->File() = *file;
            strcpy(e->name, name);
            e->used = 1;
            e->refs = 0;
            if (activate != 0)
                ActivateAnim(i);
            m_head++;
            return i;
        }
    }
    return -1;
}

// The 0x20-byte head of a .bsa animation file; the frames follow it. Name and member names [inferred] from
// cAnimHandler::ActivateAnim 0x004f6610 and what cAnimPlayer::UpdateAnim 0x004f68f0 does with the values.
struct sAnimHeader {
    char  id[0x10];
    short numFrames;        // +0x10
    short flags;            // +0x12
    float frameRate;        // +0x14
    int   numBones;         // +0x18
    float unknown1c;        // +0x1c

    // The two floats are copied through the x87 stack (0x004f6769, 0x004f6772), which VC6 does for a value that
    // comes out of an inline function.
    float GetFrameRate() const { return frameRate; }
    float GetUnknown1c() const { return unknown1c; }
};

// cAnimHandler::ActivateAnim(int idx)  (OG 0x004f6610, 0x1c1 bytes) -- take a reference on an animation. The first one
// loads the file <name><file>.bsa: the header is only needed for the slot's frame numbers, the frames stay in memory.
void cAnimHandler::ActivateAnim(int idx)
{
    sAnimSlot *slot = &m_slots[idx];
    if (slot->refs != 0) {
        slot->refs++;
        return;
    }
    slot->refs = 1;

    char path[0x100];
    strcpy(path, slot->name);
    strcpy(path + strlen(path), slot->file);
    strcpy(path + strlen(path), ".bsa");
    cFile file(path, kFileRead, 0);

    int size = file.Size();
    sAnimHeader *header = (sAnimHeader *)cMemorySystem::GetMemorySys()->GetMemory(sizeof(sAnimHeader), "ANM Header");
    slot->data = cMemorySystem::GetMemorySys()->GetMemoryHigh(size - sizeof(sAnimHeader), "ANM Body");
    file.Read(header, sizeof(sAnimHeader), 1);
    file.Read(slot->data, size - sizeof(sAnimHeader), 1);

    slot->numFrames = header->numFrames;
    slot->flags = header->flags;
    slot->numBones = header->numBones;
    slot->frameRate = header->GetFrameRate();
    slot->unknown140 = header->GetUnknown1c();
    slot->numFramesF = (float)slot->numFrames;
    slot->frameSize = slot->numBones * 16 + 0x18;
    slot->frameTime = 1.0f / slot->frameRate;
    slot->length = slot->frameTime * slot->numFramesF;
    cMemorySystem::GetMemorySys()->FreeMemory(header);
}

// cAnimHandler::~cAnimHandler()  (OG 0x004f6490, 0x36 = 54 bytes, terminator `c3` at 0x004f64c5 then ten
// 0x90 -- SIZE VERIFIED AT THE TERMINATOR, and it agrees with the PE function enumerator).
//
// ORACLE-ATTESTED BY SOURCE ORDER, one-to-one across the whole compiland. LR2.MAP's Anim Handler.cpp
// address-ordered table reads GetHandler / FreeHandler / cAnimHandler / ~cAnimHandler / SetupAnimation /
// ActivateAnim / FreeAnim, and the PC cluster runs 0x004f63c0 / 0x004f6410 / 0x004f6440 / **0x004f6490** /
// 0x004f64d0 / 0x004f6610 / 0x004f67e0. Six of those seven are already rowed and match position for
// position; the one unrowed slot is the destructor's.
//
// Release every anim slot that is still in use AND still referenced: walk the 0x80-entry table BACKWARDS
// from slot 127, testing `used` (+0x118) then `refs` (+0x11c), and calling FreeAnim on the slot index.
// The cursor is biased to the `refs` field, so `used` is read at [edi-4] -- exactly how the ctor's own
// zeroing loop addresses the same pair.
//
// SIZE RATIO NOTED, NOT HIDDEN: PS2 ~cAnimHandler is 0x94 = 148 bytes against this 54. The PC function
// only tests two fields and delegates, so the PS2 side plausibly inlines FreeAnim's body; that is an
// explanation, not a proof. The standing guard only rejects a PC body LARGER than 3x its oracle entry.
//
// 04.12.2026: now the REAL ~cAnimHandler() (the former cAnimHandlerObj::Teardown view is retired), and
// FreeHandler below is a plain `delete h` -- both stay byte-identical (the non-virtual dtor inlines no
// further; `delete` emits the dtor call + operator delete under the existing null test).

// MOVED HERE AT t250 from src/anim/AnimMaster.cpp: LR2.MAP attributes this function to the
// *Anim Handler.cpp* compiland, which is THIS TU (it already owns the other 5 rows of that
// compiland). It is a static member (the call site sets no ecx). It sits BEFORE
// ~cAnimHandler below on purpose: only the DECLARATION is visible here, so VC6 cannot
// inline the dtor into this body and change its codegen.
// cAnimHandler::FreeHandler()  (OG 0x004f6410, 0x2a bytes; PS2 0x002d1f00) — drop one reference to the shared
// anim handler; only on the last reference (count reaches 0) AND if the handler still exists, tear it down and delete it.
// The handler is loaded inside the count guard (nested ifs, not &&).
void cAnimHandler::FreeHandler()
{
    m_ActiveHandlers--;
    if (m_ActiveHandlers == 0) {
        cAnimHandler *h = m_pHandler;
        if (h != 0)
            delete h;
    }
}

cAnimHandler::~cAnimHandler()
{
    sAnimSlot *e = &m_slots[0x7f];
    int i = 0x80;
    do {
        if (e->used != 0 && e->refs != 0)
            FreeAnim(i - 1);
        i--;
        e--;
    } while (i > 0);
}

// The slot loop constructs each slot's String24 file name in place: String24::String24() 0x004a2170 (DONE,
// src/file/FileSupportGeneric.cpp) as a bare `mov ecx,esi / call` -- an explicit ctor call on the typed File() view.

// cAnimHandler::cAnimHandler()  (OG 0x004f6440, 0x42 = 66 bytes, terminator `c3` at 0x004f6481 then
// fourteen 0x90 -- SIZE VERIFIED AT THE TERMINATOR). Build the 0x80-entry anim table.
//
// THE LAYOUT IS CONFIRMED BY ARITHMETIC, not assumed: include/AnimHandler.h already models the table as
// 0x80 slots of stride 0x148 starting at this+4, with String24 `file` at slot+0x100 and used/refs at
// slot+0x118/+0x11c. That predicts the ctor touches this+0x104 (slot0's String24) and this+0x118/+0x11c
// -- and the OG does exactly that: `lea esi,[edi+104h]` for the ctor loop, and `lea eax,[edi+120h]` with
// stores to [eax-4] and [eax] for the zeroing loop. It also predicts sizeof = 4 + 0x80*0x148 = 0xA404,
// which is precisely the size GetHandler's operator new asks for.
//
// TWO SEQUENTIAL LOOPS, NOT NESTED (the triage rule rejects nesting, not repetition), and both are
// written as DOWN-counters because the OG uses `dec ebx / jnz` and `dec ecx / jnz` rather than a compare
// against a limit.
//
// The two loops stay hand-written over m_slots (sAnimSlot is POD, see include/AnimHandler.h), so no implicit
// member-array construction is emitted.
cAnimHandler::cAnimHandler()
{
    sAnimSlot *s = m_slots;
    for (int i = 0x80; i != 0; i--) {
        s->File().String24::String24();
        s++;
    }

    sAnimSlot *e = m_slots;
    m_head = 0;
    for (int j = 0x80; j != 0; j--) {
        e->used = 0;
        e->refs = 0;
        e++;
    }
}

