#ifndef LR2_COLLISIONSYSTEM_H
#define LR2_COLLISIONSYSTEM_H
#include "LayoutCheck.h"

// scInterface Implementation.cpp — the collision-system facade (ciCollisionSystem). PS2 oracle:
// scInterface Implementation.cpp (ciCollisionSystem @ PS2 0x00228200..0x00228900). PC cluster
// ~0x004f4cc0-0x004f4e80. Anchored via the cMemorySystem::GetMemory tag string
// "Creating a new terrain." (PC 0x0054b790, referenced only inside AddTerrainInternal @ 0x004f4d30).
//
// The *Internal methods are a thin registry/pointer-management facade over cCollisionObject /
// cCollisionShell (scShell.cpp) and the scPartitioner spatial index. `this` (the singleton) is
// unused by every method here — the objects are passed as explicit args.

#include "Maths.h"        // Vector -- cCollisionInfo embeds TWO of them BY VALUE since 2026-10-18. Vector
                          //         was already reachable transitively through Partitioner.h; spelled
                          //         explicitly because a by-value member must not depend on that.
#include "Partitioner.h"    // scPartitioner + g_pPartitioner — the spatial index the facade queries
#include "PartitionerInfo.h" // scPartitionerInfo, embedded BY VALUE at cCollisionObject+0x3c
#include "ScSphere.h"        // scSphere, embedded BY VALUE at cCollisionObject+0x70

