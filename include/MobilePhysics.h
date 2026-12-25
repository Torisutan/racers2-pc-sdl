#ifndef LR2_MOBILEPHYSICS_H
#define LR2_MOBILEPHYSICS_H
#include "LayoutCheck.h"

// cMobilePhysics — a mobile (moving) rigid-body physics object. PS2 oracle: accessors reconstructed in
// Camera.cpp (GetPosition/GetQuaternion/GetRotationMat/StoreOldPQ/SetPosition/SetOrientation/...),
// ResetPhysicsValues + the attached-variant helpers in Rigid Physics.cpp. Method-only view (reached via
// pointer; fields addressed by the owner elsewhere).
//
// SPINE HEADER: previously defined 3x — the rich accessor view (Camera.cpp) and two identical thin
// `{ static ResetPhysicsValues(); }` copies (Object Control.cpp, Rigid Physics.cpp). Unified here as the
// union. All names/addresses are LR2.MAP-attested or [inferred] as noted in the owning TU.
#include "Maths.h"   // Vector / Matrix / Quaternion (spine value types)
#include "BGRA.h"    // cBGRA -- sPhysicalSurfaceProps::m_colour
struct cObject;   // pointer-only param of InitMobilePhysics (full type in Object.h)
struct cCollisionInfo;     // slots 13/14/15 parameter (full type in CollisionSystem.h)
struct cPhysicsCollInfo;   // slot 15 parameter (oracle-named; no layout modelled)

// cAtomPhysics — the simple (non-mobile) rigid body. LR2.MAP puts its accessors in Camera.cpp, so this
// header is its owner. FULL PC LAYOUT (0x5c bytes) recovered 2026-07-29 from cCinematicEvent::MakePhysics
// (0x004806f0), which allocates and constructs one inline; the PS2 twin names the type via
// __vt__12cAtomPhysics. NOTE PC vs PS2: PC stores the vtable at +0x00, so every PC field sits one dword
// ABOVE its PS2 counterpart -- on PS2 the vtable is at +0x58 because cAtomPhysics is a secondary MI base
// there (cf. the LegoBricks TU). Unified here from two partial copies (Cinematic Operator.cpp had
// {vt, owner} only, Scripted Events.cpp had the full set) to hold the dup ratchet.
// sPhysicalSurfaceProps -- ORACLE-ATTESTED TYPE NAME. LR2.MAP mangles the two accessors below as
// `...FR21sPhysicalSurfaceProps...`, and the Metrowerks length prefix `21` spells the name exactly, so this
// is not a PC inference. SIZE IS BYTE-FORCED: the caller at 0x004a6460 copies it with `rep movsd` ECX=5,
// i.e. 5 dwords = 0x14. SIZE-ONLY PLACEHOLDER -- it claims no fields (the 33b/33f rule).
// FIELDS ADDED 30.11.2026 from cLegoCar::CollisionEffectCallBack 0x00445990, which builds one on its stack
// (PC `sub esp,0x14` = exactly the struct) as the OUT argument of GetSurfacePropsAtPos and seeds it with
// {1.0f, 0.0f, 0.0f, 4 zero bytes, short 0, bits 0/1/rest = 0/1/0}; the PS2 twin 0x002883e0 seeds the same
// values (word +0x12 = 2). The callee fills it; the caller reads back the short at +0x10. Names repo-local.
// +0x12 is a BITFIELD GROUP: retail does a read-modify-write on the uninitialised word (`and 0xfffe; or 2;
// and 3`), which is what assigning three bitfields of a fresh local compiles to.
struct sPhysicalSurfaceProps {
    float          m_f00;          // +0x00 seeded 1.0f
    float          m_f04;          // +0x04 seeded 0.0f
    float          m_magnitude;    // +0x08 seeded 0.0f; the contact-effect magnitude: cLegoCarBrick and
                                   //       cLegoWheel pass it to the effect spawner (wheel gates on >= 0.1f)
    cRGBA          m_colour;       // +0x0c seeded 0 byte by byte; the contact-effect colour
    short          m_surfaceId;    // +0x10 seeded 0; cLegoCar latches it into +0x2cc when > 0 [name inferred]
    unsigned short m_bit0 : 1;     // +0x12 bit 0, seeded 0
    unsigned short m_bit1 : 1;     //       bit 1, seeded 1
    unsigned short m_rest : 14;    //       bits 2..15, seeded 0
    // The seeding is an INLINE DEFAULT CTOR: written as plain assignments in the caller VC6 folds the three
    // bitfield stores into one immediate; through the ctor it keeps retail's read-modify-write.
    // The colour takes four zeros: cLegoWheel::UpdatePhysics 0x0044b534 pushes them for the call of 0x0044bda0.
    sPhysicalSurfaceProps() : m_f00(1.0f), m_f04(0.0f), m_magnitude(0.0f), m_colour(0, 0, 0, 0), m_surfaceId(0)
    {
        m_bit0 = 0;
        m_bit1 = 1;
        m_rest = 0;
    }
};
LR2_CHECK(sizeof(sPhysicalSurfaceProps) == 0x14);

