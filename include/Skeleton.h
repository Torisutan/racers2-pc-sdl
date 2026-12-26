// skeleton.cpp — cSkeleton. PS2 twin skeleton.cpp / cSkeleton. Anchored by GetObjectSize = `mov eax,0x2a4; ret` (unique @0x004c1f40,
// single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#include "GenMobile.h"   // cGeneralMobileFadable -- the ATTESTED base (ctor 0x0043f8d0)
#ifndef SKELETON_H
#define SKELETON_H
#include "LayoutCheck.h"

#include "Maths.h"   // Vector / Quaternion (value members below)

#include "InitGeneralMobile.h"   // sInitGeneralMobile (0xf0) -- sInitSkeleton's base

// sInitSkeleton -- the skeleton spawn descriptor (oracle name: __ct__9cSkeletonFR13sInitSkeleton). Its first
// 0xf0 bytes are the sInitGeneralMobile the cGeneralMobileFadable base ctor receives (cSkeleton passes &init),
// the same shape as sInitLegoCarBrick : sInitGeneralMobile [inferred: base, not member]. Then two file names;
// BergInitSkel's start-up row 0x0043dee0 builds them from a .bsb and a .skn path. Size 0x1f0 on both platforms.
// Field names and constructor are [inferred].
struct sInitSkeleton : sInitGeneralMobile {
    sFileName skeletonFile;         // +0xf0   .bsb -> cSkeleton::m_skeletonFile
    sFileName skinFile;             // +0x170  .skn

    sInitSkeleton(const sInitGeneralMobile &mobile, const sFileName &skeleton, const sFileName &skin)
        : sInitGeneralMobile(mobile), skeletonFile(skeleton), skinFile(skin) {}
};
LR2_CHECK(sizeof(sInitSkeleton) == 0x1f0);

struct cRenderSkin;
struct cBone;

// The start of a .bsb file. Member names are [inferred].
struct sSkeletonFileHead {
    int numBones;              // +0x10
    int boneOffset;            // +0x14  the bones, from the start of the file
    int numAnims;              // +0x18  -> cAnimMaster::m_numAnims
    int animOffset;            // +0x1c  the names of the animations, 0x20 bytes each
    int headBone;              // +0x20

    enum { SIZE = 0x24 };
    explicit sSkeletonFileHead(const unsigned char *data);
};

