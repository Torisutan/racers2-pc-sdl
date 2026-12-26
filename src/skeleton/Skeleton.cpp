// skeleton.cpp — cSkeleton. PS2 twin skeleton.cpp / cSkeleton. Backend base.

#include "Skeleton.h"
#include "PortableMaths.h"
#include "SkinProcess.h"
#include "PlatformSpecificAccelerator.h"
#include "Maths.h"       // Vector (SetExternalForce)
#include "AnimMaster.h"   // cAnimMaster (virtual ShutDownObject slot 7 + virtual dtor) -- the owned m_animMaster
#include "GenMobile.h"   // cGeneralMobile::ShutDownObject base teardown (0x4bcef0) + operator delete (0x4a41b0)
#include <math.h>
#include "MathsConstants.h"
#include "Skeleton.h"
#include "File.h"
#include "MemorySystem.h"
#include "Models.h"      // cModel::m_skin
#include "RenderObject.h"
#include "GameLoopTimeController.h"
#include "SubFrame.h"
#include "Bone.h"        // cBone -- RefreshSkeletonForNewFrame walks the bone array



// cSkeleton::PreRenderFunc()  (OG 0x004c1e70) -- skin the attached model if the skeleton moved since the last draw.
// The platform accelerator gets the first try; when it returns 0 the skin does the work itself.
void cSkeleton::PreRenderFunc()
{
    m_skelFlags |= 0x4000;
    const bool between = (m_skelFlags & 0x1000) && GetBoneSubFrame() != 0.0f;      // port
    if (between) {
        m_attachment->dirty = 1;
        m_skelFlags |= 0x2000;
    }
    if ((m_skelFlags & 0x2000) && (m_skelFlags & 0x1000))   // retail also asks for (flags & 4) != 1, which is always true
    {
        if (m_attachment)
        {
            if (!GetPlatformSpecificAccelerator()->SkeletalPreRender(m_attachment))
            {
                m_attachment->ProcessBlendVertices();
                m_attachment->UpdateModel();
            }
        }
        if (between)
            m_attachment->dirty = 1;        // port: the step itself is still to be written, also if the bones stand still then
        else
            m_skelFlags &= ~0x2000u;
    }
}

// cSkeleton::SetExternalForce(Vector&)  (OG 0x004c24b0, 0x30 bytes; PS2 0x0021ffc0) — store the external
// force vector @+0x288 (3 dwords) and set the "external force active" flag bit 0x20000 @+0x18c. Body-confirmed
// vs PS2 0x21ffc0. Found via tools/worklist.py.
void cSkeleton::SetExternalForce(Vector &f)
{
    m_externalForce = f;
    m_skelFlags |= 0x20000;
}

// cSkeleton::ShutDownObject()  (OG 0x004c2280, 0x34 bytes; PS2 0x0021fd00) — run the cGeneralMobile base
// teardown (0x4bcef0), shut down the cached sub-object @+0x1e4 (vtable slot 7 ShutDown; then, if non-null,
// slot 0 = its scalar-deleting dtor with flag 1 -> delete it), and free the block @+0x194. Body-confirmed
// vs PS2 0x21fd00 (PS2 uses a 2-level vtable + delete[]; the PC codegen is the byte target). Via worklist.py.
void cSkeleton::ShutDownObject()
{
    cGeneralMobile::ShutDownObject();
    m_animMaster->ShutDownObject();
    delete m_animMaster;
    delete[] m_animBuf;
}