struct cCollisionObject;   // scShell.cpp — Disable/Enable/~/ctor declared-only below
struct cCollisionShell;    // scShell.cpp — Read declared-only below
// cCollisionInfo — one contact record produced by the collision system (stride 0x4c; consumers walk an
// array of them). DEFINED here 2026-07-31 (was forward-declared in this header, Partitioner.h and
// PartitionerMobile.h, and defined nowhere): cContactForceController::AddContacts 0x004fbe60 needs the
// layout. Field names [inferred] from use; the offsets are evidence.
// Field names [inferred] from use; the offsets are evidence.
//
// PAD SPELLING 2026-10-18 (queue spine-sccoll-sctriangle-layout-scmesh). Two INDEPENDENT T2 evidence runs
// inventoried every touch of this record:
//   docs/evidence/collision/evidence-0050bfd0-scTriangle-RayIntersect-cCollisionInfo-2026-10-18-tri3.md
//     section 8.1 -- the complete write set of a parameter the ORACLE types `cCollisionInfo&`
//     (LR2.MAP:461 mangles it as R14cCollisionInfo, not R6scColl), inside 0x0050bfd0;
//   docs/evidence/collision/evidence-0050b4a0-scTriangle-Intersect-sphere-2026-10-18-tri2.md
//     section 7.3 -- the same surface on the scColl side, filled by helpers 0x0050b910 / 0x0050ba00 /
//     0x0050bc70.
// Two of this struct's three pads are NOT padding: +0x00 and +0x18 are each written as three dwords.
// Re-spelling them is PURELY ADDITIVE -- pad00 was 0x0c and pad18 was 0x0c, and a Vector is 0x0c, so no
// offset and no size moves: sizeof(cCollisionInfo) is 0x4c before and 0x4c after, proven with the VC6
// toolchain (negative-array-size typedef assert, non-vacuity controls assert 0x48 and 0x50 FAIL). The
// largest non-frame displacement in the 304-instruction body is 0x4a, which is what fixes the tail.
//
// This is a RECORD, and it is NOT scColl (see include/ScMesh.h: that class is 0x1a9c+ and is proven
// distinct four ways in tri3 section 8.2). Conversely, that scColl's 0x4c-stride arrays hold objects of
// THIS type is [inferred], not proven.
struct cCollisionInfo {
    Vector         hitPoint;     // +0x00  THE HIT POINT, written as three dwords at 0x0050c332 / 0x0050c338 /
                                 //        0x0050c342 (it is P + t*D); the PS2 twin writes the same three at
                                 //        param_4[0..2]. The sphere overload instead copies a scVertex
                                 //        position here (0x0050b711-0x0050b722), so "hit point" is the shared
                                 //        role. The WRITE is PROVEN; the NAME is [inferred] (no consumer has
                                 //        yet been read that names both this field and the next one).
    Vector         normal;       // +0x0c contact normal; name [inferred]. PC 0x00508b8b /
                                 // PAL pair Intersect passes this member to Vector::operator*=.
                                 // Ray and sphere producers agree on all three component stores.
    Vector         normalCopy;   // +0x18  A SECOND COPY OF THE SAME NORMAL: `add edi,0x18` at 0x0050c36a,
                                 //        written at 0x0050c36d / 0x0050c372 / 0x0050c378 from the same ESI;
                                 //        PS2 agrees at param_4[6..8]. The duplicate is load-bearing -- on
                                 //        the sphere path this field is the SECOND argument of
                                 //        scSphere::FindCollisionDepth(rec+0x00, rec+0x18) at 0x0050b863.
                                 //        NAME [inferred]; the write and the role as an argument are proven.
    // +0x24 -- the hit distance along the sensor ray. NAMED 2026-08-01 from
    // cWeaponSlizer::PreparePhysics, which reads it as `info.dist - 1.2f`. Split out of the existing
    // padding, so the struct size and every other field offset are unchanged.
    float          dist;
    // +0x28 / +0x2c -- the two colliding PHYSICS BODIES. RETYPED 30.11.2026 from the `cContactBody` view:
    // every consumer uses them as cAtomPhysics -- slot 0 IsMobile, slot 5 GetPosition, slot 14
    // StoreSpecialContact (the old view's `OnContact`), the non-virtual GetSurfaceProps, and the owner at +0x04.
    union {
        struct {
            struct cAtomPhysics *bodyA;  // +0x28
            struct cAtomPhysics *bodyB;  // +0x2c
        };
        struct cAtomPhysics *bodies[2]; // indexed by SetupContactPoints on PC and PAL
    };
    cAtomPhysics *GetOtherBody(cAtomPhysics *body) { return bodyA == body ? bodyB : bodyA; }   // [inferred]
    // +0x28..+0x49 -- 34 BYTES, AN UNPROVEN GAP, and it stays one. Neither evidence run touches it: the
    // ray row's displacement inventory skips from +0x24 straight to +0x4a, and on the scColl side the
    // exhaustive scan over all 11 rowed scColl:: rows found ZERO accesses anywhere in +0x28..+0x49.
    // Two of the 34 bytes are named by a DIFFERENT consumer (bodyA/bodyB, from
    // cContactForceController::AddContacts 0x004fbe60) and the adjacent row 0x004f9cb0 tests bits at
    // +0x3a / +0x3e -- but that is two bytes in a different place, and it does not name the rest. Closing
    // this needs a consumer, not a plausible field. The padding is left exactly as it was.
    // +0x30 -- A VECTOR (named 30.11.2026): cLegoCar::CollisionCallBack 0x00444a00 takes its length
    // (dot with itself, fsqrt) as the impact magnitude, and CollisionEffectCallBack multiplies +0x30 by the
    // normal. NOTE the old remark above about row 0x004f9cb0 testing bits at +0x3a: that is inside this Vector,
    // so that row must be reading a different record type -- left as a TODO, not reconciled here.
    Vector         impulse;      // +0x30 relative contact-point velocity in RespondToCollisions and the solver
    Vector         secondHitPoint; // +0x3c point in the second body's frame, used by SetupContactPoints
    unsigned short flags;        // +0x48  bit 0x40 = skip, bit 0x20 = notify both bodies, bit 0x02 = contact
    // +0x4a -- a WORD, not a byte. The write is `mov word ptr [edi+0x4a],dx` (0x0050c364; 0x0050b829 on
    // the scColl side), so +0x4b is its HIGH BYTE and is not a separate field -- that is what fixes the
    // record's proven tail at 0x4c, which is also the stride of scColl's three record arrays. The formula
    // is PROVEN and identical on both rows:
    //     [X+0x4a] = (4 * triangleIndex) | (old & 3)
    // with triangleIndex = (this - [0x006ff018]) / 0x1c, a pointer delta over the runtime triangle-array
    // base (the 0x92492493 signed-divide magic; [0x006ff018] is RUNTIME-ONLY -- past the .data file
    // backing at 0x00554000 -- so it may never be lifted as a literal). Bit 1 is set by
    // `or byte ptr [X+0x4a],2` (0x0050c323, and 0x0050b7f8 on the sphere row) and PC DOES NOT CLEAR BIT 1;
    // the PS2 spelling is `& 0xfd | 2`. Two agents measured that asymmetry independently on two different
    // rows, so it is SYSTEMATIC -- do not copy the PS2 form into this reconstruction. UNPROVEN: what the
    // low 2 bits MEAN to a consumer (both packets hand it on unresolved).
    union {
        unsigned short f4a;      // +0x4a
        struct {
            unsigned short normalSide : 1; // [inferred] set by the shape query's dot comparison
            unsigned short triangleFeature : 1;
            unsigned short triangleIndex : 14;
        };
    };

    void SwapObjects(Vector *offset, cAtomPhysics *a, cAtomPhysics *b); // 0x004b96f0
    void Draw(cCollisionInfo *, int);                                   // LR2.MAP, unused; return type [inferred]
    void Inverse();                                                     // LR2.MAP, unused; return type [inferred]
    void Transform(Matrix *, Vector *);                                 // LR2.MAP, unused; return type [inferred]
};                               // 0x4c

// (cContactBody -- the old slot-14 view of a collision body -- was replaced by cAtomPhysics 30.11.2026.)
struct cAtomPhysics;
struct cMobilePhysics;
struct cTerrain2;

