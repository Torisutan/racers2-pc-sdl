#ifndef LR2_SPLINE_H
#define LR2_SPLINE_H
#include "LayoutCheck.h"

// Spline.h - cSpline, the engine path object (PS2 oracle: Splines.cpp, LR2.MAP). SHARED since 03.12.2026:
// it used to be a TU-local, base-less view inside src/splines/Splines.cpp while every consumer
// (SplineSkeleton, CinematicSpline) reached its cached length through `(char *)spline + 0x68`.
//
// BASE: cObject. cSpline is a registry-spawned game object -- cRegisterSpline (vtable 0x005369d8, name
// literal "cSpline") is its factory and cSplineSkeleton::InitialiseObject resolves it BY NAME through
// cObject::GetcObject -- and LR2.MAP sizes __vt__7cSpline at 0x58 bytes = the 8-byte CodeWarrior header +
// cObject's 20 slots. Its own members therefore start at +0x58 = sizeof(cObject); PS2 agrees on every own
// offset (+0x58/+0x5c/+0x60/+0x68, measured on ReCalculateSplineLength 0x004d1a70 / PS2 0x0021B180).
// Member names are inferred. Both factories allocate 0x17c bytes (PC 0x004d0b90, PAL 0x0021c820).

#include "Object.h"   // cObject spine (0x58)
#include "Maths.h"    // Vector
#include "SplinePoint.h"   // cSplSection and the default point

// CreateBasisMatrix and CreateFirstDerivative use four rows of polynomial coefficients.
// The PAL initializer constructs gMySpline, a 0x88-byte object in LR2.MAP. Field names are inferred.
struct cCubicSpline {
    cCubicSpline(int type, float tension);        // 0x004d15e0 (PAL 0x0021ad20)
    void CreateBasisMatrix();                     // 0x004d1610 (PAL 0x0021ad50)
    void CreateFirstDerivative();                 // 0x004d17d0 (PAL 0x0021af30)

    float m_basis[4][4];                          // +0x00
    float m_firstDerivative[4][4];                // +0x40
    int   m_type;                                 // +0x80  selects the spline basis
    float m_tension;                              // +0x84  scale for the variable-tension basis
};
LR2_CHECK(sizeof(cCubicSpline) == 0x88);

// The spawn record: cSpline's ctor 0x004d0c80 reads these and copies the sections out. Names [inferred].
struct sInitSpline : sInitCObject {
    int         closed;        // +0x34  -> cSpline::m_closed
    int         numSections;   // +0x38  -> cSpline::m_numSections
    int         unk3c;         // +0x3c  not read by the ctor (TODO)
    float       tension;       // +0x40  -> cSpline::m_tension
    cSplSection sections[1];   // +0x44  numSections entries
};

struct cSpline : cObject {
    cSpline(sInitSpline *init);                   // 0x004d0c80 (PS2 0x00219f90)
    virtual ~cSpline();                           // 0x004d0ee0, deleting 0x004d0e70 (PS2 0x0021a3a0)
    void  InitialiseObject();                     // 0x004d0e90 (PS2 0x0021a2e0) -- overrides cObject slot 4
    virtual void ShutDownObject();      // slot 7, 0x004ba270 (folded)
    float CalculateSplineLength();                // 0x004d1a20 (PS2 0x0021b0f0)
    float ReCalculateSplineLength();              // 0x004d1a70 (PS2 0x0021B180)
    float CalculateCurveLength(int section, float end, float start, int cacheLength); // 0x004d1aa0 (PS2 0x0021b1d0)
    void  MakeModel(struct cModel *pModel);        // 0x004d2670 (PS2 0x0021BFB0; PAV -> class-tagged cModel)
    void  MakeSectionVertices(int &idx, int seg) const;   // 0x004d1980 (LR2.MAP 13976)
    void  GetPoint(Vector &out, int section, float t) const;       // 0x004d0f60 (PS2 0x0021a480)
    void  GetDirection(Vector &out, int section, float t) const;   // 0x004d11c0 (PS2 0x0021a7a0)
    float GetPointAtDistance(Vector &out, float distance, int &section);  // 0x004d1d90 (PS2 0x0021b4c0) [declared-only]
    void  GetNormal(Vector &out, int section, float t) const;      // 0x004d1390 (PS2 0x0021aa10) [declared-only]
    void  AddVerticesForCrossSection(int &idx, const Vector &pos, const Vector &dir, const Vector &up) const; // 0x004d1fc0 (PS2 0x0021b770)
    void  MakeInitialVertices(int &idx) const;    // 0x004d1f70 (LR2.MAP, unused)
    static void UpdateNormal(Vector &direction, Vector *normal);   // 0x004d1800 (LR2.MAP, unused) makes `normal` square
    // Header inline (no PS2 symbol, so name [inferred]): cCinematicSpline::GetPoint 0x0045db10 reads
    // m_length through it -- the OG loads m_length first, after the arg pushes, which no direct
    // member read in any matched golden does.
    float GetLength() const { return m_length; }
    static short MaterialIndex;                   // 0x0067b798 (LR2.MAP 23190, .sbss size 2)
    static short BitMapNum;                       // 0x0067b7c4 (LR2.MAP 23191, .sbss size 2)

    cSplSection *m_sections;      // +0x58  section array (stride 0x20)
    int          m_closed;        // +0x5c  nonzero = closed loop (the last section joins the first);
                                  //        zero drops the last section from the length sum
    int          m_numSections;   // +0x60  section count
    float        m_tension;       // +0x64  handed to the cCubicSpline ctor (0x004d0c80)
    float        m_length;        // +0x68  cached total arc length (ReCalculateSplineLength publishes it;
                                  //        cSplineSkeleton / cCinematicSpline read it)
    int          m_cachedSection; // +0x6c  the section the cache below belongs to, -1 = none [inferred name]
    int          m_cachedSteps;   // +0x70  the last step in the cache, -1 = none [inferred name]
    // CalculateCurveLength 0x004d1aa0 walks a section in steps of 1/16 and keeps every point and distance. [inferred names]
    Vector       m_cachedPoints[16];   // +0x74
    float        m_cachedLengths[16];  // +0x134
    cCubicSpline *m_cubic;        // +0x174 the basis the ctor allocates [inferred name]
    struct cModel *m_model;        // +0x178 the preview model MakeModel fills [inferred name]
};
LR2_CHECK(offsetof(cSpline, m_sections) == 0x58);
LR2_CHECK(sizeof(cSpline) == 0x17c);
LR2_CHECK(offsetof(cSpline, m_length) == 0x68);

#endif // LR2_SPLINE_H
