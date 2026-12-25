// Anim Master.cpp - cAnimMaster. PS2 twin Anim Master.cpp / cAnimMaster. Backend base.

#include "AnimMaster.h"
#include "Skeleton.h"     // cSkeleton -- the owner's m_skelFlags / m_animBufSize (skeleton spine 27.11.2026)
#include "MathsConstants.h"
#include "Bone.h"         // cBone (the owner's bone array)
#include "File.h"         // cFile -- SetupAllAnimsInSkeleton reads the skeleton file
#include "String24.h"     // String24(const char*) 0x004a2130
#include <string.h>       // strlen / strcpy (inlined repne scasb / rep movs)

extern void *operator new(unsigned int size);                  // 0x004a4190

// cAnimMaster::InitialiseObject()  (OG 0x004c5230, 0xa5; PS2 InitialiseObject__11cAnimMasterFv, slot 4) --
// base-init, read the anim count from the owner (@+0x5c ->+0x190), reserve the QSpace buffer (count<<4), build
// the 4 per-slot anim buffers (@+0x90), grab the anim handler (@+0xa0), run the two setup helpers, then seed
// the state fields (+0x84=2, +0x88=0, +0x8c=1.0f).
void cAnimMaster::InitialiseObject()
{
    cObject::InitialiseObject();                    // cObject::InitialiseObject 0x004a2f10 (real base init)
    m_animBufSize = m_owner->m_animBufSize;
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    m_frame.quats = (Quaternion *)ms->GetMemoryHigh(m_animBufSize << 4, "QSpace for anim master");
    for (int i = 0; i < 4; i++)
        m_elems[i] = new cAnimPlayer(m_animBufSize);
    m_handler = cAnimHandler::GetHandler();
    SetupAllAnimsInSkeleton();
    ActivateAllAnims();
    m_mode = 2;
    m_runState = 0;
    m_speed = 0x3f800000;                           // 1.0f, stored as the raw dword (see m_speed)
}

// cAnimMaster::UpdateObject(float)  (OG 0x004c5340, 0x5e; PS2 0x002d0c70, vtable slot 6) -- the per-frame
// tick. Mode 2 runs the auto animation first and falls into mode 1; every other mode returns 0.
//
// SHAPES PINNED FROM THE OG (--dump-og), ALL LOAD-BEARING:
//  (1) A `switch` whose case 2 falls into case 1 (PS2 twin): `dec eax / jz <case 1> / dec eax / jz <case 2>`.
//  (2) THE 0x4000 FLAG IS A BYTE-GRANULAR READ-MODIFY-WRITE. The OG reads the whole dword
//      (`mov ecx,[eax+396]`) but tests and clears through CH: `test ch,64` / `and ch,191`. Keep the
//      field a 32-bit int and mask with 0x4000 -- MSVC picks the CH form itself.
//  (3) `dt` IS FORWARDED, NOT USED. It is loaded once into a CALLEE-SAVED register (`mov ebx,[esp+8]`)
//      because it is passed on to two different callees across an intervening call.
//
// `reset` is seeded to 0 before the flag test so the
// not-set path still has a value to pass on -- both callees receive it.
int cAnimMaster::UpdateObject(float dt)
{
    switch (m_mode) {
    case 2:
        ProcessAutoAnimation(dt);
    case 1: {
        int reset = 0;
        if (m_owner->m_skelFlags & 0x4000) {
            m_owner->ClearAnimReset();
            reset = 1;
        }
        ProcessActiveAnims(dt, reset);
        BlendActiveAnims(reset);
        return 1;
    }
    }
    return 0;
}

// cAnimMaster::ProcessActiveAnims(float, int)  (OG 0x004c5750, 0x32) -- the first of the two per-frame slot walks
// UpdateObject drives: advance every non-idle anim slot (@+0x90) by dt, forwarding the reset flag. Same
// strength-reduced do-while cursor over the 4-element array as ResetAnimations directly below, which is why
// it is written as that sibling's shape. (PS2 0x002d1260.)
void cAnimMaster::ProcessActiveAnims(float dt, int reset)
{
    for (int i = 0; i < 4; i++)
        if (m_elems[i]->m_active != 0)
            m_elems[i]->UpdateAnim(dt, reset);
}