// Per-body input and output for the collision solver (PC 0x004fc1f0, PAL 0x00212df0).
struct cPhysicsCollInfo {
    Vector       *linearMomentum;  // +0x00 [inferred]
    Vector       *angularMomentum; // +0x04 [inferred]
    float         inverseMass;     // +0x08 [inferred]
    const Matrix *inverseInertia;  // +0x0c [inferred]
    float         restitution;     // +0x10 [inferred]
    Vector        v14;             // +0x14 delta linear momentum
    Vector        v20;             // +0x20 delta angular momentum
};

struct cCollisionPhysics {
    static void TrackCollisionImpulse(cPhysicsCollInfo &body, cCollisionInfo &contact);
    static void ObjectCollisionImpulse(cPhysicsCollInfo &a, cPhysicsCollInfo &b, cCollisionInfo &contact);
    static void MoveEmbeddedMobiles(cMobilePhysics *a, cMobilePhysics *b, cCollisionInfo &contact);
    static void MoveEmbeddedObject(cMobilePhysics *body, cCollisionInfo &contact);
};

// --- engine allocator (Memory.cpp) ---
extern void *operator new(unsigned int size);        // OG 0x004a4190
extern void operator delete(void *p);                // OG 0x004a41b0
inline void *operator new(unsigned int, void *p) { return p; }   // placement new

#include "MemorySystem.h"   // cMemorySystem spine (GetMemorySys/GetMemoryHigh@0x4a4050/FreeMemory@0x4a4150)

// --- collision primitives (scShell.cpp) modelled declared-only for reloc-clean calls ---
struct Matrix;             // math 3x3 (9 floats) — spine type in Maths.h
struct scOBox;
struct scSphere;
struct scShape;

// ---- collision spine data (03.12.2026; layouts from the PS2 scShell.cpp ctors, which the PC ctors
// 0x004d7eb0 / 0x004d78b0 reproduce store for store) -------------------------------------------------

// scPhysics -- NAME PS2-attested (__ct__9scPhysicsFv, constructed at cCollisionObject+0x04). 0x30 bytes:
// the scChilds::GetPhysics stride is id*0x30, and Update(const scPhysics&,...) reads pos then the matrix.
struct scPhysics {
    Vector pos;               // +0x00
    Matrix mat;               // +0x0c (3x3)
    scPhysics();              // 0x004f50e0
    int PositionHasChanged(const Vector &, const Matrix &) const;       // LR2.MAP, unused; return type [inferred]
    scPhysics(const Vector &);                                          // LR2.MAP, unused
    scPhysics(const Vector &, const Matrix &);                          // LR2.MAP, unused
};

// scCollisionManager::Intersect fills contacts at numContacts * sizeof(cCollisionInfo).
// The PAL constructor (0x00228cb0) walks the array, constructs both transforms, then
// clears the count and object pair. PC InitCollisionSystem inlines it at 0x004b9689.
struct scCollisionManager {
    cCollisionInfo    contacts[256];
    int               numContacts;      // +0x4c00
    cCollisionObject *objectA;          // +0x4c04
    cCollisionObject *objectB;          // +0x4c08
    scPhysics         relativePhysics;  // +0x4c0c, B relative to A
    scPhysics         physics4c3c;
    int               state4c6c;        // reset at the start of Intersect

    scCollisionManager() {
        numContacts = 0;
        objectA = 0;
        objectB = 0;
    }
    int Intersect(cCollisionObject *a, cCollisionObject *b); // 0x00508a10
    int ShapeBoxRayIntersect(scShape *shape, scOBox *box);   // 0x00508ca0
};

extern scCollisionManager *pCollisionManager; // 0x00679e30, PAL pCollisionManager at 0x003a2928
LR2_CHECK(sizeof(cCollisionInfo) == 0x4c);
LR2_CHECK(sizeof(scCollisionManager) == 0x4c70);

// scBoundingVolume -- NAME PS2-attested (scBoundingVolume::scBoundingVolume(const Vector&,const Vector&),
// scInterface Implementation.cpp; the PC build inlines it). 7 dwords at cCollisionShell+0x1c. Field
// names are ours: SetupAsRay stores the radius LAST into +0x00 and the min/max pair into +0x04/+0x10.
// The default ctor is INLINE. One chained assignment gives the order of the stores -- both the PS2 and the PC shell
// ctors emit these seven stores in this order between scShape() and scChilds().
struct scBoundingVolume {
    float  radius;            // +0x00
    Vector min;               // +0x04
    Vector max;               // +0x10
    // The box between two corners, and the radius of the sphere round the origin that holds it: expanded in
    // cCollisionShell::ResetBoundingBox 0x004d7910 and in the terrain constructor 0x004d7be0.
    scBoundingVolume(const Vector &low, const Vector &high)
    {
        max = high;
        min = low;
        Vector centre = max;
        centre += min;
        centre *= 0.5f;
        Vector half = max;
        half -= min;
        half *= 0.5f;
        float farthest = -1000000.0f;
        Vector corners[8] = {
            Vector(-1.0f, -1.0f, -1.0f), Vector(1.0f, -1.0f, -1.0f), Vector(-1.0f, 1.0f, -1.0f), Vector(1.0f, 1.0f, -1.0f),
            Vector(-1.0f, -1.0f, 1.0f), Vector(1.0f, -1.0f, 1.0f), Vector(-1.0f, 1.0f, 1.0f), Vector(1.0f, 1.0f, 1.0f)
        };
        for (int i = 0; i < 8; i++) {
            Vector corner = centre;
            corner.x += half.x * corners[i].x;
            corner.y += half.y * corners[i].y;
            corner.z += half.z * corners[i].z;
            float distance = corner.Dot(corner);
            if (distance > farthest)
                farthest = distance;
        }
        radius = (float)sqrt(farthest);
    }
    scBoundingVolume() {
        min.x = max.x = min.y = max.y = min.z = max.z = radius = 0.0f;
    }
};

