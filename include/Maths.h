#ifndef LR2_MATHS_H
#define LR2_MATHS_H
#include <math.h>   // sqrt (intrinsic under /O2) -- Vector::GetLength

// maths.cpp — the engine's math value types + constants. PS2 oracle: maths.cpp (28 functions, 3 data),
// which owns Vector, Matrix, Quaternion, MatDiag and cCompressedQuat. PC obj 0x004a4c80-0x004a6070.
//
// SPINE HEADER. `Vector` previously had NINE definitions across the tree (Foyer.h, Partitioner.h's
// old Vector.h, Camera.cpp, CinematicOperator.cpp, BoundingBox.cpp, FoyerCtor.cpp, Maths.cpp,
// TerrainCollision.cpp, TerrainGeneric.cpp) and EIGHT of them were wrong — a bare POD
// `struct Vector { float x, y, z; };`. The oracle proves Vector is a value class with constructors:
//
//   Vector::Vector()                        PS2 0x0020be60  (8 bytes = empty body)
//   Vector::Vector(float,float,float)       PS2 0x00209a50  (20 bytes)
//   Vector::Vector(const Vector&)           PS2 0x00209a30
//   Vector::operator =(const Vector&)       PS2 0x00261f30
//   Vector::operator +=(const Vector&)      PS2 0x00262240
//   Vector::GetLengthSquared() const        PS2 0x0028abe0
//   Vector::GetLength() const               PS2 0x00291fc0
//   Vector::Normalise()                     PS2 0x002e3900  (out-of-line, maths.cpp)
//   Vector::LinearInterpolation(const Vector&,const Vector&,float)  PS2 0x002e3980
//   Vector::operator *=(const Matrix&)      PS2 0x002e3ab0
//   Vector::TransposedMatMul(const Matrix&) PS2 0x002e3b30
//
// Note WHERE those live: Normalise/LinearInterpolation/operator*=/TransposedMatMul are out-of-line in
// maths.cpp, but the ctors, GetLength(Squared) and the operators are emitted into Camera.cpp /
// Models.cpp / Minifigs.cpp / Lego Racer.cpp / scShape.cpp — i.e. into TUs that merely USE them. That
// is the signature of INLINE members declared in this header, emitted per-TU where the compiler
// declined to inline, with the linker keeping one copy. Hence: header, not maths.cpp.

// PI as a namespace-scope const float DEFINED in this header (0x40490fdb). In C++ that has INTERNAL
// linkage, so every TU that uses it gets its OWN .rdata copy -- exactly the OG, which has a private pi slot
// per compiland (pi1, docs/evidence/_audit/pi-symbol-provenance-pi1-2026-10-17.md: 277 slots, each slot's
// referrers confined to one compiland; scPartitioner's is 0x0053708c, Car's 0x00536664, Wheel's 0x00536804,
// SplineSkeleton's 0x00536ab4, TerrainGeneric's 0x00536728). VC6 does not fold a float const, so file-scope
// users like `float gTwoPi = PI + PI;` still run a dynamic initializer (`fld [pi]; fadd st,st`).
// Was one shared `extern const float PI` until 2026-11-30: byte-identical (masked reloc) but every
// referrer outside scPartitioner pointed at the wrong slot (tools/reloc_target_check.py ID-CONFLICT).
const float PI = 3.14159274f;

struct Matrix;
struct Quaternion;

// Header inline, PAL 0x0028abc0 (LR2.MAP: multidef in Lego Racer.cpp, dead copies in hud.cpp and Lego Wheel.cpp, always beside
// Vector::GetLengthSquared). PS2 cLegoRacer::ProcessNormalRacerCamera, cHUD::UpdateSpeedo and cLegoWheel::UpdatePhysics call
// GetLengthSquared and this one after it. sqrtf, not (float)sqrt: with the intrinsic five byte-identical callers of GetLength break.
inline float SquareRoot(float f) { return sqrtf(f); }

struct Vector {
    float x, y, z;