// **BASE CHAIN ATTESTED 2026-08-06: `cSkeleton : cGeneralMobileFadable`.** Proven from the OG ctor
// 0x004c1ee0, whose base-ctor call `e8 d5d9f7ff` targets 0x0043f8d0 = cGeneralMobileFadable's ctor, and
// which stores primary 0x00536550 @+0 and secondary 0x00536500 @+0x58. Those two vtable addresses are
// independently confirmed: cSkeleton::GetObjectSize 0x004c1f40 (byte-matched) sits at .rdata 0x005365a0
// = 0x00536550 + 0x50 (slot 20). Nothing here is inferred.
// Slot 18 of 0x00536500 holds cGeneralMobileFadable's dtor thunk 0x00493440, i.e. cSkeleton does NOT
// override the destructor on PC -- so NO destructor is declared here. (LR2.MAP attests
// @88@__dt__9cSkeletonFv on PS2; the PC build folds it onto the base's.)
struct cSkeleton : cGeneralMobileFadable {
    // slots 11/12 -> the `@88@` thunks 0x00493420 / 0x00493430, attested by LR2.MAP as
    // @88@UpdatePhysics__9cSkeletonFv / @88@PreparePhysics__9cSkeletonFv (bodies 0x004c24e0 / 0x004c26c0);
    // each thunk's jmp operand is a masked reloc.
    virtual int UpdatePhysics();        // slot 11 -> @88@ thunk 0x00493420
    virtual int PreparePhysics();       // slot 12 -> @88@ thunk 0x00493430
    virtual int CanBePutToSleep() { return 0; }   // secondary vtable 0x00536500 slot 2 = 0x00403910 (PS2 CanBePutToSleep__9cSkeletonFv)
    cSkeleton(sInitSkeleton &init);   // 0x004c1ee0 [declared-only ctor; masked reloc]
    void InitialiseObject();            // 0x004c1f50 (PS2 0x0021f9e0), vtable slot 4
    virtual int GetObjectSize() { return 0x2a4; }   // 0x004c1f40 (PS2 cSkeleton::GetObjectSize) -- return 0x2a4
    void HeadOverride(int i);   // 0x004c26e0 (thiscall)
    void SetHeadMaxViewAngle(float degrees);   // 0x004c2770
    // [inferred] name and inline form: the target and the full blend weight are always set together, through one
    // skeleton pointer (cLegoMiniFig::ModeInitBuilder 0x00450009, MakeTheMiniFigLookSomewhereInteresting 0x00450d9b).
    void SetHeadTarget(const Vector &target)
    {
        m_headTarget = target;
        m_headBlend = 1.0f;
    }
    void SetExternalForce(Vector &f);   // 0x004c24b0  store f @+0x288 + set flag bit 0x20000 @+0x18c
    // [inferred] name and inline form: cAnimMaster::UpdateObject 0x004c5340 has the code of an inlined call here
    // (written out in place, the clear gets other registers). PreRenderFunc sets the bit.
    void ClearAnimReset() { m_skelFlags &= ~0x4000u; }
    virtual int  GetCameraMode();       // slot 16, 0x004c8150 (folded with cCar)
    void ShutDownObject();              // 0x004c2280  base teardown + shut down/free the @+0x1e4 sub-object + delete @+0x194
    void SetSkeletonDisplayOff(int on); // 0x004c1e10 (PS2 cSkeleton::SetSkeletonDisplayOff(int) 0x0021F6D0,
                                        // skeleton.cpp; LR2.MAP:14011 + (func,global) LR2.MAP:2758) -- clear/set
                                        // the display bit 8 @+8 and bit 2 @+0x18c. Non-virtual: the PC caller
                                        // 0x0044f6e0 (cLegoMiniFig::ChangeMiniFigMode) calls it DIRECTLY.
    virtual void PreRenderFunc();       // 0x004c1e70  slot 11: skin the attached model
    int  UpdateObject(float dt);        // 0x004c1da0 (PS2 0x21f640, vtable slot 6)
    void RefreshSkeletonForNewFrame();  // 0x004c22c0 [declared-only]
    // port: the bones follow the picture between two steps. Behind the bones, m_animBuf has them as they were one step ago.
    void StoreOldBones();
    float GetBoneSubFrame() const;
    void GetSubFrameBone(int index, Matrix &rotation, Vector &position) const;
    void CalculateHeadPoint(float dt);  // 0x004c2790 (PS2 0x00220330)
    // 0x004c2b60 -- ORACLE-NAMED: PS2 cLegoMiniFig::PositionFigHead 0x0028f170 calls
    // GetHeadPosAndOrient__9cSkeletonFR6VectorR10Quaternion. ADDED 27.11.2026, non-virtual: no layout change.
    void GetHeadPosAndOrient(Vector &pos, struct Quaternion &orient);