// sInitAtomPhysics -- NAME PS2-attested (__ct__12cAtomPhysicsFP7cObjectPC16sInitAtomPhysics, PS2 0x3032e0,
// GenStatic.cpp, multidef = inline). That ctor reads exactly ten dwords: +0x00..+0x08 -> pos, +0x0c..+0x18 ->
// quat, +0x1c/+0x20/+0x24 -> the three tail fields. Field names follow the cAtomPhysics members they feed.
// sInitGeneralStatic (+0x34) embeds one as its second base; the cGeneralStatic ctor feeds it to this ctor.
struct sInitAtomPhysics {
    Vector     pos;            // +0x00
    Quaternion quat;           // +0x0c
    float      f50;            // +0x1c  float per the MAP's sInitAtomPhysics(const Vector&, const Quaternion&, float, float, int)
    float      m_restitution;  // +0x20
    int        f58;            // +0x24

    sInitAtomPhysics() {}   // cCinematicEvent::MakePhysics 0x004806f0 fills one member by member
    // Signature from the MAP; parameter names follow the members.
    sInitAtomPhysics(const Vector &position, const Quaternion &orientation, float f, float restitution, int i)
        : pos(position), quat(orientation), f50(f), m_restitution(restitution), f58(i) {}
};

// sInitMobilePhysics -- NAME PS2-attested (__ct__14cMobilePhysicsFP7cObjectPC18sInitMobilePhysics 0x214320;
// __ct__18sInitMobilePhysicsFRC16sInitAtomPhysicsfRC7MatDiag 0x2fdb90). That ctor copies the ten
// sInitAtomPhysics dwords to +0x00..+0x24, the float to +0x28 and the MatDiag to +0x2c..+0x34; the
// cMobilePhysics ctor reads +0x28 into m_mass and scales +0x2c.. by 1/mass into m_inertia. Size 0x38:
// sInitGeneralMobile embeds it at +0x34 and its sFileName follows at +0x6c (PC 0x004bce10 / PS2 0x3035b0).
// Base, not member [inferred]: cMobilePhysics hands the same pointer straight to the cAtomPhysics part.
struct sInitMobilePhysics : sInitAtomPhysics {
    float   mass;              // +0x28 -> cMobilePhysics::m_mass
    MatDiag inertia;           // +0x2c -> cMobilePhysics::m_inertia (times 1/mass)

    // PS2 __ct__18sInitMobilePhysicsFRC16sInitAtomPhysicsfRC7MatDiag 0x2fdb90
    sInitMobilePhysics(const sInitAtomPhysics &atom, float m, const MatDiag &i)
        : sInitAtomPhysics(atom), mass(m), inertia(i) {}
};
LR2_CHECK(sizeof(sInitMobilePhysics) == 0x38);