    // The default ctor is EMPTY, not zeroing: PS2 Vector::Vector() is 8 bytes, which on EE is the
    // bare return. Do not "helpfully" zero the fields.
    Vector() {}
    Vector(float X, float Y, float Z) : x(X), y(Y), z(Z) {}
    void Set(float X, float Y, float Z) { x = X; y = Y; z = Z; }   // [inferred]

    // PC 0x0043d200, PAL 0x00262240. Both return the vector they update.
    Vector &operator+=(const Vector &v)
    {
        x += v.x;
        y += v.y;
        z += v.z;
        return *this;
    }

    // -= and *= are header inlines exactly like +=. PC 0x0043d1d0 (*=), 0x0043d200 (+=), 0x0043d230 (-=) are
    // the COMDAT copies VC6 emitted for cRegisterReverbGateway::MakeGameObj 0x0043cf40, laid out right after
    // it in its first-call order (*= at 0x0043d080, += 0x0043d0a0, -= 0x0043d0c1; then the cLayerMask ctor
    // 0x0043d260 called at 0x0043d191). Every out-of-line caller is a LARGE function (0x43cf40 648 B,
    // ScShell 0x4d8460 890 B, CheckPoint 0x4bbb70 999 B, TerrainOclusion 0x4d5720 1212 B, Models 0x4a8140
    // 3324 B) while small ones inline them (CarAI 0x4594f0, CinematicCamera 0x45b5d0): VC6's per-function
    // inline budget runs out (0x43cf40 itself inlines *= early and calls it later). Operator spellings
    // [inferred] (PS2 inlines both; no MAP entry).
    Vector &operator-=(const Vector &v)
    {
        x -= v.x;
        y -= v.y;
        z -= v.z;
        return *this;
    }
    Vector &operator*=(float s)
    {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }

    // [inferred] Two functions need it: cWheelTrack::CalculateDirections 0x00479ca0 and TankTrackMaterialAnimator 0x0045ec40 take
    // the scale before x in the first product, and y and z before the scale. Four others are equal only with
    // `*= 1.0f / x` written out and keep it: 0x004ba9f0, 0x00476d40, 0x004a5850, 0x004d6e60.
    Vector &operator/=(float s) { return *this *= 1.0f / s; }

    // [inferred] Another vector scaled, written straight into this one: the damping steps of
    // cMobilePhysics::StandardPreparePhysics 0x004a6620 and cWalkerSkeleton::PreparePhysics 0x00452dd0.
    void SetScaled(const Vector &v, float s)
    {
        x = s * v.x;
        y = s * v.y;
        z = s * v.z;
    }
    // [inferred] The accumulating twin: the integration steps of cMobilePhysics::StandardUpdatePhysics 0x004a67b0.
    // The scale comes first: 0x004f888b pushes the vector, then the float, for the out-of-line copy 0x004f88c0.
    // It returns the vector it updates: 0x004f88c0 keeps `this` in eax, like the operators.
    Vector &AddScaled(float s, const Vector &v)
    {
        x += s * v.x;
        y += s * v.y;
        z += s * v.z;
        return *this;
    }

    // Header inline (name [inferred]). PC 0x00431ef0 is its one out-of-line COMDAT copy, laid out after
    // cHUD::UpdateCPArrow: big callers (cSpline::AddVerticesForCrossSection and ~20 other sites) call it
    // once VC6's inline budget is spent, small ones inline it -- the operator+= pattern. Owner OK
    // 2026-12-20; the row's golden is retired until UpdateCPArrow is written (tools/retire_golden.py).
    float Dot(const Vector &v) const
    {
        // x, y, z as in PS2. Each product is rounded to float on its own: retail finishes the products as separate values
        // (0x004d3590, 0x0044bf50, 0x00483110), which plain products in one expression do not give.
        // The order of the sum is that of the original's machine code (tools/mathtest): Visual C++ 6 starts with the last product.
        return (float)(z * v.z) + (float)(y * v.y) + (float)(x * v.x);
    }