struct scAABBtree;
struct scTerrain;

// scShape -- embedded at cCollisionShell+0x04, 0x18 bytes (PS2 Allocate/Delete/Read agree).
struct scShape {
    scAABBtree *m_tree;       // +0x00  0x100-byte tree (Allocate arg 3; Read reserves 0x100)
    scTerrain  *m_terrain;    // +0x04  0x14-byte terrain (Allocate arg 4)
    scSphere   *m_spheres;    // +0x08  scSphere[m_numSpheres] (0x14 each; include/ScSphere.h)
    scOBox     *m_boxes;      // +0x0c  scOBox[m_numBoxes] (stride 0x3c)
    int         m_numSpheres; // +0x10
    int         m_numBoxes;   // +0x14

    scShape();                // 0x004f9100 (PS2 0x002617a0)
    scShape(cTerrain2 *terrain);   // 0x004f9110
    // PS2 ~cCollisionShell inlines `if (&m_shape) Delete()` for this member: an inline dtor calling Delete.
    ~scShape() { Delete(); }
    void Reset();             // 0x004f9150
    void Allocate(int spheres, int boxes, int tree, int terrain);  // 0x004f9490 (PS2 scShape::Allocate(int,int,int,int))
    void Delete();            // 0x004f9640
    int  Read(int cursor);    // 0x004fa930
    struct Vector GetPmin() const;   // 0x004f91f0 (PS2 GetPmin__7scShapeCFv 0x261860)
    struct Vector GetPmax() const;   // 0x004f9340 (PS2 GetPmax__7scShapeCFv 0x261aa0)
    int  Write(char *buf, int &total, int mode);   // 0x004fab80
    int Intersect(scShape *other);              // 0x004f96a0
    int Intersect(scSphere &sphere);            // 0x004f97f0
    int Intersect(scOBox &box);                 // 0x004f9d50
    int RayIntersect(const Vector &origin, const Vector &direction, cCollisionInfo &info); // 0x004fa210 (PS2 0x002632b0)
    int ShapeBoxRayIntersect(scOBox &box, cCollisionInfo &contact); // 0x004fa2b0
    int ByteAlloc();                                                    // LR2.MAP, unused; return type [inferred]
};

// scChilds -- the child-shell hierarchy embedded at cCollisionShell+0x38 (scHierarchy.cpp). 0x14 bytes;
// roles from the six byte-matched/reimplemented bodies in src/collision/ScHierarchy.cpp.
struct scChilds {
    scPhysics        *m_physics;     // +0x00  per-child physics records (stride 0x30)
    int              *m_index;       // +0x04  child ordinal -> shell index
    int               m_numPhysics;  // +0x08
    cCollisionShell **m_shells;      // +0x0c
    int               m_numShells;   // +0x10

    scChilds();    // 0x004fa5e0
    ~scChilds();   // 0x004fa600
    void **AddCollisionObjects(struct cCollisionObject *parent, int &outCount);  // 0x004fa7f0 (PS2 0x003362e0)
    const scPhysics *GetPhysics(int id) const;   // 0x004fa8b0 (PS2 GetPhysics__8scChildsCFi 0x00336400)
    int Read(int base);                          // 0x004fa790 (PS2 Read__8scChildsFPc 0x00336220; kept int, see ScHierarchy.cpp)
    char *Write(char *buf, int &total, int mode);  // 0x004fa670 (PS2 Write__8scChildsFPcRii 0x00335DE0)
    int ByteAlloc();                                                    // LR2.MAP, unused; return type [inferred]
    int HasATerrain();                                                  // LR2.MAP, unused; return type [inferred]
    int IsEmpty();                                                      // LR2.MAP, unused; return type [inferred]
    scChilds(cCollisionObject **, int);                                 // LR2.MAP, unused
};