// cSkeleton::RefreshSkeletonForNewFrame()  (OG 0x004c22c0, 0x1e4; PS2 0x0021fd70) -- rebuild every bone's world
// rotation and position from its local ones: the root bone is offset by the skeleton's root position, each
// later bone is turned by its parent's rotation and added to its parent's position. A bone whose parent is
// the bone just done reuses the running rotation and position instead of reloading them.
void cSkeleton::RefreshSkeletonForNewFrame()
{
    Matrix turn;
    cBone *bone = m_animBuf;
    Vector position = bone->localPosition;
    Quaternion rot = bone->localRotation;
    position += m_rootPos;
    bone->rot = rot;
    bone->pos = position;
    Vector parentPos = position;
    for (int i = 1; i < m_animBufSize; i++) {
        bone++;
        position = bone->localPosition;
        if (bone->parentIndex != i - 1) {
            cBone *parent = &m_animBuf[bone->parentIndex];
            rot = parent->rot;
            parentPos = parent->pos;
        }
        turn = rot;
        position *= turn;
        position += parentPos;
        rot *= bone->localRotation;
        bone->rot = rot;
        bone->pos = position;
        parentPos = position;
    }
}
// port: keep the bones of the last step; they lie behind those of this one.
void cSkeleton::StoreOldBones()
{
    for (int i = 0; i < m_animBufSize; i++) {
        m_animBuf[m_animBufSize + i].rot = m_animBuf[i].rot;
        m_animBuf[m_animBufSize + i].pos = m_animBuf[i].pos;
    }
}

// port: how far back the picture is from the bones: 0 if these have not moved with the last step, as nothing lies between then.
float cSkeleton::GetBoneSubFrame() const
{
    return cGameLoopTimeController::GetLoopTimeController().m_f4 == m_bonesStep + 1 ? gSubFrame : 0.0f;
}

void cSkeleton::GetSubFrameBone(int index, Matrix &rotation, Vector &position) const
{
    const cBone &bone = m_animBuf[index];
    const float back = GetBoneSubFrame();
    if (back == 0.0f) {
        rotation = bone.rot;
        position = bone.pos;
    } else {
        const cBone &old = m_animBuf[m_animBufSize + index];
        Quaternion turn;
        turn.LinearInterpolatation(old.rot, bone.rot, back);
        rotation = turn;
        position.LinearInterpolation(old.pos, bone.pos, back);
    }
}

#include <new>

// cRegisterSkeleton::MakeGameObj(int, void*)  (OG 0x004c2d90, 0x25 bytes) — allocate a cSkeleton (0x2a4 = its
// GetObjectSize) and construct from init data; null on alloc fail. Correlated to PS2 by unique size 0x2a4.
void *cRegisterSkeleton::MakeGameObj(int /*version*/, void *initData)
{
    return new cSkeleton(*(sInitSkeleton *)initData);
}

// PS2 0x00220b70
int cRegisterSkeleton::GetVersionNum()
{
    return 1;
}

// cRegisterSkeleton::cRegisterSkeleton()  (OG 0x004c2d70, 0x1a bytes; `ret` at 0x004c2d89, then SIX `90`
// before MakeGameObj at 0x004c2d90). ORACLE: LR2.MAP lists gRegisterSkeleton and pRegisterSkeleton in
// `skeleton.cpp`, this TU.
//
// The same 0x1a five-instruction idiom already byte-matched for cRegisterMiniFig (0x0043c590),
// cRegisterFlare (0x0043c5e0) and cRegisterFlareCircle (0x0043c730): run the cClassRegistration base
// ctor with the registry name, then overwrite the base vtable with this class's own.
//
// The pushed literal is at 0x0054a63c and READS "cSkeleton" -- found by searching the image for that
// string and then for the `push` of its address, which is what located this function at all.
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// **THE GLOBAL IS AT 0x0067a3f8 -- NOWHERE NEAR the 0x0056ccb0 registry pool that holds cRegisterMiniFig
// / cRegisterFlare / cRegisterFlareCircle. The registry objects are not pooled together.**

inline cRegisterSkeleton::cRegisterSkeleton()
    : cClassRegistration("cSkeleton")
{
}

cRegisterSkeleton gRegisterSkeleton;   // 0x0067a3f8
cClassRegistration *pRegisterSkeleton = &gRegisterSkeleton;   // 0x0054a620