    // [inferred, inlining evidence only] The dot product under SquaredLength. The three float locals make it larger than Dot
    // (inline_plan.py: 69 records against 60), and retail calls it at a share of 64 in cWorldSnow::RenderDirectly 0x0046e3a0.
    // Its out-of-line copy has the bytes of Dot, 0x00431ef0. The brackets round the sum leave no code, but SetEdgeAxis 0x0050d770
    // and scTriangle::Intersect 0x0050b4a0 are equal only with them (VC6's scheduling window, 0x0050d7f7).
    float DotProduct(const Vector &v) const
    {
        float dx = x * v.x;
        float dy = y * v.y;
        float dz = z * v.z;
        return dz + dy + dx;   // the order of the original's machine code, as in Dot
    }

    // [inferred, inlining evidence only] The squared length GetLength takes the root of; cWeaponOilslick::UpdateObject 0x00488bb0
    // uses it too. Without this level GetLength loses CreateLineOfSightOri 0x004a5850 and RenderDirectly 0x0046e3a0.
    float SquaredLength() const { return DotProduct(*this); }

    // The cross product of a and b, written into this vector, which may be one of them. Name [inferred]. PC 0x004d5be0 is the
    // out-of-line copy, laid out after its first caller cOcclusionDeterminer::IsPolygonBackFacing 0x004d5720. Each product is
    // rounded on its own, as in Dot; z is stored first, as in the PS2 expansions (cMaterialPoint::GetWorldVel).
    Vector &CrossProduct(const Vector &a, const Vector &b)
    {
        float cx = (float)(a.y * b.z) - (float)(a.z * b.y);
        float cy = (float)(a.z * b.x) - (float)(a.x * b.z);
        z = (float)(a.x * b.y) - (float)(a.y * b.x);
        x = cx;
        y = cy;
        return *this;
    }

    // Grow a bounding box, one component at a time. Names [inferred]. Header inlines: cRenderObject::Initialise 0x004a9880
    // expands Min and calls Max; the copies stand behind cCarBrickManager::InitialiseObject 0x0043eb90, which calls both.
    void Min(const Vector &v)                                // 0x0043f1c0
    {
        if (x > v.x)
            x = v.x;
        if (y > v.y)
            y = v.y;
        if (z > v.z)
            z = v.z;
    }
    void Max(const Vector &v)                                // 0x0043f200
    {
        if (x < v.x)
            x = v.x;
        if (y < v.y)
            y = v.y;
        if (z < v.z)
            z = v.z;
    }

    // DELIBERATELY NOT DECLARED — the copy ctor and copy-assign. LR2.MAP lists
    // Vector::Vector(const Vector&) and Vector::operator=(const Vector&), but a compiler emits its
    // IMPLICIT copy ctor / copy-assign as weak symbols too, so their presence does not prove they
    // were user-declared. Declaring them would change VC6's codegen at every copy site for no
    // evidence. Left implicit until something distinguishes the two cases.

    // In-place transform by a matrix. PC ADDRESS LOCATED 2026-07-31 from
    // cReactiveForceObject::GetWorldForceToProduceAccelerationInDirection (0x004cdc60), whose PS2 twin
    // renders this exact call as `__amu__6VectorFRC6Matrix` — i.e. Vector::operator*=(const Matrix&).
    // Returns the vector it updates: the PS2 twin returns its first argument, the PC body keeps `this` in eax.
    Vector &operator*=(const Matrix &m);
    // NOTE the sibling on Matrix: 0x004a5150 is `Invert__6MatrixFR6Matrix (func,global) found in
    // maths.cpp` -- Matrix::Invert(Matrix &out), declared on Matrix below. NAMED 2026-08-01.                                                    // 0x004a4e00