// cAnimMaster::ProcessAutoAnimation(float)  (OG 0x004c5b50, 0x36 bytes, `ret 4` at 0x004c5b83 then TEN `90`) --
// latch the master into the RUN state, ONCE: if the state word @+0x88 is not already 1, bind "RUN_LOOP"
// into slot 0, push the stored speed @+0x8c into slot 0's manual speed, and set @+0x88 to 1.
// PS2 0x002d17b0, the same steps.
//
// **THE FLOAT PARAMETER IS DEAD.** Nothing in the body reads `[esp+K]`; the `ret 4` is its only trace.
// AnimMaster.h already declares it as `float dt`, and a dead argument still costs the callee cleanup, so
// the declaration is kept as-is rather than "corrected" to nullary.
//
// **"RUN_LOOP" WAS READ FROM THE BYTES at 0x00542330** -- and its pool neighbour at 0x0054233c is
// "IDLE_LOOP", the string 34x used for ModeInitStanding. The two sit adjacent, which is a nice
// cross-check that the pool offset is right.
//
// **THE GUARD IS A SWITCH, NOT AN `if`.** The OG loads the state word into EAX, `dec`s it and branches on
// ZF -- `mov reg,mem` / `sub reg,K` / `jz` is VC6's dispatch shape for a small switch on the selector, with
// K the lowest case label (here 1, so the subtract degenerates to `dec`). An `if (state != 1)` folds the
// whole test into `cmp dword ptr [esi+0x88],1` and never materialises the register, which is exactly the
// one-instruction residual 35b parked at 90.3 (and a named local for the field folded straight back).
void cAnimMaster::ProcessAutoAnimation(float dt)
{
    switch (m_runState) {
    case 1:
        break;
    default:
        InitAnimIntoSlot("RUN_LOOP", 0);
        SetManualSpeed(0, m_speedF);
        m_runState = 1;
        break;
    }
}

// cAnimMaster::ResetAnimations()  (OG 0x004c5790, 0x39; PS2 ResetAnimations__11cAnimMasterFv) -- reset each of
// the 4 active anim slots (@+0x90) whose element is non-idle, then clear the manual-blend field (+0x88) if the
// mode (+0x84) is 2.
void cAnimMaster::ResetAnimations()
{
    for (int i = 0; i < 4; i++)
        if (m_elems[i]->m_active != 0)
            m_elems[i]->ResetAnim();
    if (m_mode == 2)
        m_runState = 0;
}

// The animation-list blob SetupAllAnimsInSkeleton reads (the skeleton file's contents, or the buffer handed
// to the ctor): +0x18 the number of animations, +0x1c the byte offset of a table of 0x20-byte name records.
// Both binaries read exactly these two fields (PS2 0x2d0d20 lw +0x18/+0x1c, PC 0x004c540a/0x004c5417) and
// step the table by 0x20. Type and field names [inferred]: no oracle symbol; the first 0x18 bytes are untouched here.
struct sAnimListHeader {
    int  unknown[6];     // +0x00  not read by this compiland
    int  numAnims;       // +0x18  -> cAnimMaster::m_numAnims
    int  entryOffset;    // +0x1c  byte offset of the sAnimListEntry table from the blob start
};
struct sAnimListEntry {
    char name[0x20];     // +0x00  animation name, handed to String24(const char*)
};

// cAnimMaster::SetupAllAnimsInSkeleton()  (OG 0x004c53a0, 0x150; PS2 SetupAllAnimsInSkeleton__11cAnimMasterFv
// 0x2d0d20) -- with no ctor-supplied blob, read the owner skeleton's file into a temporary buffer; then
// register every listed animation with the handler, using the skeleton file's directory (up to and incl.
// the last '\\') as the search path. A temporary buffer is freed again; the blob pointer is cleared.
// Statement shape from the PS2 twin (strlen + last-backslash scan, cut = 0 / last + 1, strcpy + truncate,
// String24 temp per entry).
void cAnimMaster::SetupAllAnimsInSkeleton()
{
    unsigned char *data;
    if (m_animData == 0) {
        cFile file(m_owner->m_skeletonFile.name, kFileRead, 0);
        int size = file.Size();
        data = (unsigned char *)cMemorySystem::GetMemorySys()->GetMemoryHigh(size, "ANIMMASTER buffer");
        file.Read(data, size, 1);
    } else {
        data = m_animData;
    }
    m_numAnims = ((sAnimListHeader *)data)->numAnims;
    sAnimListEntry *entry = (sAnimListEntry *)(data + ((sAnimListHeader *)data)->entryOffset);

    int len = strlen(m_owner->m_skeletonFile.name);
    int last = 0;
    for (int i = 0; i < len; i++) {
        if (m_owner->m_skeletonFile.name[i] == '\\')
            last = i;
    }
    if (last > 0)
        last++;
    else
        last = 0;
    char path[256];
    strcpy(path, m_owner->m_skeletonFile.name);
    path[last] = 0;

    for (int j = 0; j < m_numAnims; j++) {
        String24 name(entry->name);
        m_animIds[j] = m_handler->SetupAnimation(path, &name, 0);
        entry++;
    }
    if (m_animData == 0)
        cMemorySystem::GetMemorySys()->FreeMemory(data);
    m_animData = 0;
}