struct cCollisionObject {
    cCollisionShell   *m_shell;        // +0x00
    scPhysics          m_physics;      // +0x04  world transform (Update stores pos + matrix here)
    cAtomPhysics      *m_atom;         // +0x34  (ctor arg 2; children are Added against it)
    int                m_unk38;        // +0x38  ctor 0
    scPartitionerInfo  m_partInfo;     // +0x3c  (0x34)
    scSphere           m_sphere;       // +0x70  zeroed by the ctor through a base of its own (0x004d7ed3); name [inferred]
    cCollisionObject  *m_parent;       // +0x84  back-link set by scChilds::AddCollisionObjects
    unsigned int       m_childIndex : 31;  // +0x88  ordinal into the parent shell's scChilds (bitfield xor idiom)
    unsigned int       m_isRay : 1;        //        bit 31: SetupAsRay sets it; the ctor score is 0 when set [inferred]
    cCollisionObject **m_children;     // +0x8c
    int                m_numChildren;  // +0x90
    int                m_score;        // +0x94  100000000*(terrain) + 100000*(tree) + spheres + 8*boxes [name inferred]

    float GetRadius();                                // header inline below (LR2.MAP GetRadius__16cCollisionObjectFv)
    void CalculateScore();                            // header inline below; name [inferred]
    cCollisionObject(cCollisionShell *shell, cAtomPhysics *atom); // OG 0x004d7eb0
    ~cCollisionObject();                              // OG 0x004d7fa0 [non-virtual]
    void Disable();                                   // OG 0x004d8110
    void Enable();                                    // OG 0x004d8150
    // 0x004d8460. **NAME AND SIGNATURE ORACLE-ATTESTED 2026-08-13**: the PS2 twin of
    // cWeaponSensor::InitialiseObject calls it as SetupAsRay__16cCollisionObjectFRC6VectorRC6Vectorf, and
    // that mangling fixes the parameters outright -- (const Vector&, const Vector&, float). The address had
    // NO row and NO view anywhere in the tree. Declared-only and non-virtual, so it is inert for consumers.
    void SetupAsRay(const Vector &origin, const Vector &dir, float length);     // OG 0x004d8460
    // Two LR2.MAP-attested Update overloads, adjacent in scShell.cpp. The Vector/Matrix one stores the new
    // transform then recurses into the children; the scPhysics one is what it recurses THROUGH.
    void Update(const Vector &pos, const Matrix &mat, const int &group);        // OG 0x004d7ff0
    void Update(const scPhysics &a, const scPhysics &b, const int &group);      // OG 0x004d8090
    // OG 0x004d8300 (PS2 0x00229E80; LR2.MAP:7458 UpdateBox__16cCollisionObjectFiRC6VectorRC10Quaternion).
    // Writes slot `index` of the shell's packed OBB array (shell @this+0x00, array @shell+0x0c, count
    // @shell+0x14, stride 0x14) with the three floats of `v`. The Quaternion is IGNORED on BOTH
    // platforms. The upper bound is `index <= count` -- an OFF-BY-ONE IN THE ORIGINAL, reproduced.
    void UpdateBox(int index, const Vector &v, const Quaternion &q);           // OG 0x004d8300
    // LR2.MAP / PS2 twins GetOBox__16cCollisionObjectCFR6scOBox, RayIntersect__16cCollisionObjectFRC6VectorT1R14cCollisionInfo
    void GetOBox(struct scOBox &box) const;                                     // OG 0x004d8330
    unsigned RayIntersect(const Vector &a, const Vector &b, struct cCollisionInfo &ci); // OG 0x004d81b0
    const Vector &GetPosition() const;                                  // LR2.MAP, unused; return type [inferred]
};

struct Vector;    // forward-declared here too (the declaration below sits after cCollisionShell)
struct scSphere;  // 0x14: {Vector centre @+0x00; float radius @+0x0c; float radiusSquared @+0x10} -- include/ScSphere.h