// cSkeleton::HeadOverride(int)  (OG 0x004c26e0, 0x84 bytes; PS2 HeadOverride__9cSkeletonFi 0x00220240)
// -- turn the head look-override on or off. Only acts while the head bone index (+0x198) is valid.
// Enabling resets the look rotation to IDENTITY (axis 0,0,0 / w 1.0f) at +0x1bc, sets the override flag
// (+0x1b4 = 1) and the blend weight (+0x1cc = 1.0f); disabling just clears the flag.
// Body-confirmed 1:1 vs PS2 0x220240. Same 16-byte quaternion-by-value shape that byte-matched in
// cLegoCarBrick::GetInitOrientation 0x00440070 -- the axis is a Vector VALUE, not three loose stores.
void cSkeleton::HeadOverride(int on)
{
    if (m_headBone >= 0) {
        if (on != 0) {
            m_headLook = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
            m_headMode = 1;
            m_headBlend = 1.0f;
            return;
        }
        m_headMode = 0;
    }
}

// cSkeleton::SetHeadMaxViewAngle(float) (OG 0x004c2770, PAL 0x002202d0).
void cSkeleton::SetHeadMaxViewAngle(float degrees)
{
    m_headMaxViewCos = (float)Cos(PI * degrees / 180.0f);
}

// cSkeleton::SetSkeletonDisplayOff(int)  (OG 0x004c1e10, 0x5d bytes, 28 instructions; PS2
// cSkeleton::SetSkeletonDisplayOff(int) 0x0021F6D0 size 0xE8 -- LR2.MAP:14011, compiland skeleton.cpp,
// (func,global) LR2.MAP:2758; ratio 0x5d/0xE8 = 0.40). __thiscall, one stack arg (`ret 4`).
// Clears or sets the display bit 8 of the flag word @+8 and bit 2 of the flag word @+0x18c, and in the
// OFF path also raises 0x2000000 in @+8. Both arms end in their own `ret 4`, which is why the +0x18c
// read-modify-write appears TWICE in the body rather than once after the if/else.
// The flag word is read BEFORE the branch (`mov eax,[ecx+8]` sits between the `test eax,eax` and the
// `jz`), so the load is hoisted above the if.
// The `test al,8 / store / jnz` trio inside each arm is the tree's documented redundant-test-store idiom
// (same shape as cLegoMiniFig::ChangeMiniFigMode 0x0044f6e0 and tu_00487860): the assignment result is
// re-tested after being stored, and the 0x2000000 block that follows is REACHED in the OFF path (the
// re-test is always false after the bit was cleared) and NEVER reached in the ON path (always true after
// the bit was set). Both facts are visible in the branch polarities and are reproduced here deliberately.
// BYTE-IDENTICAL 06.12.2026: that whole idiom is the inlined cObjectControl::SetSleepingRender(int) (LR2.MAP
// address-less inline) on bitfield m_State.sleepRender, value first -- see cHUDManager::SetHUDArrowEnabled.
void cSkeleton::SetSkeletonDisplayOff(int on)
{
    if (on) {
        m_State.SetSleepingRender(1);
        m_skelFlags |= 4;
    } else {
        m_State.SetSleepingRender(0);
        m_skelFlags &= ~4u;
    }
}
// cSkeleton::UpdateObject(float)  (OG 0x004c1da0, 0x66; PS2 UpdateObject__9cSkeletonFf 0x21f640,
// vtable slot 6) -- body-confirmed. Do nothing unless the skeleton is enabled (flag bit 0 of the
// word at +0x18c); otherwise rebuild it for this frame, recompute the head point when the head
// mode (+0x1b4) is 1, mark it updated (bit 1), and if an attached sub-object (+0x284) exists poke
// its +0x14 and set bit 13. Returns 0 when disabled, 1 otherwise.
int cSkeleton::UpdateObject(float dt)
{
    if ((m_skelFlags & 1) == 0)
        return 0;
    StoreOldBones();                // port
    m_bonesStep = cGameLoopTimeController::GetLoopTimeController().m_f4;
    RefreshSkeletonForNewFrame();
    if (m_headMode == 1)
        CalculateHeadPoint(dt);
    m_skelFlags |= 2;
    if (m_attachment != 0) {
        m_attachment->dirty = 1;
        m_skelFlags |= 0x2000;
    }
    return 1;
}