// cAnimMaster::ActivateAllAnims()  (OG 0x004c54f0, 0x37) -- the mirror image of FreeAllAnims directly below:
// walk the SAME index list @+0xa8 with the SAME count @+0xa4, but FORWARD, and ACTIVATE each animation
// through the handler @+0xa0 instead of releasing it. Run once from InitialiseObject.
// The count @+0xa4 is RE-READ every iteration (the OG reloads it into eax inside the loop), and the handler
// @+0xa0 is likewise reloaded per iteration, exactly as FreeAllAnims does. PS2 0x002d0ec0.
void cAnimMaster::ActivateAllAnims()
{
    for (int i = 0; i < m_numAnims; i++)
        m_handler->ActivateAnim(m_animIds[i]);
}

// cAnimMaster::FreeAllAnims()  (OG 0x004c5530, 0x30 bytes) — drop a reference on every active animation the
// master holds: walk the index list @+0xa8 (count @+0xa4) back-to-front and call the anim handler (@+0xa0,
// reloaded each iteration) to release entry [idx]. The handler frees the entry's data once its refcount hits 0.
void cAnimMaster::FreeAllAnims()
{
    int i = m_numAnims - 1;
    for (; i >= 0; i--)
        m_handler->FreeAnim(m_animIds[i]);
}

// cAnimMaster::ShutDownObject()  (OG 0x004c52e0, 0x53 bytes; PS2 0x002d0bf0, vtable slot 7) — free every
// animation + the anim handler, delete the 4 anim-player slots (@+0x90..+0x9c, walked BACKWARD from +0x9c,
// each null-checked before dtor+delete), hand the @+0x7c buffer back to the memory system, then run the
// cObject base teardown.
void cAnimMaster::ShutDownObject()
{
    FreeAllAnims();
    cAnimHandler::FreeHandler();
    for (int i = 3; i >= 0; i--)
        delete m_elems[i];
    cMemorySystem *ms = cMemorySystem::GetMemorySys();
    ms->FreeMemory(m_frame.quats);
    cObject::ShutDownObject();                      // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
}

// cAnimMaster::~cAnimMaster()  (OG 0x004c5220, 0x0b bytes; PS2 0x2d0ac0) -- nothing of its own to tear down: the
// compiler restores the vtable (0x00536604) and tail-jumps to ~cObject 0x004a2ed0. The ??_G scalar deleting
// destructor 0x004c5200 (vtable slot 0) is the compiler's own, emitted with the vtable in this TU.
cAnimMaster::~cAnimMaster()
{
}

// --- manual-animation slot accessors (Anim Master.cpp). Slot array @+0x90 (see cAnimPlayer). ---

// cAnimMaster::StopAnim(int)  (OG 0x004c5680, 0x14 bytes; oracle `StopAnim__11cAnimMasterFi`) — reset slot i's first field.
void cAnimMaster::StopAnim(int i)
{
    Elem(i)->m_active = 0;
}

// cAnimMaster::SetManualParameters(int, float, float, float)  (OG 0x004c56a0, 0x1c bytes) — store the manual
// X/Y params into slot i's +0xc/+0x10. `ret 0x10` = 4 stack args; the 4th is passed but never read.
void cAnimMaster::SetManualParameters(int i, float speed, float blend, float /*unused*/)
{
    cAnimPlayer *e = Elem(i);
    e->m_speed = speed;
    e->m_blend = blend;
}

// cAnimMaster::SetManualSpeed(int, float)  (OG 0x004c56c0, 0x15 bytes) — store the manual speed @+0xc.
void cAnimMaster::SetManualSpeed(int i, float v)
{
    Elem(i)->m_speed = v;
}