// scOBox — the 0x3c-byte oriented bounding box: {Vector centre @+0x00; float rot[9] @+0x0c;
// Vector halfExtent @+0x30} = 15 floats.
// CORRECTED 2026-08-08g: this first read as {min, m[9], max} because BuildBoundingBox accumulates a
// min/max pair -- but only in LOCALS. It converts on the way out (centre = (min + max) * 0.5,
// halfExtent = (max - min) * 0.5), and GetBoundingSphere 0x005069e0 copies +0x00 as the sphere centre
// and stores |+0x30| as its radius. Comment-only fix: no member names were in use, so no codegen moves.
// Layout read off scOBox::BuildBoundingBox's own stores (it writes [0..2], the 3x3 identity at [3..11]
// and [0xc..0xe]) and corroborated by the 0x3c stack frame every caller reserves for one.
// NAME ATTESTED: LR2.MAP carries scOBox::BuildBoundingBox and scOBox::GetBoundingSphere(scSphere&).
// PROMOTED here 2026-08-08d from a .cpp-LOCAL definition in src/collision/ScShape.cpp (which carried
// only GetPmin/GetPmax). Defining a second copy in this header was a `C2011 type redefinition` that
// silently turned ScShape.cpp into a NOLABEL gate failure -- promote, never re-define.
// The 0x3c size is corroborated three ways: BuildBoundingBox's own stores, the 0x3c stack frame every
// caller reserves, and ScShape.cpp's oriented-box array walk (count +0x14, STRIDE 0x3c).
// Layout from the PS2 ctor __ct__6scOBoxFv 0x0034e440 (Vector @+0, an empty 3-Vector ctor loop over
// +0x0c..+0x2f = the rotation, Vector @+0x30) and GetBoundingSphere (centre = +0x00, radius = |+0x30|, so
// +0x30 is the half-extent). Member names [inferred]. Was `float raw[15]` until 2026-12-05.
struct scOBox {
    Vector m_centre;                                  // +0x00
    Vector m_axis[3];                                 // +0x0c  PAL ctor walks three Vectors; name [inferred]
    Vector m_halfExtent;                              // +0x30
    scOBox();                                         // OG 0x00505300 (PS2 0x0034e440): zero centre + half-extent

    // Header inline, name [inferred]. The axis-aligned box between two corners: expanded in
    // cCollisionObject::GetOBox 0x004d8330 and at the end of BuildBoundingBox 0x00506e60.
    void SetCorners(const Vector &low, const Vector &high)
    {
        m_centre = high;
        m_centre += low;
        m_centre *= 0.5f;
        m_halfExtent = high;
        m_halfExtent -= low;
        m_halfExtent *= 0.5f;
        float *rotation = &m_axis[0].x;
        for (unsigned int row = 0; row < 3; row++) {
            for (unsigned int column = 0; column < 3; column++) {
                if (row == column)
                    rotation[row * 3 + column] = 1.0f;
                else
                    rotation[row * 3 + column] = 0.0f;
            }
        }
    }
    void BuildBoundingBox(cCollisionObject **objs, int count, const Vector *mn,
                          const Vector *mx);          // OG 0x00506e60 (PS2 0x00350750) [declared-only]
    // PS2 renders these as GetPmin__6scOBoxCFv / GetPmax__6scOBoxCFv; both are called from inside
    // BuildBoundingBox and from scShape::GetPmin/GetPmax.
    Vector GetPmin() const;                           // OG 0x00506a30
    Vector GetPmax() const;                           // OG 0x00506b90 [inferred sibling]
    // ATTESTED: LR2.MAP carries scOBox::GetBoundingSphere(scSphere&) const (PS2 0x00350450).
    // scSphere is defined in include/ScSphere.h (0x14 bytes, the scShape::m_spheres stride) and only
    // forward-declared here -- a reference parameter needs no complete type.
    void GetBoundingSphere(scSphere &out) const;      // OG 0x005069e0
    // Added together in ONE header touch (2026-08-08k) -- every scOBox method needs a declaration here,
    // and each edit to this header costs a re-gate of all NINE dependents, so they are batched.
    // The box corner furthest along (FindMax, PS2 0x0034e490) or against (FindMin, LR2.MAP
    // FindMin__6scOBoxCFRC6VectorP6Vector) a direction. FindCollisionDepth returns a float penetration depth
    // clamped at >= 0 (PS2 0x00350600, attested by a single-slot order bracket).
    void  FindMax(const Vector &dir, Vector *out) const;                   // OG 0x005054d0
    void  FindMin(const Vector &dir, Vector *out) const;                   // OG 0x00505370
    float FindCollisionDepth(const Vector &a, const Vector &b) const;      // OG 0x00506cf0
    int Intersect(scSphere &sphere, int reversed); // PC 0x00505630, PAL scOBBox.cpp
    int Intersect(scOBox &box);                   // OG 0x005066f0 (PS2 0x0034f9a0)
    void Draw(const scPhysics *physics) const;    // LR2.MAP Draw__6scOBoxCFPC9scPhysics, no PC body; return type unattested
    scOBox(const Vector &centre, const Vector &halfExtent, const Matrix &rotation); // LR2.MAP __ct__6scOBoxFRC6VectorRC6VectorRC6Matrix, no PC body; names [inferred]
    // Separating-axis test against `box` (PS2 0x0034ecf0). Fills the 15 candidate axes and their
    // overlaps; returns 0 at the first separating axis. Return type unattested (MAP gives params only).
    int Overlap(const scOBox &box, Vector &offset, Vector *axes, float *overlaps) const; // OG 0x00505ae0
    // LR2.MAP FindMinBoxOverlap__6scOBoxCFRC6scOBoxR6VectorR6VectorRfRi (PS2 0x0034f7a0); parameter names [inferred].
    int FindMinBoxOverlap(const scOBox &box, Vector &offset, Vector &axis, float &depth, int &axisIndex) const; // OG 0x00506580
};