    // ===== DATA MEMBERS (skeleton spine run 27.11.2026; was a storage-less "declared-only view") =====
    // The cGeneralMobileFadable base ends at +0x18c. GetObjectSize 0x004c1f40 returns 0x2a4. Offsets from the PC
    // ctor 0x004c1ee0 (+0x1e4 = 0, +0x18c = 0, 0x80-byte copy init+0xf0 -> +0x204) and from every PC body
    // that reads them (this TU, Walker Skeleton.cpp, Minifigs.cpp, AnimMaster.cpp, SplineSkeleton.cpp).
    // Names are repo-local; `_unkNNN` blocks are bytes no reconstructed body reads by this class (TODO).
    unsigned int   m_skelFlags;     // +0x18c  bit0 enabled, bit1 updated this frame, bit2 display, bit 0x400
                                    //         skip physics prep, 0x2000 attachment dirty, 0x4000 reset anims
                                    //         (cAnimMaster::UpdateObject), 0x20000 external force active
    int            m_animBufSize;   // +0x190  bone count, also determines each animation player's buffer size
    cBone         *m_animBuf;       // +0x194  bone array allocated by InitialiseObject
    int            m_headBone;      // +0x198  head bone index; < 0 = no head (HeadOverride)
    Vector         m_headTarget;    // +0x19c  head look-at target (cLegoMiniFig ModeInit* write it)
    Vector         m_headForward;   // +0x1a8  [inferred] the head's forward axis in its parent, set by InitialiseObject
    int            m_headMode;      // +0x1b4  1 = head override active (HeadOverride / UpdateObject)
    float          m_headMaxViewCos; // +0x1b8  [inferred] dot-product cutoff in CalculateHeadPoint
    Quaternion     m_headLook;      // +0x1bc  head look rotation (HeadOverride resets it to identity)
    float          m_headBlend;     // +0x1cc  head override blend weight (1.0f when enabled)
    int            m_headFlags;     // +0x1d0  [inferred] bit 0: restart the blend (CalculateHeadPoint)
    Quaternion     m_headLastLook;  // +0x1d4  [inferred] the rotation CalculateHeadPoint gave the head
    struct cAnimMaster *m_animMaster;   // +0x1e4  owned anim master (ctor 0; ShutDownObject deletes it;
                                        //         its own m_owner points back here)
    unsigned int   m_bonesStep;     // +0x1e8  port: the step in which UpdateObject has moved the bones last; unused in retail
    Vector         m_rootPos;       // +0x1ec  cAnimMaster::ApplyFrameToSkeleton: the frame's two root vectors [inferred]
    Vector         m_rootMove;      // +0x1f8
    sFileName m_skeletonFile;       // +0x204  copied from sInitSkeleton::skeletonFile by the ctor
    cRenderSkin    *m_attachment;   // +0x284  model skin updated before rendering
    Vector         m_externalForce; // +0x288  SetExternalForce
    float          m_rootMoveTime;  // +0x294  [inferred] cleared by UpdatePhysics when the animation takes over the movement
    Vector         m_rootMoveStart; // +0x298  [inferred] the position at that moment
};

LR2_CHECK(sizeof(cSkeleton) == 0x2a4);
LR2_CHECK((unsigned)&((cSkeleton *)0)->m_skelFlags == 0x18c);
LR2_CHECK((unsigned)&((cSkeleton *)0)->m_headLook == 0x1bc);
LR2_CHECK((unsigned)&((cSkeleton *)0)->m_animMaster == 0x1e4);
LR2_CHECK((unsigned)&((cSkeleton *)0)->m_skeletonFile == 0x204);
LR2_CHECK((unsigned)&((cSkeleton *)0)->m_externalForce == 0x288);

// cRegisterSkeleton — object-registry factory for cSkeleton (PS2 cRegisterSkeleton, skeleton.cpp).
//
// **THE cClassRegistration BASE IS REQUIRED, NOT COSMETIC (36u):** the dynamic initializer at
// 0x004c2d70 runs the base ctor 0x004bd200 with the name "cSkeleton" (@0x0054a63c) and then overwrites
// the installed vtable with this class's own (0x005365a4) at the global 0x0067a3f8. Without the base
// there is no `m_vt` to overwrite and no ctor to call. The struct has NO data members of its own, so
// this adds the base's 0x1c bytes and nothing else; nobody default-constructs it or takes its sizeof.
#include "ClassRegistration.h"   // cClassRegistration + its ctor 0x004bd200 (declared-only)

struct cRegisterSkeleton : cClassRegistration {
    cRegisterSkeleton();                              // 0x004c2d70  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x004c2d90  new(0x2a4) + cSkeleton ctor
    int   ConvertInitDataToNewFormat(void *data, unsigned int &size, int version, unsigned int avail);   // 0x004c2dc0
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
    int  GetVersionNum();                          // PS2 0x00220b70
};

// Registration pointer(s) the engine/game link pass calls GetVersionNum (vtable slot 2) through.
// NAMES ATTESTED: LR2.MAP .sdata pRegisterX; PC slot value read from the image = &gRegisterX.
extern cClassRegistration *pRegisterSkeleton;   // 0x0054a620  (skeleton.cpp)

// Compiler-emitted vtable(s): address claims only (reloc_target_check).
extern int cRegisterSkeleton_vt;     // 0x005365a4 -- slots NOT read

#endif // SKELETON_H