// cAnimMaster::SetAnimBlend(float, int)  (OG 0x004c56e0, 0x15 bytes) — store the blend @+0x10. Note the
// VALUE-FIRST arg order (blend at [esp+4], index at [esp+8]).
void cAnimMaster::SetAnimBlend(float blend, int i)
{
    Elem(i)->m_blend = blend;
}

// cAnimMaster::GetAnimBlend(int)  (OG 0x004c5700, 0x11 bytes) — read slot i's blend @+0x10 as a float.
float cAnimMaster::GetAnimBlend(int i)
{
    return Elem(i)->m_blend;
}

// cAnimMaster::SetManualBlend(float)  (OG 0x004c5720, 0x23 bytes; PS2 0x002d1230) -- slot 0 gets the blend, slot 1 the
// rest. 1.0f is a literal: retail works out the difference before it stores the blend.
void cAnimMaster::SetManualBlend(float blend)
{
    m_elems[0]->m_blend = blend;
    m_elems[1]->m_blend = 1.0f - blend;
}

// cAnimMaster::InitAnimIntoSlot(char*, int)  (OG 0x004c55f0, 0x44 bytes; PS2 InitAnimIntoSlotFPci) —
// resolve an animation NAME to its id and bind it into one of the player slots. The slot's player comes
// from the pointer array at +0x90 (Elem), and the loader entry it is handed lives in the table at +0xa0
// with a 0x148 stride, offset +4 into the entry. Both blend and speed are the LITERAL 1.0f -- they arrive
// as `push 0x3f800000` twice, i.e. immediates, not pooled constants.
// The slot player is READ BEFORE the call that produces the id, which is why Elem(slot) is a local
// evaluated first rather than inlined into the Activate call.
void cAnimMaster::InitAnimIntoSlot(char *name, int slot)
{
    cAnimPlayer *player = Elem(slot);
    int animId = FindAnimationID(name, 1);
    player->Activate(&m_handler->m_slots[animId], 1.0f, 1.0f);
}

// cAnimMaster::InitAnimIDIntoSlot(int, int)  (OG 0x004c5640, 0x32 bytes; PS2 InitAnimIDIntoSlot__11cAnimMasterFii)
// — the id-taking counterpart of InitAnimIntoSlot above: no name lookup, just bind an already-resolved
// animation id into a slot. Same 0x148-stride table at +0xa0, same +4 into the entry, same literal 1.0f
// blend and speed.
// WRITTEN INLINE WITH NO LOCAL, unlike InitAnimIntoSlot: here the OG computes the entry pointer FIRST and
// loads Elem(slot) LAST, immediately before the call, which is exactly what a plain
// `Elem(slot)->Activate(entry, 1.0f, 1.0f)` emits. InitAnimIntoSlot needs the local only because its
// second argument comes from a CALL that would otherwise clobber the receiver's evaluation order.
void cAnimMaster::InitAnimIDIntoSlot(int animId, int slot)
{
    Elem(slot)->Activate(&m_handler->m_slots[animId], 1.0f, 1.0f);
}

#include "String24.h"   // String24(const char*) 0x004a2130 + the INLINE operator== this search uses

// cAnimMaster::FindAnimationID(char*, int)  (OG 0x004c5560, 0x85 bytes; PS2 FindAnimationID__11cAnimMasterFPci)
// — the name->id lookup InitAnimIntoSlot above calls. Copy the name into a 24-byte String24 on the stack,
// then walk the loaded-animation id list at +0xa8 (count at +0xa4), and for each one compare the entry's
// name -- which lives at +0x104 inside the same 0x148-stride table at +0xa0 that the two Init* functions
// index -- against the copy. Return the id on a hit, -1 on exhaustion.
// THE SECOND PARAMETER IS DEAD: the OG never reads [esp+0x24], but `ret 8` proves it is declared. Kept.
// The comparison is String24::operator==, DEFINED INLINE in include/String24.h precisely because every PC
// use site inlines it; that body's `o.d[i] != d[i]` operand order is what puts the copy's char in dl and
// the table entry's in memory, so the entry must be the LEFT operand here.
int cAnimMaster::FindAnimationID(char *name, int flag)
{
    String24 want(name);
    int count = m_numAnims;
    for (int i = 0; i < count; i++) {
        int idx = m_animIds[i];
        if (want == m_handler->m_slots[idx].File())
            return m_animIds[i];
    }
    return -1;
}