struct cAtomPhysics {
    // Static data member @0x00579114, NAME ATTESTED: LR2.MAP has `PhysicsDeltaMS__12cAtomPhysics
    // (object,global) found in Rigid Physics.cpp`, .rodata. Sibling of PhysicsDeltaTime below; this
    // one is the fixed physics step in MILLISECONDS. cExplosionBlastRing::Initiate divides it by a
    // lifetime to get a per-step 16.16 fixed-point increment. NAMED 2026-08-01.
    static float PhysicsDeltaMS;   // 0x00579114
    // Static @0x00549bb8, NAME ATTESTED: LR2.MAP `cAtomPhysics::UniqueFrameID` (Rigid Physics.cpp, .sdata,
    // 4 B) -- the physics frame counter the wheels stamp contacts with and LegoCar throttles on (& 3).
    static int UniqueFrameID;      // 0x00549bb8
    static int RewindFrameID;      // LR2.MAP, unused; type [inferred]
    // Sibling static @0x00579140, NAME ATTESTED: `PhysicsFPS__12cAtomPhysics (object,global) found in
    // Rigid Physics.cpp`. cExplosionSmokingDebris::Initiate multiplies it by 10 or 20 to turn a
    // duration in SECONDS into a count of physics steps. NAMED 2026-08-01.
    static int   PhysicsFPS;       // 0x00579140  -- SIGNED INT32 (measured 2026-10-16 fps-1: 37 refs, 20 x `fild dword`, 0 float-load forms)
    // +0x00 -- THE VPTR. This was modelled as an explicit `void *vt` member until 2026-08-06; it is
    // spelled as a virtual destructor now so cAtomPhysics can serve as the real SECONDARY BASE it is in
    // retail (`cGeneralStatic : cObject, cAtomPhysics`), which is what makes MSVC emit the `@88@` adjustor
    // thunks. LAYOUT IS UNCHANGED -- a vptr occupies the same 4 bytes at +0x00 that the member did, so
    // owner@+0x04 and everything below keep their offsets, and sizeof stays 0x5c. Destructor is ATTESTED
    // (`__dt__12cAtomPhysicsFv`) and DECLARED-ONLY, so derived destructors tail-jmp instead of inlining.
    // Code that used to assign `p->vt = &X` now stores through a cast (`*(int **)p = &X`), which is the
    // same instruction.
    //
    // ===== THE FULL 20-SLOT VTABLE, READ FROM .rdata 0x00531c3c 30.11.2026 =====
    // Until now only the destructor was declared, which put it at SLOT 0 -- the wrong shape. Retail's
    // cAtomPhysics vtable has the SAME 20-slot layout as cMobilePhysics's 0x00535398 (which is why retail is
    // `cMobilePhysics : cAtomPhysics`): dtor 0x00451600 at slot 18 in both, slot 3 = 0x004a6460 in both.
    // Entries (ICF stubs by `ret` form): 0 0x00403900 · 1 0x00403910 · 2 0x00403920 · 3 0x004a6460 ·
    // 4 0x00403930 · 5 0x00403940 · 6 0x00403950 · 7 0x00403960 · 8 0x004a63b0 · 9 0x004a63f0 ·
    // 10-12 0x00403910 · 13 0x00403900 · 14 0x00403930 · 15 0x004038e0 · 16 0x004038d0 · 17 0x004038f0 ·
    // 18 0x00451600 · 19 0x004038d0. The one-line bodies are header inlines (LR2.MAP lists each in many files, Lego
    // Bricks.cpp among them; its .obj is the first in the link, so the folded copies 0x004038d0..0x00403930 lie there). Layout is
    // unchanged: still exactly one vptr at +0x00. Callers that read slot 0 (`IsMobile(0)` on a body whose
    // static type is cAtomPhysics -- cObject::m_physics) now dispatch through a real member.
    virtual int         IsMobile(int checkMobileFlag) const { return 0; }   // slot  0  0x00403900 (static body: 0)
    virtual int         GetPhysicsGroup() { return 0; }        // slot  1
    virtual int         CanBePutToSleep() { return 1; }        // slot  2  0x00403920 (PS2 0x00209610, attested)
    virtual void        GetSurfacePropsAtPos(sPhysicalSurfaceProps &out,
                                             const Vector &pos, float r);   // slot 3  0x004a6460
    virtual void        CollisionEffectCallBack(struct cCollisionInfo *info) {}   // slot 4 (stub `ret 4`)
    // Slots 5-7 are HEADER INLINES (18.12.2026): LR2.MAP tags GetPosition/GetQuaternion/GetRotationMat
    // __C12cAtomPhysicsFv as 8-byte bodies first emitted in Camera.cpp (PS2 0x208b10/0x208b20/0x208cf0,
    // `addiu v0,a0,N`); the PC COMDATs 0x00403940/50/60 (`lea eax,[ecx+N]; ret`) sit ahead of Lego Bricks.cpp.
    virtual Vector     *GetPosition() const { return (Vector *)&pos; }          // slot  5  0x00403940
    virtual Matrix     *GetRotationMat() const { return (Matrix *)&mat; }       // slot  6  0x00403950
    virtual Quaternion *GetQuaternion() const { return (Quaternion *)&quat; }   // slot  7  0x00403960
    virtual void        SetPosition(const Vector &p);          // slot  8  0x004a63b0
    virtual void        SetOrientation(const Quaternion &q);   // slot  9  0x004a63f0
    virtual int         GetpParentPhysics() { return 0; }      // slot 10
    virtual int         UpdatePhysics() { return 0; }          // slot 11
    virtual int         PreparePhysics() { return 0; }         // slot 12
    virtual int         PreventCollisionImpulse(struct cCollisionInfo *info) { return 0; }   // slot 13
    virtual void        StoreSpecialContact(struct cCollisionInfo *info) {}       // slot 14
    virtual void        CollisionCallBack(struct cCollisionInfo *info,
                                          struct cPhysicsCollInfo &coll) {}     // slot 15
    virtual void        StoreOldPQ() {}                        // slot 16
    virtual int         GetOldPQ(Vector &pos, Quaternion &q) const { return 0; }   // slot 17
    // slot 18: 0x00451600 is the ??_GcAtomPhysics COMDAT (the vtable entry), with this body inlined into it.
    // INLINE `{}` (04.12.2026): retail never calls an out-of-line ~cAtomPhysics -- ??_G 0x00451600, the
    // gLegoCollisionEffects atexit teardown 0x00451630 and ~cGeneralStatic 0x004a3db0 all inline the bare
    // vptr re-stamp. (PS2 has __dt__12cAtomPhysicsFv out-of-line in Rigid Physics.cpp; CodeWarrior's choice.)
    virtual ~cAtomPhysics() {}
    // [inferred] Whether the body is not being held still (0x004859c9).
    int IsFree() const
    {
        if (flags & 1)
            return 0;
        return 1;
    }
    // Hold the body still (only one that IsMobile can be held) or let it go. [inferred] name; inlined in
    // cSplineLinker::StartMotion 0x004d7270 / StopMotion 0x004d7300.
    void SetImmobile(int immobile)
    {
        if (immobile && !IsMobile(0))
            immobile = 0;
        m_immobile = immobile;
    }
    // [inferred] name. cWeaponCorkScrew::UseWeapon 0x00484750 loads the object through this accessor: read as a plain
    // member the load is scheduled ahead of the momentum store before it.
    struct cCollisionObject *GetCollisionObject() const { return m_collObj; }
    void Enable();    // LR2.MAP (scShell.cpp), unused on PC; return types [inferred]
    void Disable();
    // Default ctor, PS2-ATTESTED by __sinit_Minifigs.cpp constructing `cAtomPhysics gLegoCollisionEffects`
    // (0x004280b0, 0x5c B): vptr, owner = 0, collision object = 0, flag bits 0 and 1 cleared -- and nothing
    // else. PC: the dyninit 0x004515d0 for the same global at 0x0056f638.
    cAtomPhysics()
    {
        m_owner = 0;
        m_collObj = 0;
        m_immobile = 0;
        m_flag1 = 0;
    }
    // Init ctor, PS2-ATTESTED (PS2 0x3032e0, GenStatic.cpp, multidef = inline; expanded by
    // cCinematicEvent::MakePhysics 0x004806f0 and the cGeneralStatic ctor 0x004a3cd0). Statement order is
    // the PS2 body's: owner, collObj, bit 0, quat, pos, the three tails, bit 1, Normalise, mat.
    // The members are initialised before the vptr store (0x004c8277, 0x004a3d61), so they are initialisers.
    cAtomPhysics(cObject *owner, const sInitAtomPhysics *init)
        : m_owner(owner), m_collObj(0), m_immobile(0), quat(init->quat), pos(init->pos), f50(init->f50),
          m_restitution(init->m_restitution), f58(init->f58)
    {
        m_flag1 = 0;
        quat.Normalise();
        mat = quat;
    }
    virtual void        ZeroKineticEnergy() {}                 // slot 19
    // Static data member @0x005790d0, NAME ATTESTED (PS2 PhysicsDeltaTime__12cAtomPhysics). It is a
    // FLOAT: cLegoRacer::UpdateShield subtracts it from the shield timer. src/object/AppMainLoop.cpp
    // used to declare the same object as `extern unsigned int g_physicsDeltaTime`, which both invented
    // the name and got the type wrong -- and a different type is a different mangled symbol, so the two
    // spellings were one object counted twice. Unified here 2026-07-31.
    static float PhysicsDeltaTime;   // 0x005790d0
    // Also PS2-attested (Physics30FPSRatio__12cAtomPhysics): the tick length expressed as a multiple of
    // a 30 FPS frame. cLegoMiniFig::UpdateShield bleeds its shield timer by Physics30FPSRatio * (1/30).
    static float Physics30FPSRatio;   // 0x00579128
    // +0x04 -- RETYPED/RENAMED 30.11.2026 from `char *owner`: it IS the owning cObject (cObject::m_physics
    // points back here), and the collision overrides read it as the colliding party. Same name as
    // cMobilePhysics::m_owner, ready for the `cMobilePhysics : cAtomPhysics` rebase.
    cObject    *m_owner;   // +0x04   the cObject this body is attached to (its +0x50 is the bounding radius)
    struct cCollisionObject *m_collObj;   // +0x08  collision object (was `int f8`; same slot/name as cMobilePhysics::m_collObj; Foyer/CheckPoint/WeaponPickups pass it to Enable/DisableCollisions)
    // +0x0c   low two bits cleared on construction. Bit 0 = immobile (same bit as cMobilePhysics::m_immobile);
    // the BITFIELD view is what reproduces the OG's `(x ^ b) & 1 ^ x` single-bit stores (cSplineSkeleton's
    // freeze-physics idiom). Anonymous union, layout-neutral (03.12.2026).
    union {
        int          flags;
        struct {
            unsigned int m_immobile : 1;
            unsigned int m_flag1    : 1;   // [inferred name] bit 1, cleared by the default ctor
        };
    };
    Quaternion  quat;      // +0x10   built as identity, then normalised
    Vector      pos;       // +0x20   copied from owner+0x58
    Matrix      mat;       // +0x2c   derived from quat
    float       f50;      // +0x50 [type from sInitAtomPhysics's attested float]
    float       m_restitution;  // +0x54 multiplied into the impact response (PC 0x004e6ad0, PAL 0x00217f90)
    int         f58;
    // Surface-property accessors, BOTH oracle-named (Rigid Physics.cpp). ADDED 2026-08-20 -- non-virtual
    // member DECLARATIONS only: they add no data member and no vtable slot, so no layout moves.
    // Return type of GetSurfaceProps is proved by its CALLER 0x004a6460 (`mov esi,eax` then `rep movsd`
    // ECX=5), which uses EAX as a pointer to the 0x14 struct -- the body itself only forwards a vtable
    // dispatch, so it could not say.
    sPhysicalSurfaceProps *GetSurfaceProps();               // 0x004a6440
    // GetSurfacePropsAtPos 0x004a6460 (`ret 0xc`, out-reference first) is VIRTUAL SLOT 3 -- declared in
    // the vtable block above since 30.11.2026.
    int eGetSurfaceIndex();                                             // LR2.MAP, unused; return type [inferred]
};