    // GetLength -- ADDED 2026-08-13 from PC 0x004403a0, which is the path this comment block prescribes
    // ("add each one as it is reconstructed, with its PC address"). Unlike the rest of the list below,
    // its signature is NOT invented: LR2.MAP line 5151 gives `GetLength__6VectorCFv (func,multidef)
    // found in Minifigs.cpp`, and the `C` before the `F` IS the const qualifier -- so `() const` is
    // attested, not chosen. The RETURN TYPE is still unattested (LR2.MAP demangles parameters only) but
    // is evidenced by the body at 0x004403a0: sqrt(x*x + y*y + z*z) left as the single value on the x87
    // stack, exactly as for Normalise above. `multidef` is why the PC emits a copy into Lego Car
    // Bricks.cpp as well as wherever else it is used.
    // HEADER INLINE (2026-12-20): `multidef` = defined in the class header. cHUD::CalcScreenPosOfObject
    // 0x00432c30 expands it in place (fsqrt tail, y/z popped with fstp st(2)/fstp st(0)); the out-of-line
    // COMDAT copy 0x004403a0 is what the non-inlined call sites reach. The result goes through a local: where the length is
    // kept, retail holds y and z on the x87 stack, reads x twice and pops both before it stores the root (0x00476af1..
    // 0x00476b0b, 0x00476c4f, 0x0047699d).
    float GetLength() const                                                              // 0x004403a0
    {
        // SquareRoot is a second call site beside the squared length; it halves the inline share of what is nested here, which is
        // why retail calls the dot product inside this in 0x0046cba0, 0x00449750 and 0x00477830 (inline_plan.py). The local for the
        // squared length is what 0x004767c0 and 0x004a5850 need.
        float length = SquaredLength();
        return SquareRoot(length);
    }

    // In-place transform by the TRANSPOSE of a matrix. ADDED 2026-11-27: the PS2 twin of
    // vzPhysics::InverseTransform (0x002d4d30) renders the call at PC 0x00502c16 as
    // TransposedMatMul__6VectorFRC6Matrix. Both implementations return the updated vector.
    Vector &TransposedMatMul(const Matrix &m);                                           // 0x004a4e50
    void LinearInterpolation(const Vector &from, const Vector &to, float t);            // 0x004a4ce0

    // PAL 0x0028abe0 returns the sum of the three squared components in the float return register. Written through Dot:
    // most of Dot's out-of-line callers pass one vector as both operands (0x0046e491, 0x0048bf6a, 0x004a5983...), and a
    // function that both calls and expands the length calls it first (0x00444a00, 0x00449750, 0x0044b3d0), as VC6 does
    // with an inline nested in another one. The out-of-line GetLength 0x004403a0 comes out the same.
    float GetLengthSquared() const
    {
        return Dot(*this);
    }

    // (Normalise was in this list until its return type was settled 2026-08-01; it IS declared below.
    //  Corrected 2026-08-13 -- the stale wording made a status.json row reject a target on the false
    //  ground that attempting it would mint an unresolved external.)
    // Normalise in place and RETURN THE LENGTH. The return type was left open here until 2026-08-01;
    // it is now evidenced by the body at 0x004a4c80 itself, which computes sqrt(x*x+y*y+z*z), returns it
    // unchanged when it is zero, and otherwise scales the components by its reciprocal and returns it --
    // i.e. the length is the value left on the x87 stack on every path. Callers that discard it (such as
    // cWeaponSlizer::PreparePhysics) simply pop it.
    float Normalise();                                                                   // 0x004a4c80

    // NOTE Normalise's PC address IS already known — 0x004a4c80, named in Lighting.h and corroborated
    // 2026-07-31 against the PS2 twin of cAISupervisor::AdvanceSection. STALE SENTENCE REMOVED
    // 2026-08-13: it said Normalise "stays undeclared because its RETURN TYPE is unsettled", but the
    // declaration sits directly above and the return type was settled the same day by the body at
    // 0x004a4c80 (cf. Quaternion::Normalise, proven float by a caller's bare `fstp st0`).
    void PlaneProjection(Vector &a, Vector &b, Vector &c, int axis);   // LR2.MAP, unused; return type, names [inferred]
};

// The vector part is a whole Vector: the (Vector, float) ctor below copies it as one object in every weapon
// descriptor's start-up code (0x00481760, 0x0048b540...), and copying x, y, z one by one lays the temporaries
// out differently. [inferred] a base, not a member, because the tree reads q.x / q.y / q.z directly.
struct cCompressedQuat;