struct cCollisionShell {
    int              m_type;        // +0x00  0x82 (cCollisionShell::Read refuses anything else)
    scShape          m_shape;       // +0x04
    scBoundingVolume m_bound;       // +0x1c
    scChilds         m_childs;      // +0x38
    int              m_unk4c;       // +0x4c  ctor 0; cleared again on Read [role unknown]

    cCollisionShell(cTerrain2 *terrain);              // OG 0x004d7be0
    cCollisionShell(const scOBox &box);               // OG 0x004d78b0 [inferred: the scOBox overload,
                                                      // reached only from GenerateBoundingBoxInternal]
    void ResetBoundingBox(const scOBox &box);         // OG 0x004d7910 (PS2 0x00229410) -- ATTESTED
    ~cCollisionShell();                               // OG 0x004d7bc0 [non-virtual]
    char *Write(char *dst, int &err, int size);       // OG 0x004fab00 -- returns the cursor (tail call to scChilds::Write; scChilds::Write stores it)
    int Read(char *buf);                              // OG 0x004fa8f0
    unsigned RayIntersect(const Vector &a, const Vector &b, struct cCollisionInfo &ci); // OG 0x004d8190
    int LinkChildren(int base);                       // OG 0x004fa790 [inferred; recursively calls Read]
    void Compact(cCollisionShell *&, int &);                            // LR2.MAP, unused; return type [inferred]
    void Reset(cTerrain2 *);                                            // LR2.MAP, unused; return type [inferred]
    cCollisionShell(scShape &);                                         // LR2.MAP, unused
    cCollisionShell();                                                  // LR2.MAP, unused
};

// Layout guards (negative array size = VC6 static assert; emit no code).
LR2_CHECK(sizeof(scPhysics) == 0x30);
LR2_CHECK(sizeof(scBoundingVolume) == 0x1c);
LR2_CHECK(sizeof(scShape) == 0x18);
LR2_CHECK(sizeof(scChilds) == 0x14);
LR2_CHECK(sizeof(cCollisionShell) == 0x50);
LR2_CHECK(sizeof(cCollisionObject) == 0x98);

inline float cCollisionObject::GetRadius() { return m_shell->m_bound.radius; }

// How costly the shell is to test against. Header inline, name [inferred]: the ctor 0x004d7eb0 and SetupAsRay
// 0x004d8460 both expand it, with the same second store of 0 for a ray.
inline void cCollisionObject::CalculateScore()
{
    m_score = 0;
    if (m_shell != 0) {
        if (m_isRay) {
            m_score = 0;
        } else {
            if (m_shell->m_shape.m_terrain != 0)
                m_score = 100000000;
            if (m_shell->m_shape.m_tree != 0)
                m_score += 100000;
            m_score += m_shell->m_shape.m_numSpheres;
            m_score += m_shell->m_shape.m_numBoxes * 8;
        }
    }
}

struct Vector;             // math vector (3 floats) — declared-only, only its address is passed

struct cCollisionSystem {
    virtual ~cCollisionSystem() {}
    virtual int FindCollision(cCollisionInfo *&out) = 0;
    virtual int GetClosestMobiles(const Vector &v, float radius, void *out) = 0;
    virtual unsigned RayIntersect(const Vector &a, const Vector &b, cCollisionInfo &ci) = 0;
    virtual void UpdatePosition(cCollisionObject *obj, const Vector &v, const Matrix &m, int group) = 0;
    virtual void UpdateBox(cCollisionObject *obj, int index, const Vector &v, const Quaternion &q) = 0;
    virtual void ClearAll() = 0;
    virtual float RestObject(cCollisionObject *obj, const Vector &dir, float minimumStep) = 0;