// REBASED 17.12.2026: `cMobilePhysics : cAtomPhysics`, ATTESTED three ways (docs/ai/discovery/RigidPhysics.md):
// PS2 ctor 0x00214320 / PC 0x004a6070 store cAtomPhysics::__vt 0x00531c3c, run the inline cAtomPhysics init ctor
// body, then store 0x00535398; PS2 __dt__14cMobilePhysicsFv 0x00207f60 restores both vptrs; PS2 cMobilePhysics::__vt
// 0x0039aae0 takes cAtomPhysics's entries in slots 2,3,4,11-15 (not overridden, so not redeclared here).
// The +0x04..+0x5b prefix (m_owner, m_collObj, flags/m_immobile, quat, pos, mat, f50, m_restitution, f58) is the
// inherited cAtomPhysics part; the old flat duplicate (m_physFlags/m_quat/m_pos/m_rotMat/m_f50/m_f58) is gone.
struct cMobilePhysics : cAtomPhysics {
    // Parent linking (PS2 LinkToParentPhysics__14cMobilePhysicsFP12cAtomPhysicsi / UnlinkFromParentPhysics__14cMobilePhysicsFi;
    // bodies src/physics/RigidPhysics.cpp). Called by cObject::LinkToParent / UnlinkFromParent.
    void LinkToParentPhysics(cAtomPhysics *parent, int flag);   // 0x004a6bb0
    void UnlinkFromParentPhysics(int flag);                    // 0x004a6c30
    // **THE SECONDARY MI BASE @+0x58.** Every physics-bearing game object here is really
    // `cSomething : cObject, cMobilePhysics` (mobile) or `: cObject, cAtomPhysics` (static), with the
    // physics subobject at +0x58 -- which is the `88` in the oracle's `@88@` adjustor-thunk names.
    // The destructor is ATTESTED (`__dt__14cMobilePhysicsFv`) and DECLARED-ONLY: it must stay an
    // unresolved extern so derived destructors tail-jmp their base instead of inlining the chain.
    // Declaring it is what lets MSVC emit the `@88@` thunks at all -- they exist only for a virtual
    // reachable through BOTH vtables, and cannot be hand-written (`83 e9 58` + `e9 rel32`).
    //
    // **CORRECTED 2026-08-06: "only slot 0 is declared / slot order is not attested" was WRONG on both
    // counts.** All 20 slots are declared below, and the order is read straight out of `.rdata` — see the
    // four-witness note on the vtable block. The old text is kept only as a warning that this header
    // asserted an unverified blocker for weeks.
    //
    // ================= THE 20-SLOT VIRTUAL TABLE, IN ATTESTED ORDER =================
    // ATTESTED FOUR WAYS 2026-08-06 (see docs/ai/phaseb-loop-prompt.md), not inferred:
    //   (1) cGeneralMobile secondary vtable 0x00536264   (2) cWeaponSlizer secondary 0x00533be4
    //   (3) cMobilePhysics's OWN vtable 0x00535398       (4) the pre-existing local vcall views in
    //       src/camera/Camera.cpp (slots 0,1,5,6,7) and src/motion/ObjectMotion.cpp (slot 16)
    // LENGTH IS LOAD-BEARING: exactly 20 slots (0x005362b4 - 0x00536264 = 0x50 = 20*4). The destructor is
    // SLOT 18, not slot 0 -- declaring only the dtor (as this header did until now) emitted a 1-slot vtable
    // with the dtor at index 0, which is the wrong SHAPE. Vtables are data, so audit_bytematch cannot see
    // that; it is fixed here.
    // Unnamed slots are ICF-folded stubs, identified by their `ret` form (their status.json names are
    // fold-winners and meaningless): 0x004038e0 `ret 8` · 0x00403900 `xor eax,eax; ret 4` ·
    // 0x00403910 `xor eax,eax; ret` · 0x00403920 `mov eax,1; ret` · 0x00403930 `ret 4`.
    virtual int         IsMobile(int checkMobileFlag) const // slot  0  0x0042f210
    {
        if (checkMobileFlag == 0)
            return 1;
        return ~flags & 1;
    }
    virtual int         GetPhysicsGroup() { return m_physGroup; }                     // slot  1  0x0042f230
    // slots 2 CanBePutToSleep / 3 GetSurfacePropsAtPos / 4 CollisionEffectCallBack: inherited from cAtomPhysics (PS2 cMobilePhysics::__vt 0x0039aae0 holds the cAtomPhysics entries 0x209610/0x214830/0x209620).
    // Slots 5/7 are HEADER INLINES (16.12.2026): LR2.MAP tags GetPosition__14cMobilePhysicsCFv and
    // GetQuaternion__14cMobilePhysicsCFv `(func,multidef)`, first emitted in Camera.cpp (the PC COMDATs
    // 0x0042f2b0/0x0042f2f0 sit in Camera.cpp's range), and the cGeneralMobile ctor 0x004bce10 expands both
    // in place (`test [esi+0xa4]; lea ebp,[esi+0x10]` / `call 0x004a7040`). The parent branch delegates to
    // the GetAttached* helper with `this` unchanged (see the note in src/camera/Camera.cpp).
    virtual Vector     *GetPosition() const                    // slot  5  0x0042f2b0
    {
        if (m_parentPhysics == 0)
            return (Vector *)&pos;
        return GetAttachedPos();
    }
    virtual Matrix     *GetRotationMat() const             // slot  6  0x0042f2d0
    {
        if (m_parentPhysics == 0)
            return (Matrix *)&mat;
        return GetAttachedMat();
    }
    virtual Quaternion *GetQuaternion() const                  // slot  7  0x0042f2f0
    {
        if (m_parentPhysics == 0)
            return (Quaternion *)&quat;
        return GetAttachedQ();
    }
    virtual void        SetPosition(const Vector &p)       // slot  8  0x0042f310
    {
        if (m_parentPhysics == 0)
            pos = p;
        else
            SetAttachedPos(p);
    }
    virtual void        SetOrientation(const Quaternion &q) // slot  9  0x0042f350
    {
        if (m_parentPhysics == 0) {
            quat = q;
            mat = quat;
        } else {
            SetAttachedQ(q);
        }
    }
    virtual int         GetpParentPhysics() { return (int)m_parentPhysics; }                   // slot 10  0x00496120
    // slots 11 UpdatePhysics / 12 PreparePhysics / 13 PreventCollisionImpulse / 14 StoreSpecialContact /
    // 15 CollisionCallBack: inherited from cAtomPhysics (PS2 0x0039aae0 = cAtomPhysics entries 0x209720/0x209630/
    // 0x209640/0x209650/0x209660). Slots 11/12 are ALSO declared on cObject (primary slots 8/9): that, not who
    // introduces them here, is what makes cGeneralMobile's overrides take the primary `this` + `@88@` thunks.
    virtual void        StoreOldPQ()                       // slot 16  0x0042f190
    {
        m_oldPos  = *GetPosition();
        m_oldQuat = *GetQuaternion();
    }
    virtual int         GetOldPQ(Vector &pos, Quaternion &q) const // slot 17  0x0042f1d0
    {
        pos = m_oldPos;
        q   = m_oldQuat;
        return 1;
    }
    // SLOT 18 -- and the inline `{}` is load-bearing: retail inlines this to the single guarded vptr store
    // in ~cGeneralMobile / ~cCamera / ~cTerrain2. Making it declared-only breaks all three (56% -> 87.5%).
    virtual ~cMobilePhysics() {}                            // slot 18  0x00451600  ATTESTED __dt__14cMobilePhysicsFv
    // PS2 __ct__14cMobilePhysicsFP7cObjectPC18sInitMobilePhysics 0x214320 (Rigid Physics.cpp); PC 0x004a6070,
    // `ret 8`, called by the cGeneralMobile ctor 0x004bce10 as (this+0x58, this, init+0x34). Declared 16.12.2026.
    cMobilePhysics(cObject *object, const sInitMobilePhysics *init);   // 0x004a6070
    // slot 19 = ZeroKineticEnergy(). STRONG: named from the rowed exemplar cLegoCar::ZeroKineticEnergy
    // 0x004449a0 sitting in this slot; 0x0042f240 is the BASE that 26 of the 30 classes take, and LR2.MAP
    // attests ZeroKineticEnergy__14cMobilePhysicsFv owned by Camera.cpp.
    // NAMED VIRTUAL 30.11.2026 (U-1 resolution). The 2026-09-02 regression above was not a reason to keep
    // the placeholder: retail's overrides (cCar 0x004c80d0, cWheel 0x004cd6a0, cLegoCar 0x004449a0) ARE
    // overrides of this secondary-only virtual, so MSVC compiles them with `this` = the +0x58 subobject --
    // the bodies that "regressed" were written against the PRIMARY `this`. Rewritten against members, the
    // derived bodies emit the retail displacements (e.g. cLegoCar's wheels +0x1c0 -> [ecx+0x168]).
    virtual void        ZeroKineticEnergy()                // slot 19  0x0042f240 (Camera.cpp)
    {
        Vector z(0.0f, 0.0f, 0.0f);
        m_angVel      = z;   // +0xcc
        m_vel         = z;   // +0xc0
        m_angMomentum = z;   // +0xb4
        m_linMomentum = z;   // +0xa8
    }
    // =============================== end of vtable ===============================
    // 0x004a64c0 -- ATTESTED `UpdateVelAndw__14cMobilePhysicsFv (func,global) found in Rigid
    // Physics.cpp`. Recompute the derived velocity/angular-velocity after the raw vectors at
    // +0xa8/+0xb4 have been written directly. NAMED 2026-08-01.
    void UpdateVelAndw();
    // LR2.MAP GetVel__14cMobilePhysicsFv (func,multidef): a header inline; PS2 body return this + 0xc0.
    Vector &GetVel() { return m_vel; }
    Vector &GetAngVel() { return m_angVel; }   // [inferred]
    // [inferred] The same pair for the force accumulator; inlined in cSkeleton::UpdatePhysics 0x004c24e0.
    Vector &GetForce() { return m_accumFC; }
    void SetForce(const Vector &force) { m_accumFC = force; }
    void SetTorque(const Vector &torque) { m_accum108 = torque; }
    void SetAngMomentum(const Vector &momentum) { m_angMomentum = momentum; }
    void SetMomentum(const Vector &momentum) { m_linMomentum = momentum; }   // cWalkerSkeleton::UpdatePhysics 0x00452fc0
    void SetVel(const Vector &vel)   // [inferred] name; the twin of GetVel
    {
        m_linMomentum = vel;
        m_linMomentum *= m_mass;
        UpdateVelAndw();
    }
    void SetAngVel(const Vector &angVel);   // [inferred] name; the twin for the spin, defined in ExplosionEffects.cpp
    // The base mobile-physics step methods (Rigid Physics.cpp), reached non-virtually. ATTESTED by
    // LR2.MAP (InitMobilePhysics__14cMobilePhysicsFP7cObject / StandardPreparePhysics__14cMobilePhysicsFv
    // / StandardUpdatePhysics__14cMobilePhysicsFv). cGeneralMobile's InitialiseObject/Prepare/Update
    // forwarders call these on its embedded physics sub-object @+0x58; cLegoCar::PreparePhysics tail-calls
    // StandardPreparePhysics on itself. Declared-only (masked-reloc calls). Formerly reached through the
    // `cGMPhysics` fiction view in GenMobile.h -- promoted to the attested names 2026-08-01.
    // (ZeroKineticEnergy 0x0042f240 is slot 19 of the virtual block above since 30.11.2026.)
    void InitMobilePhysics(cObject *owner);                 // 0x004a61d0
    // RETURN TYPE: the slot-11/12 base stub is `xor eax,eax; ret`, so these return int in retail. Left as
    // void until the cObject prerequisite lands, because cGeneralMobile's callers are still void-typed.
    int  StandardPreparePhysics();                          // 0x004a6620 (int: tail-jmp target of slot 11/12)
    int  StandardUpdatePhysics();                           // 0x004a67b0
    int  AttachedPreparePhysics();                         // PC shared 0x00473140, PAL 0x00215b60
    int  AttachedUpdatePhysics();                          // PC shared 0x00473140, PAL 0x00215b50
    void StoreCurrentInvI();                               // 0x004a6480, PAL 0x002148b0
    void CheckIfObjectCanSleepNow();                        // 0x004a6710, inlined in PAL update
    void TryToSleep();                                     // 0x004a6a60, PAL 0x00215130
    static const float MaxPhysicsSpeed;
    static float MaxPhysicsAngSpeed, MaxPhysicsAngSpeedSq, MaxPhysicsSpeedSq;
    // The current gravity, gravity over the speed limit, and the length of one physics step in seconds.
    // LR2.MAP names all three in Rigid Physics.cpp.
    static float AccelDueToGravity;     // 0x005790cc
    static float PhysicsDampingConst;   // 0x00579118
    static float DeltaTime;             // 0x005790d4
    static void ChangeGravity(float g);  // 0x004a6020
    // NAME BY MAP ORDER: LR2.MAP Rigid Physics.cpp .sdata runs MobilePhysicsGroupValue, NextMobileGroup,
    // cAtomPhysics::UniqueFrameID; PC 0x00549bb0 (=100), 0x00549bb4 (=1, the ctor's ++ group counter),
    // 0x00549bb8 (UniqueFrameID, attested). Re-armed to 100 by ResetPhysicsValues.
    static int MobilePhysicsGroupValue; // 0x00549bb0
    static int NextMobileGroup;         // 0x00549bb4 (PS2 NextMobileGroup__14cMobilePhysics; initial 1; ctor ++)
    // Names from LR2.MAP's unused symbols of Rigid Physics.cpp, in the order of the values in .rdata.
    static const float DefaultAccelDueToGravity;    // 0x00535380
    static const float m_SleepingMinVelSq;          // 0x00535384
    static const float m_DampingMinwSq;             // 0x00535388
    static const float m_SleepingMinwSq;            // 0x0053538c
    static const int MobilePhysicsGroupValueMin;    // 0x00535390
    static const int MobilePhysicsGroupValueMax;    // 0x00535394
    static void BumpMobilePhysicsValue();           // 0x004a61b0
    // (GetPhysicsGroup / GetpParentPhysics / IsMobile / GetPosition / GetRotationMat / GetQuaternion /
    //  GetOldPQ / SetPosition / SetOrientation / StoreOldPQ were declared here as NON-virtual duplicates;
    //  they are the real vtable slots 0..17 and now live in the virtual block above. 2026-08-06.)
    // attached-variant helpers (Rigid Physics.cpp) — declared-only, reloc-clean tail calls
    Vector     *GetAttachedPos() const;                     // 0x004a6e00 [DONE base]
    // ORACLE-NAMED from LR2.MAP: `GetRelativeAttachedPos__14cMobilePhysicsFR6Vector ... found in Rigid
    // Physics.cpp`, PS2 0x002157A0. `FR6Vector` (not `CF`) = NON-const member taking `Vector&`, which the
    // PC body confirms with `ret 4`. On PS2 it sits immediately AFTER GetAttachedPos, the same neighbour
    // order as the PC addresses -- the twin corroborates the homing.
    void        GetRelativeAttachedPos(Vector &out);        // 0x004a6ec0
    // ORACLE-NAMED: `cMobilePhysics::GetOffsetFromParentVelWS(Vector&,Vector&)`, PS2 0x00215800, listed
    // between GetRelativeAttachedPos and GetAttachedMat -- exactly the PC address order. `ret 8` confirms
    // the two reference arguments; offset is IN, velWS is OUT.
    void        GetOffsetFromParentVelWS(Vector &offset,
                                         Vector &velWS);    // 0x004a6f00
    Matrix     *GetAttachedMat() const;                     // 0x004a6ff0 [DONE base — static-local-guard lever]
    Quaternion *GetAttachedQ() const;                       // 0x004a7040 [REIMPL base — 2-insn arg-push schedule floor]
    void        SetAttachedPos(const Vector &p);            // 0x004a70c0
    void        SetAttachedQ(const Quaternion &q);          // 0x004a7130 [REIMPL base — this-in-eax + self-copy floor]
    static void ResetPhysicsValues();                       // 0x004a6190 (PS2 0x214550; Rigid Physics.cpp)
    // The physics subobject of a derived object as a POINTER, via the implicit object-argument adjustment
    // of a member call (`skel->MobilePhysics()` = skel + 0x58). Measured 27.11.2026: an explicit
    // derived->base pointer OR reference conversion makes MSVC6 emit a null-check
    // (`test/jz/lea/jmp/xor`) that retail does not have; the member-call adjustment does not. Inline, no
    // symbol, no vtable slot -- layout-neutral.
    cMobilePhysics *MobilePhysics() { return this; }