struct Quaternion : Vector {
    float w;
    // No destructor: VC6 registers an atexit stub (a lone `ret`, 0x004a70b0) for every function-local static
    // that has a constructor, with or without a destructor. File-scope objects get one only for a real
    // destructor, and no retail start-up row has it.
    // Inline ctors. LR2.MAP attests __ct__10QuaternionFRC6Vectorf (multidef, Explosion Manager.cpp) -- the
    // axis-part + w constructor; a default ctor must then be declared for the plain `Quaternion q;` locals
    // (no __ct__10QuaternionFv in the MAP => empty inline, nothing emitted).
    Quaternion() {}
    Quaternion(const Vector &v, float W) : Vector(v), w(W) {}
    Quaternion(const Vector &v);   // LR2.MAP, unused
    // Convert a rotation matrix to a quaternion. PC address recovered 2026-07-31 from the twin of
    // cCamera::FlyCamera (__as__10QuaternionFRC6Matrix); the PS2 address 0x002e45d0 was already noted
    // in the comment block below.
    Quaternion &operator=(const Matrix &m);   // 0x004a55f0
    // Build an orientation from the line of sight between two points.
    void CreateLineOfSightOri(const Vector &look, const Vector &eye, const Vector &up, int axis); // 0x004a5850
    void CreateDirectionOri(const Vector &direction, Vector &up, int axis);              // 0x004a5910
    // PC address RESOLVED 2026-07-29: cCinematicEvent::MakePhysics calls it on the quaternion it has just
    // set to identity, and the PS2 twin renders that call as Normalise__10QuaternionFv. RETURNS FLOAT --
    // proven, not assumed: that caller discards the result with a bare `fstp st0`, which only appears if
    // the callee left a value on the x87 stack. (LR2.MAP demangles parameters only, so it cannot attest
    // this; the call site can.) [declared-only]
    float Normalise();                                                                   // 0x004a5310
    // PC ADDRESS FOUND 2026-08-07 as the callee of cCamera::LookFromObjectCentre 0x004baa90 (the call at
    // 0x004baae0 resolves here). Name AND parameters are attested -- LR2.MAP line 1516 mangles it
    // LinearInterpolatation__10QuaternionFRC10QuaternionRC10Quaternionf and line 17521 demangles it at
    // PS2 0x002E4810 -- so KEEP the OG's misspelling "Interpolatation". The call site corroborates the
    // shape: thiscall with three pushed args, the float arrived via `push ecx` + `fstp [esp]`. Return
    // type is void in the PC body.
    void LinearInterpolatation(const Quaternion &from, const Quaternion &to, float t);   // 0x004a5780
    // Both PC 0x004a5500 and PAL 0x002e44f0 return the updated quaternion.
    Quaternion &operator*=(const Quaternion &q);                                        // 0x004a5500
    // [inferred] Component-wise, the Vector pattern: cMobilePhysics::StandardUpdatePhysics 0x004a68e6 and 0x004a69e2.
    Quaternion &operator*=(float s)
    {
        Vector::operator*=(s);
        w *= s;
        return *this;
    }
    Quaternion &operator+=(const Quaternion &q)
    {
        Vector::operator+=(q);
        w += q.w;
        return *this;
    }
    // The rotation taking `from` onto `to` (LR2.MAP CreateReorientationQuat__10QuaternionFRC6VectorRC6Vector;
    // PS2 0x002e4cb0). [declared-only; return type unattested, void here]
    void CreateReorientationQuat(const Vector &from, const Vector &to);                // 0x004a5b90
    Quaternion &operator=(const cCompressedQuat &q);                                   // 0x004a5440 (PS2 0x002e4370)
};

// cCompressedQuat -- a Quaternion packed into one dword (10:10:10:2). PS2 maths.cpp attests
// __as__15cCompressedQuatFRC10Quaternion (0x002e4190) = PC 0x004a5380, which ends `mov eax,ecx; mov [ecx],edx;
// ret 4` -- one dword written, `this` returned. The ghost recorder (Lego Racer.cpp) stores one per sample.
// Field names [inferred]; no ctor (the ghost record array is plain data).
struct cCompressedQuat {
    // Bits 0-9 x, 10-19 y, 20-29 z, each times 511 and with a sign; 30-31 are 1 when w is negative. Not bit fields, whose
    // order differs between compilers.
    unsigned int m_bits;