// cSkeleton::cSkeleton(sInitSkeleton&)  (OG 0x004c1ee0, ret 4) -- base-construct the cGeneralMobileFadable
// subobject with an eObjType(9) tag, clear +0x1e4 and +0x18c, copy 0x20 dwords from init+0xf0 to this+0x204,
// then install both vtables (primary 0x00536550 @+0, secondary 0x00536500 @+0x58).
//
// **DOCUMENTED FLOOR, no golden** -- this is the known eObjType-by-value constructor floor: the OG builds
// the eObjType(9) temp DIRECTLY in the outgoing argument slot (`push ecx; mov ecx,esp; push 9; call`),
// which MSVC will not reproduce from a mem-initializer (disproved on cLegoBrickObject 0x00403890).
// It is reconstructed anyway because DEFINING it is what makes MSVC emit cSkeleton's vtable, and that
// vtable is what emits the two byte-matched `@88@` thunks 0x00493420 / 0x00493430.
cSkeleton::cSkeleton(sInitSkeleton &init)
    : cGeneralMobileFadable(9, &init), m_animMaster(0), m_skeletonFile(init.skeletonFile)
{
    m_skelFlags = 0;
    m_headMode = 0;   // the port: unset in retail
    m_bonesStep = 0;  // port
    // OG order: m_animMaster store, `rep movsd` copy (ecx = 0x20), m_skelFlags store, then both vptrs --
    // two mem-initializers plus one body store; all three in the list (or all in the body) reorder them.
}

// cSkeleton::UpdatePhysics()  (OG 0x004c24e0, 0x1d6; PS2 0x0021ffe0) -- secondary slot 11. A skeleton driven by its
// animation (bit 0x400) is moved by the animation's root vector, turned into the body's direction; any other runs the
// standard physics step, with the accumulator reset (bit 0x40000) and the external force (bit 0x20000) applied first.
int cSkeleton::UpdatePhysics()
{
    if ((m_skelFlags & 0x400) == 0) {
        if (m_skelFlags & 0x40000) {
            m_skelFlags &= ~0x40000u;
            m_accumFC = Vector(0.0f, 0.0f, 0.0f);
        }
        if (m_skelFlags & 0x20000) {
            Vector force = GetForce();
            force += m_externalForce;
            SetForce(force);
            m_skelFlags &= ~0x20000u;
        }
        return StandardUpdatePhysics();
    }

    if ((m_skelFlags & 0x10000) == 0) {
        m_skelFlags |= 0x10000;
        m_rootMoveStart = *m_physics->GetPosition();
        m_rootMoveTime = 0.0f;
    }
    Vector position = *GetPosition();
    Vector move = m_rootMove;
    Matrix rotation;
    rotation = *GetQuaternion();
    move *= rotation;
    move *= DeltaTime;
    position += move;
    m_physics->SetPosition(position);
    return 1;
}

// cSkeleton::PreparePhysics()  (OG 0x004c26c0, 0x16 bytes; PS2 PreparePhysics__9cSkeletonFv) -- vtable
// slot 9. Unless bit 0x400 of the flags dword at +0x18c is set, hand off to the physics sub-object at
// +0x58; otherwise report nothing prepared.
// DISCOVERED 2026-08-07 by walking cSkeleton's primary vtable 0x00536550 (slot 9 had no row), and
// confirmed by the SELF-VERIFYING check: this class's already-banked `@88@` thunk 0x00493430 decodes as
// `sub ecx,0x58; jmp 0x004c26c0`, i.e. it jumps here, and LR2.MAP names that thunk
// @88@PreparePhysics__9cSkeletonFv.
// The flag is read as a DWORD on purpose: the OG loads `mov eax,[ecx+18ch]` and then tests `ah,4`, which
// is what MSVC emits for a dword-wide `& 0x400`. Testing the byte at +0x18d instead would emit
// `test byte ptr [ecx+18dh],4` and lose the dword load.
int cSkeleton::PreparePhysics()
{
    // ARM ORDER IS LOAD-BEARING: the OG's FALL-THROUGH is the tail-call, with `jnz` skipping to the
    // return-0. Writing it the other way round (`if (flag) return 0;` first) makes MSVC emit `jz` and swap
    // the arms -- 57% skeleton, 33% control-flow.
    if ((m_skelFlags & 0x400) == 0)
        return StandardPreparePhysics();
    return 0;
}