    static void *FixUpPointers(cCollisionShell *shell);                        // 0x004b97f0
    static void *Add(cCollisionShell *shell, cAtomPhysics *atom);              // 0x004b9810
    static void  DisableCollisions(cCollisionObject *obj);                     // 0x004b9830
    static void  EnableCollisions(cCollisionObject *obj);                      // 0x004b9850
    static int   Delete(cCollisionObject *&obj);                              // 0x004b9870
    static int   FreeMemory(cCollisionShell *&shell);                         // 0x004b9890
    static void *AddTerrain(cTerrain2 *terrain);                              // 0x004b98b0
    static void  GenerateBoundingBox(cCollisionShell *&shell, cCollisionObject **objs,
                                     int count, const Vector *mn, const Vector *mx); // 0x004b98d0
    // NOT a static: a __THISCALL MEMBER with a DEAD `this`, invoked on the singleton. Both PC call
    // sites (0x004453c9, 0x00445427 in cCarShellManager) load `mov ecx,[0x00679e34]` = pCollisionSystem
    // right before calling. The CALLEE cannot discriminate -- a dead-`this` thiscall with two stack args
    // and a 2-arg __stdcall are byte-identical (both `ret 8`, args at [esp+4]/[esp+8]) -- so this was
    // modelled `static __stdcall` and byte-matched anyway. Only a cross-TU caller pins it.
    // Also RETURNS the object (eax = obj on both exits), matching the PS2 oracle
    // `ChangeShell__16cCollisionSystemF...` (0x002292c0, `F` = non-static; param_1/this unused).
    // CORRECTED 2026-07-21 from evidence; the 0x004b9900 golden still byte-matches.
    cCollisionObject *ChangeShell(cCollisionObject *obj, cCollisionShell *shell); // 0x004b9900
    void DeleteZone(cCollisionObject *&);                               // LR2.MAP, unused; return type [inferred]
    float GetBoundingRadius(cCollisionShell *);                         // LR2.MAP, unused; return type [inferred]
    int GetBoundingSphere(cCollisionObject *, Vector &, float &);       // LR2.MAP, unused; return type [inferred]
    int IsUpToDate(cCollisionShell *);                                  // LR2.MAP, unused; return type [inferred]
    cCollisionObject *NewZone(float, cAtomPhysics *);                   // LR2.MAP, unused; return type [inferred]
    void UpdateZone(cCollisionObject *, const Vector &);                // LR2.MAP, unused; return type [inferred]
    void Visualise(cCollisionObject *);                                 // LR2.MAP, unused; return type [inferred]
};

// The two allocators request eight bytes. The constructor writes only the virtual pointer.
struct ciCollisionSystem : cCollisionSystem {
    void  *AddInternal(cCollisionShell *shell, cAtomPhysics *atom);   // 0x004f4cf0
    void  *AddTerrainInternal(cTerrain2 *terrain);                  // 0x004f4d30
    void  *FixUpPointersInternal(cCollisionShell *shell);            // 0x004f4cc0
    int    DeleteInternal(cCollisionObject *&obj);                   // 0x004f4dc0
    void   DisableObjectInternal(cCollisionObject *obj);            // 0x004f4df0
    void   EnableObjectInternal(cCollisionObject *obj);            // 0x004f4e00
    int    FreeMemoryInternal(cCollisionShell *&shell);            // 0x004f4e10
    int    FindCollision(cCollisionInfo *&out);                     // 0x004f4e40
    void   GenerateBoundingBoxInternal(cCollisionShell *&shell, cCollisionObject **objs,
                                       int count, const Vector *mn, const Vector *mx); // 0x004f4ff0
    // Leaf rows banked 2026-10-17 (batch impl-tier1-collision-7rows-251b). All five ignore `this`.
    void    ClearAll();                                    // 0x004f4c50 (PS2 0x00228200) master-list walk -> Disable
    void    UpdateBox(cCollisionObject *obj, int index, const Vector &v,
                      const Quaternion &q);                // 0x004f4c80 (PS2 0x00228250) null-guarded forward
    void    UpdatePosition(cCollisionObject *obj, const Vector &v, const Matrix &m,
                           int group);                     // 0x004f4ca0 (PS2 0x00228280) null-guarded forward
    int     GetClosestMobiles(const Vector &v, float radius, void *out);  // 0x004f4e70 (PS2 0x00228530) forward
    unsigned RayIntersect(const Vector &a, const Vector &b, cCollisionInfo &ci); // 0x004f4e90 (PS2 0x00228540) forward
    float RestObject(cCollisionObject *obj, const Vector &dir, float minimumStep); // 0x004f4eb0
private:
    int Interfer(cCollisionObject *obj); // name inferred from the MAP and the RestObject probe
    unsigned char unknown04[4]; // extent observed on PC and PAL, purpose unknown
public:
    void VisualiseInternal(cCollisionObject *);                         // LR2.MAP, unused; return type [inferred]
};

// --- scInterface.cpp: public cCollisionSystem facade ------------------------------------------
// The public collision API (PS2 owner: scInterface.cpp, a DISTINCT .obj from the ciCollisionSystem
// *Internal impl above which lives in scInterface Implementation.cpp /
// src/collision/ScInterfaceImplementation.cpp). Each
// public method lazily ensures the singleton (InitCollisionSystem, OG 0x004b95e0) then
// forwards to the corresponding ciCollisionSystem::*Internal on the global instance pCollisionSystem.
// NAME IS ORACLE-ATTESTED: LR2.MAP carries `pCollisionSystem (object,global) found in scInterface.cpp`
// and `003A2920 00000004 .sbss pCollisionSystem` -- the 4-byte size corroborates a POINTER, matching the
// model here. RENAMED 2026-07-30 from the repo-local `g_pCollisionSys` (6 files / 27 sites), on the
// user's call; metric-neutral, since the type and linkage are unchanged.
extern ciCollisionSystem *pCollisionSystem;            // 0x00679e34  (lazily-built singleton)
void InitCollisionSystem();                // OG 0x004b95e0 (PAL 0x00228950)



#endif // LR2_COLLISIONSYSTEM_H