    int GetX() const { return Part(0); }
    int GetY() const { return Part(10); }
    int GetZ() const { return Part(20); }
    bool IsWNegative() const { return m_bits >> 30 != 0; }
    cCompressedQuat &operator=(const Quaternion &q);   // 0x004a5380

private:
    int Part(int shift) const { return ((int)(m_bits >> shift & 0x3ff) ^ 0x200) - 0x200; }
};

// Row-major 3x3. The size is PROVEN, not assumed: operator=(const Quaternion&) at PC 0x004a4d30
// writes param_1[0]..param_1[8] CONTIGUOUSLY. A 3x4 (m[12]) would scatter its rotation part across
// indices 0,1,2, 4,5,6, 8,9,10 instead. An earlier reconstruction called this `Matrix34 { float m[12]; }`
// in Camera.cpp -- fabricated on both counts: `Matrix34` has ZERO methods in the PS2 oracle, and the
// real name `Matrix` has 12 attested methods, all in maths.cpp.
struct MatDiag {
    float m[3];
    // PS2 __ct__7MatDiagFfff (multidef; emitted in Lego Car.cpp, Lego Car Bricks.cpp, the weapon TUs ...):
    // stores the three diagonal terms in order. cRegisterLegoCar::MakeGameObj builds one into sInitLegoCar.
    MatDiag(float a, float b, float c) { m[0] = a; m[1] = b; m[2] = c; }
    // Empty default ctor (like Vector's): required by C++ because cMobilePhysics (+0x114 m_inertia) and
    // sInitMobilePhysics hold a MatDiag by value and have user ctors (PS2 0x00214320 / 0x002fdb90); CW emits no
    // symbol for an empty inline ctor, so the MAP's lone __ct__7MatDiagFfff is consistent. [necessity, 17.12.2026]
    MatDiag() {}
    // Scale in place [inferred name/signature]: PC 0x004a6070 scales m_inertia through one 	his (eax) with the
    // factor loaded once (fld [esi+0x124]; fld st0/fmul/fstp x3), as PS2 0x00214320 does; per-component *= reloads.
    // Never out of line (always inlined), so the MAP's silence is expected. 17.12.2026.
    MatDiag &operator*=(float s) { m[0] *= s; m[1] *= s; m[2] *= s; return *this; }
};

struct Matrix {
    float m[9];

    // EMPTY user ctor, like Vector(). Evidence: a function-local `static Matrix` is guarded on BOTH
    // platforms with nothing stored -- PS2 CrystalMaterialAnimator 0x003643d0 sets init_1424 for its
    // RotationMatrix, PC 0x0045e090 sets guard bit 1 and registers an atexit stub (lone `ret` 0x0045e2a0).
    // Neither compiler guards a static of a type without a constructor. No __ct__6MatrixFv in LR2.MAP:
    // an empty inline is never emitted out of line (same as Quaternion()). 17.12.2026.
    Matrix() {}

    // [inferred] One element by value, and one axis of a rotation: cWeaponCorkScrew::UseWeapon 0x00484750 and
    // cWeaponSlizer::Launch 0x0048bb00 copy the racer's axes out through the FPU.
    float Get(int row, int column) const { return m[row * 3 + column]; }
    void GetColumn(int column, Vector &v) const
    {
        v.x = Get(0, column);
        v.y = Get(1, column);
        v.z = Get(2, column);
    }

    // [inferred] The writing halves: cSkeleton::GetHeadPosAndOrient 0x004c2b60 puts three axes in through the FPU.
    void Set(int row, int column, float value) { m[row * 3 + column] = value; }
    void SetColumn(int column, const Vector &v)
    {
        Set(0, column, v.x);
        Set(1, column, v.y);
        Set(2, column, v.z);
    }

    // 0x004a4d30. The attested name is operator=(const Quaternion&) (PS2 0x002e39f0); an earlier
    // reconstruction invented `FromQuaternion` for it. Returns void, not Matrix& -- the OG sets no
    // return value.
    Matrix &operator=(const Quaternion &q);
    Matrix &GetMatMul(const Matrix &left, const Matrix &right); // 0x004a4ea0
    Matrix &GetMatMulTransposedFirst(const Matrix &left, const Matrix &right); // 0x004a4f00, PAL 0x002e3c30
    Matrix &TransposedDiagMatMul(const MatDiag &diag, const Matrix &rotation); // 0x004a52c0