// cRegisterSkeleton::ConvertInitDataToNewFormat(void *, unsigned int &, int, unsigned int)  (OG 0x004c2dc0, 0x37
// bytes; PS2 0x00220b80) -- version 0 records were 8 bytes longer; drop the tail.
int cRegisterSkeleton::ConvertInitDataToNewFormat(void *, unsigned int &size, int version, unsigned int)
{
    if (version == 0) {
        if (size == sizeof(sInitSkeleton) + 8) {
            size = sizeof(sInitSkeleton);
            return 1;
        }
        if (size == sizeof(sInitSkeleton))
            return 1;
    }
    return 0;
}

sSkeletonFileHead::sSkeletonFileHead(const unsigned char *data)
{
    cFileReader file(data, SIZE);
    file.Skip(0x10);
    numBones = file.Int();
    boneOffset = file.Int();
    numAnims = file.Int();
    animOffset = file.Int();
    headBone = file.Int();
}

// cSkeleton::InitialiseObject()  (OG 0x004c1f50, 0x326; PS2 0x0021f9e0) -- on the first call read the .bsb file and
// build the bones and the animation master; then reset the pose, attach the model's skin and find out where the
// head bone looks.
void cSkeleton::InitialiseObject()
{
    if (!m_State.flag23) {
        cFile file(m_skeletonFile.name, kFileRead, 0);
        int size = file.Size();
        unsigned char *data = (unsigned char *)cMemorySystem::GetMemorySys()->GetMemory((size_t)size, "skeleton buffer space");
        file.Read(data, size, 1);

        sSkeletonFileHead header(data);
        m_animBufSize = header.numBones;
        m_headBone = header.headBone;
        m_animBuf = new cBone[(size_t)m_animBufSize * 2];       // port: twice, see StoreOldBones
        cBone *bone = m_animBuf;
        cFileReader bones(data, (size_t)size);
        bones.Skip((size_t)header.boneOffset);
        int count = m_animBufSize;
        for (int i = 0; i < count; i++) {
            sInitBone init;
            init.Read(bones);
            bone->Initialise(&init, this);
            bone++;
        }

        m_animMaster = new cAnimMaster(this, data);
        m_animMaster->InitialiseObject();
        m_animMaster->m_State.SetFlag22(1);
        cMemorySystem::GetMemorySys()->FreeMemory(data);
    }

    cGeneralMobile::InitialiseObject();
    m_skelFlags &= ~1u;
    m_rootPos = Vector(0.0f, 0.0f, 0.0f);
    m_rootMove = Vector(0.0f, 0.0f, 0.0f);
    RefreshSkeletonForNewFrame();

    StoreOldBones();                // port
    m_attachment = m_renderObject->m_model->m_skin;
    if (m_attachment) {
        m_attachment->skel = this;
        m_attachment->dirty = 1;
        m_skelFlags |= 0x1000;
    }

    if (m_headBone > 0) {
        cBone *head = &m_animBuf[m_headBone];
        Matrix headMat;
        headMat = head->rot;
        Vector forward;
        float fx = headMat.m[0];
        forward.x = fx;
        float fy = headMat.m[3];
        forward.y = fy;
        float fz = headMat.m[6];
        forward.z = fz;
        Quaternion parentRot = head->parent->rot;
        parentRot.x = -parentRot.x;
        parentRot.y = -parentRot.y;
        parentRot.z = -parentRot.z;
        Matrix parentMat;
        parentMat = parentRot;
        forward *= parentMat;
        m_headForward = forward;
        m_headBlend = 0.0f;
        m_headMaxViewCos = 0.0f;
        m_headMode = 0;
        m_headFlags = 0;
        m_headTarget = Vector(0.0f, 0.0f, 0.0f);
        m_headLook = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
    }
}