    // ===== DATA MEMBERS (skeleton spine run 27.11.2026; was a storage-less "method-only view") =====
    // SIZE 0x128, PROVEN: the ctor 0x004a6070 (cMobilePhysics::cMobilePhysics(cObject*, sInit*), called by
    // cGeneralMobile's ctor 0x004bce10 on this+0x58) writes up to +0x124 (inverse mass), and every
    // cGeneralMobile subclass starts its own fields at object +0x180 = 0x58 + 0x128 (cSkeleton +0x18c,
    // cLegoWeapon +0x184, cBonusPickup +0x180, cCamera +0x180).
    // The +0x00..+0x5b prefix is the cAtomPhysics base (see the note above the struct).
    // Member NAMES are repo-local (no PS2 member names exist); each one states the attested use.
    // +0x04..+0x5b: inherited cAtomPhysics part (m_owner, m_collObj, flags/m_immobile, quat, pos, mat, f50,
    // m_restitution, f58).  cMobilePhysics's own members start at +0x5c (PS2 and PC offsets agree from here).
    Vector                 m_oldPos;       // +0x5c  StoreOldPQ / GetOldPQ
    Quaternion             m_oldQuat;      // +0x68  StoreOldPQ / GetOldPQ
    const sInitMobilePhysics *m_initData;  // +0x78  the init descriptor (ctor arg 2; InitMobilePhysics 0x004a61d0
                                           //        re-reads pos +0x00, quat +0x0c, mass +0x28)
    Vector                 m_relPos;       // +0x7c  offset from the parent (Get/SetAttachedPos); Init zeroes
    Quaternion             m_relQuat;      // +0x88  orientation relative to the parent (SetAttachedQ);
                                           //        Init sets identity (0,0,0,1.0f)
    int                    m_98;           // +0x98  Init seeds from 0x00549bb0; meaning TODO
    void SetPhysicsGroup(int group) { m_physGroup = group; }   // [inferred]
    int                    m_physGroup;    // +0x9c  GetPhysicsGroup (ctor: running counter 0x00549bb4++)
    unsigned char          m_a0;           // +0xa0  ctor/Init 0; meaning TODO
    unsigned char          m_a1;           // +0xa1  ctor 0; meaning TODO
    unsigned short         m_a2;           // +0xa2  never touched by ctor/Init
    cMobilePhysics        *m_parentPhysics;// +0xa4  attached-to parent (GetpParentPhysics); 0 = free body
    Vector                 m_linMomentum;  // +0xa8  raw linear vector UpdateVelAndw scales by m_invMass
    Vector                 m_angMomentum;  // +0xb4  raw angular vector UpdateVelAndw copies into m_angVel
    Vector                 m_vel;          // +0xc0  derived velocity (= m_invMass * m_linMomentum)
    Vector                 m_angVel;       // +0xcc  derived angular velocity
    Matrix                 m_matD8;        // +0xd8  3x3 rebuilt by UpdateVelAndw (0x004a4e00); meaning TODO
    Vector                 m_accumFC;      // +0xfc  zeroed by Init; accumulator, meaning TODO
    Vector                 m_accum108;     // +0x108 zeroed by Init; accumulator, meaning TODO
    MatDiag                m_inertia;      // +0x114 local inverse inertia diagonal
    float                  m_mass;         // +0x120 init+0x28
    float                  m_invMass;      // +0x124 1.0f / m_mass
};

// Compile-time layout checks (VC6-safe negative-array form).
LR2_CHECK(sizeof(cMobilePhysics) == 0x128);
LR2_CHECK((unsigned)&((cMobilePhysics *)0)->quat == 0x10);
LR2_CHECK((unsigned)&((cMobilePhysics *)0)->m_oldPos == 0x5c);
LR2_CHECK((unsigned)&((cMobilePhysics *)0)->m_parentPhysics == 0xa4);
LR2_CHECK((unsigned)&((cMobilePhysics *)0)->m_matD8 == 0xd8);
LR2_CHECK((unsigned)&((cMobilePhysics *)0)->m_invMass == 0x124);

#endif // LR2_MOBILEPHYSICS_H
