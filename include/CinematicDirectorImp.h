#ifndef LR2_CINEMATICDIRECTORIMP_H
#define LR2_CINEMATICDIRECTORIMP_H
#include "LayoutCheck.h"

// cCinematicDirectorImp -- the 0xc20 implementation block cCinematicDirector owns at +0x58 (PS2 class name
// attested: SelectShot__21cCinematicDirectorImpFi / SelectObjectBoundShot__21cCinematicDirectorImpFi).
// Layout 03.12.2026 from the PC bodies in src/cinematicdirector/CinematicDirector.cpp:
//   * +0x004 stride-0x100 records whose +0 is the viewport state, +4 the camera (cCamera, m_fov @+0x1a4),
//     +0xc the stored fov, +0x1c the 23-dword shot, +0x8c/+0x90 the replay speed / cut flag, and whose
//     methods are cCinematicOperator::InitializeShot 0x45ca30 / UpdateShot 0x45cab0 called on (record+0)
//     == exactly cCinematicOperator (size 0x100, include/CinematicOperator.h). ~cDirector destroys 4 of them
//     backward from +0x404 via the empty stub 0x00479030 -> the count @+0x404 bounds a 4-element array.
//   * +0x408 camera array (max 0x40, count @+0x508) -- RegisterCamera.
//   * +0x610 16 sCinematicShot records (stride 0x5c) and +0xbd0 16 pointers to them -- InitialiseObject.
//   * +0xc14 "shot advanced" flag, +0xc18/+0xc1c default-zoom table row/column -- UpdateObject/SetShotParameters.
// Names [inferred] unless marked attested.
#include "CinematicDirector.h"
#include "CinematicGameInterface.h"   // cCinematicGameInterface(LR2) @+0
#include "CinematicOperator.h"   // cCinematicOperator (0x100) + sCinematicShot (0x5c) + cCinematicCamera

extern int g_cinematicZoomTable[];   // 0x00543610 (default per-shot zoom, indexed [m_zoomRow*3 + m_zoomCol])

struct cCinematicDirectorImp {
    // +0x000: the game interface (PS2 InitialiseObject: new(8) + __ct__26cCinematicGameInterfaceLR2Fv; InitOperators
    // calls its GetNumViewports / GetViewportCamera). Was the stand-in view cDirShotPool. [inferred member name]
    cCinematicGameInterface *m_gameInterface;
    cCinematicOperator  m_viewports[4];    // +0x004 (stride 0x100)
    int                 m_numViewports;    // +0x404
    cCinematicCamera   *m_cameras[0x40];   // +0x408
    int                 m_numCameras;      // +0x508
    int                 _unk50c[0x41];     // +0x50c (not read by this TU)
    sCinematicShot      m_shots[16];       // +0x610 (stride 0x5c)
    sCinematicShot     *m_shotPtrs[16];    // +0xbd0
    int                 m_numShots;        // +0xc10  BuildShotList's count for the viewport being cut (SelectShot) [name inferred]
    int                 m_shotAdvanced;    // +0xc14
    int                 m_zoomRow;         // +0xc18
    int                 m_zoomCol;         // +0xc1c

    void InitOperators();                           // 0x0045bb90 (PS2 InitOperators__21cCinematicDirectorImpFv 0x279030)
    void SetShotParameters(sCinematicShot *shot);   // 0x0045c160
    void SelectObjectBoundShot(int viewport);       // 0x0045c100 (PS2 0x279aa0)
    // 0x0045c010. NAME ORACLE-ATTESTED 2026-08-13: the PS2 twin of cCinematicDirector::UpdateObject calls it
    // as SelectShot__21cCinematicDirectorImpFi. Declared-only; the call site is a masked reloc.
    void SelectShot(int viewport);                  // 0x0045c010
    cCinematicCamera *FindCameraForShot(sCinematicShot *shot);   // 0x0045bdd0 (PS2 0x279590)
    // The next two are inlined into SelectShot on PS2 and carry no name there; PC keeps them out of line.
    void SortShotList();                                         // 0x0045bfb0 m_shotPtrs by _unk04, highest first
    int  VerifyProposedShot(int viewport, sCinematicShot *shot);     // 0x0045bda0
    int  RangeForDistanceSquared(float distSq);     // 0x0045c1d0 (PS2 0x279ce0) 0 near / 1 mid / 2 far
};

LR2_CHECK((unsigned)&((cCinematicDirectorImp *)0)->m_viewports == 0x4);
LR2_CHECK((unsigned)&((cCinematicDirectorImp *)0)->m_numViewports == 0x404);
LR2_CHECK((unsigned)&((cCinematicDirectorImp *)0)->m_numCameras == 0x508);
LR2_CHECK((unsigned)&((cCinematicDirectorImp *)0)->m_shots == 0x610);
LR2_CHECK((unsigned)&((cCinematicDirectorImp *)0)->m_shotPtrs == 0xbd0);
LR2_CHECK((unsigned)&((cCinematicDirectorImp *)0)->m_zoomRow == 0xc18);
LR2_CHECK(sizeof(cCinematicDirectorImp) == 0xc20);

#endif // LR2_CINEMATICDIRECTORIMP_H