    Matrix *Transpose(const Matrix &src);   // 0x004a5040 [PS2 0x002e3dc0]
    // Build a rotation matrix from Euler angles held in a Vector. Named by the PS2 twin of
    // cCamera::FlyCamera, which renders the call as RotAnglesToMatrix__6MatrixFRC6Vector.
    Matrix *RotAnglesToMatrix(const Vector &angles);   // 0x004a4f60
    // LR2.MAP `Invert__6MatrixFR6Matrix (maths.cpp)`; PS2 callers pass the destination as `this`
    // (cExplosionSmokingDebris::Initiate: Invert(local, physics+0x130)). Return type unattested.
    Matrix &Invert(Matrix &src);                       // 0x004a5150 (returns this: PC `mov eax,this`, PS2 returns param_1)
    // The square of the skew-symmetric matrix of `v`, negated. PS2 CreateSkewSymTransSquared__6MatrixFRC6Vector.
    Matrix &CreateSkewSymTransSquared(const Vector &v);   // 0x004a5080 (PS2 0x002e3e10)
    Matrix &CreateSkewSymmetric(const Vector &v);          // LR2.MAP, unused; return type [inferred]
    Matrix &operator+=(const Matrix &o);               // 0x004a5110 (PS2 __apl__6MatrixFRC6Matrix 0x002e3e80)
    float Determinant();                               // 0x004a5250 (PS2 Determinant__6MatrixFv 0x002e4010)
    // PS2 CreateReorientationMatrix__6MatrixFRC6VectorRC6Vector 0x002e4070.
    void CreateReorientationMatrix(const Vector &from, const Vector &to);   // 0x004a5290

    // Attested in maths.cpp, not yet reconstructed: operator=(const Quaternion&) (0x002e39f0),
    // GetMatMul (0x002e3bb0), GetMatMulTransposedFirst (0x002e3c30), RotAnglesToMatrix (0x002e3cb0),
    // CreateSkewSymTransSquared (0x002e3e10), operator+= (0x002e3e80), Invert (0x002e3ee0),
    // Determinant (0x002e4010), CreateReorientationMatrix (0x002e4070), TransposedDiagMatMul
    // (0x002e40b0).
};

// Turn `v` by `angle` radians around `axis`; `normalise` is set when the axis is not of unit length.
// PS2 RotVectorAroundAnAxis__FR6VectorRC6VectorfUi (maths.cpp, 0x002e4e40).
void RotVectorAroundAnAxis(Vector &v, const Vector &axis, float angle, unsigned int normalise);   // 0x004a5d20

// InitSineTable(float*, int) -- LR2.MAP InitSineTable__FPfi (maths.cpp, PS2 0x002e5020): one sine period
// into `count` floats.
void InitSineTable(float *table, int count);   // 0x004a5e10

// NAME ATTESTED: LR2.MAP maths.cpp .bss Lut (1024 B = 256 floats): the sine lookup table, filled lazily.
extern float Lut[256];   // 0x00578cc0
// NAME ATTESTED: LR2.MAP maths.cpp .sbss TableInited -- the one-shot guard of Lut (PS2 iGpffff9a58).
extern int TableInited;   // 0x005790c0

// The lazy table lookup every trig user inlines (no MAP symbol: a header inline; name [inferred]). PC sites:
// cWeaponShockwave ring (0x00483xxx) and cWaterFall::UpdateWaterSplashes 0x004cf898.
inline float SineLut(int i)
{
    if (TableInited == 0) {
        InitSineTable(Lut, 0x100);
        TableInited = 1;
    }
    return Lut[i];
}

int Power2Shift(int n);   // 0x004a5df0, Maths.cpp: the exponent of a power of two
int Power2(int n);   // 0x004a5dc0, Maths.cpp: the next power of two

#endif // LR2_MATHS_H