// cAnimMaster::cAnimMaster(cSkeleton *, unsigned char *)  (OG 0x004c51b0, 0x3b bytes; PS2 0x002d0a20)
cAnimMaster::cAnimMaster(cSkeleton *owner, unsigned char *animData)
    : cObject(7, 0, 0)
{
    m_owner = owner;
    owner->m_animMaster = this;
    m_animData = animData;
}

// cAnimMaster::BlendActiveAnims(int)  (OG 0x004c57d0, 0xe8 bytes; PS2 0x002d1360) -- give the skeleton the pose of
// the one running player, or the running players' poses mixed by weight.
void cAnimMaster::BlendActiveAnims(int reset)
{
    cAnimPlayer *players[4];
    float blends[4];
    int count = 0;

    for (int i = 0; i < 4; i++) {
        cAnimPlayer *player = m_elems[i];
        if (player->m_active != 0) {
            float blend = player->m_blend;
            if (blend > 0.0f) {
                blends[count] = blend;
                players[count] = player;
                count++;
            }
        }
    }

    if (count == 0)
        return;
    if (count == 1) {
        ApplyFrameToSkeleton(reset, players[0]);
        return;
    }

    float total = blends[0];
    for (int j = 1; j < count; j++) {
        total += blends[j];
        float t = 1.0f - 1.0f / total * blends[j];
        if (j == 1)
            BlendTwoFrames(players[0]->m_frame, players[1]->m_frame, t, reset);
        else
            BlendTwoFrames(m_frame, players[j]->m_frame, t, reset);
    }
    ApplyFrameToSkeleton(reset, 0);
}

// cAnimMaster::ApplyFrameToSkeleton(int, cAnimPlayer *)  (OG 0x004c58c0, 0xeb bytes; PS2 0x002d14f0) -- copy one
// player's frame, or without a player the blended one, into the skeleton.
void cAnimMaster::ApplyFrameToSkeleton(int reset, cAnimPlayer *player)
{
    Vector pos;
    Vector move;
    Quaternion *quats;

    m_owner->m_skelFlags |= 1;
    cBone *bones = m_owner->m_animBuf;
    if (player == 0) {
        pos = m_frame.rootPos;
        move = m_frame.rootMove;
        quats = m_frame.quats;
    } else {
        pos = player->m_frame.rootPos;
        move = player->m_frame.rootMove;
        quats = player->m_frame.quats;
    }
    m_owner->m_rootPos = pos;
    m_owner->m_rootMove = move;
    if (reset != 0) {
        int count = m_animBufSize;
        for (int i = 0; i < count; i++) {
            bones->localRotation = *quats;
            bones++;
            quats++;
        }
    }
}

// cAnimMaster::BlendTwoFrames(sAnimFrame &, sAnimFrame &, float, int)  (OG 0x004c59b0, 0x199 bytes; PS2
// 0x002d15b0) -- mix two frames into the master's own; `weight` is the first one's share.
void cAnimMaster::BlendTwoFrames(sAnimFrame &frame1, sAnimFrame &frame2, float weight, int reset)
{
    float rest = 1.0f - weight;

    Vector pos;
    pos.x = weight * frame1.rootPos.x;
    pos.y = weight * frame1.rootPos.y;
    pos.z = weight * frame1.rootPos.z;
    pos.x += rest * frame2.rootPos.x;
    pos.y += rest * frame2.rootPos.y;
    pos.z += rest * frame2.rootPos.z;

    Vector move;
    move.x = weight * frame1.rootMove.x;
    move.y = weight * frame1.rootMove.y;
    move.z = weight * frame1.rootMove.z;
    move.x += rest * frame2.rootMove.x;
    move.y += rest * frame2.rootMove.y;
    move.z += rest * frame2.rootMove.z;

    m_frame.rootPos = pos;
    m_frame.rootMove = move;

    if (reset != 0) {
        Quaternion *quats1 = frame1.quats;
        int count = m_animBufSize;
        Quaternion *out = m_frame.quats;
        Quaternion *quats2 = frame2.quats;

        if (weight == 1.0f) {
            for (; count > 0; count--) {
                *out = *quats1;
                out++;
                quats1++;
            }
        } else if (weight == 0.0f) {
            for (; count > 0; count--) {
                *out = *quats2;
                out++;
                quats2++;
            }
        } else {
            for (; count > 0; count--) {
                out->LinearInterpolatation(*quats1, *quats2, weight);
                out++;
                quats1++;
                quats2++;
            }
        }
    }
}