// cSkeleton::CalculateHeadPoint(float)  (OG 0x004c2790, 0x3cb; PS2 0x00220330) -- turn the head bone towards
// m_headTarget, blending with its animated rotation, and back again when the target is out of view.
void cSkeleton::CalculateHeadPoint(float dt)
{
    if (m_headBone >= 0) {
        cBone *head = &m_animBuf[m_headBone];
        cBone *parent = &m_animBuf[head->parentIndex];
        Vector look = m_headTarget;
        look -= *GetPosition();

        Quaternion bodyRot = *GetQuaternion();
        bodyRot.x = -bodyRot.x;
        bodyRot.y = -bodyRot.y;
        bodyRot.z = -bodyRot.z;
        Matrix rotation;
        rotation = bodyRot;
        look *= rotation;

        Quaternion headRot(Vector(0.0f, 0.0f, 0.0f), 1.0f);
        Quaternion parentRot = parent->rot;
        parentRot.x = -parentRot.x;
        parentRot.y = -parentRot.y;
        parentRot.z = -parentRot.z;
        rotation = parentRot;
        look *= rotation;
        look.Normalise();
        headRot.CreateLineOfSightOri(look, Vector(0.0f, 0.0f, 0.0f), m_headForward, 1);

        Vector forward(0.0f, 0.0f, 1.0f);
        rotation = parentRot;
        forward *= rotation;
        if (look.x * forward.x + forward.y * look.y + forward.z * look.z < m_headMaxViewCos) {
            if (m_headFlags & 1) {
                m_headFlags &= ~1;
                m_headBlend = 0.0f;
            }
            if (m_headBlend < 1.0f) {
                Quaternion from = head->localRotation;
                Quaternion to = m_headLook;
                headRot.LinearInterpolatation(from, to, m_headBlend);
                m_headBlend += dt;
            } else {
                headRot = head->localRotation;
            }
        } else if (m_headBlend > 0.0f) {
            m_headBlend -= dt;
            if (m_headBlend < 0.0f)
                m_headBlend = 0.0f;
            Quaternion from = m_headLook;
            Quaternion to = headRot;
            headRot.LinearInterpolatation(from, to, m_headBlend);
        }

        head->localRotation = headRot;
        head->CalcBonePos();
        m_headLook = headRot;
        m_headLastLook = headRot;
    }
}

// cSkeleton::GetHeadPosAndOrient(Vector&, Quaternion&)  (OG 0x004c2b60, 0x1f7; PS2 0x00220790) -- where the head bone is
// and how it is turned in the world. The bone's own axes differ from the head model's: X and Y change places and Z is
// turned round.
void cSkeleton::GetHeadPosAndOrient(Vector &position, Quaternion &orient)
{
    Quaternion bodyRot = *GetQuaternion();
    cBone *head = &m_animBuf[m_headBone];
    Quaternion boneRot = head->rot;
    Quaternion rot = bodyRot;
    rot *= boneRot;

    Vector headPos = head->pos;
    Matrix bodyMat;
    bodyMat = bodyRot;
    headPos *= bodyMat;
    headPos += *GetPosition();

    Matrix rotation;
    rotation = rot;
    Vector right, up, forward;
    rotation.GetColumn(0, right);
    rotation.GetColumn(1, up);
    rotation.GetColumn(2, forward);
    forward *= -1.0f;
    rotation.SetColumn(0, up);
    rotation.SetColumn(1, right);
    rotation.SetColumn(2, forward);
    Quaternion headRot;
    headRot = rotation;
    position = headPos;
    orient = rotation;
}

// cSkeleton::GetCameraMode()  (vtable slot 16, folded with cCar at 0x004c8150)
int cSkeleton::GetCameraMode()
{
    return 2;
}
