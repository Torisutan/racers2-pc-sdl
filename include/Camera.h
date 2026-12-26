#ifndef LR2_CAMERA_H
#define LR2_CAMERA_H
#include "LayoutCheck.h"

#include "Object.h"   // cObject spine -- the real base methods (InitialiseObject 0x004a2f10 / ShutDownObject 0x004a2fe0)
#include "MobilePhysics.h"   // cMobilePhysics -- the ATTESTED secondary MI base @+0x58 (the `88` in @88@)
#include "CullingPlanes.h"
#include "ClassRegistration.h"   // cClassRegistration -- base of cRegisterCamera

// cCamera — the in-race camera object (Camera.cpp). PS2 oracle: Camera.cpp / cCamera (GetCameraMode,
// SpecialCameraControl, UpdateObject, ... + the accessors below). Method-only view (owner addresses
// fields by raw offset; ~cCamera is a hand-managed-vtable dtor floor). SPINE HEADER: was defined 2x —
// the owner method view (Camera.cpp) and a thin SetCameraActive view (GameControl.h). Unified here.
struct Vector;

// Screen/viewport value types. PROMOTED here 2026-07-29 from a local copy in Secondaries.cpp: both
// cCamera::InitialiseObject (0x004ba1c0) and cSecondaryManager::ResetCameraViewport (0x0042aac0) build the
// same full-screen rect from the same global, and cViewportSetter::SetViewport at 0x004ba810 sits inside
// Camera.cpp's own .obj range — so this header is the owner. Both rects are passed BY VALUE (16 bytes, four
// pushed dwords) on PC; the PS2 twins pass a pointer instead.
// ATTESTED TYPE NAME: LR2.MAP mangles this `5cRect` (SetDimensions__7cCameraF5cRect, Camera.cpp), so
// the oracle calls it cRect. `sViewRect` was a local coinage; it is kept as a TYPEDEF so the ~2
// existing uses keep compiling, but cRect is the name to use. 2026-08-01.
struct cRect {
    int x, y, w, h;
    cRect() {}
    cRect(int x_, int y_, int w_, int h_) : x(x_), y(y_), w(w_), h(h_) {}
};
typedef cRect sViewRect;   // legacy local name -- prefer cRect

// sInitCamera -- the cCamera spawn record, 0x68 B. TYPE NAME + FIELD TYPES ATTESTED: LR2.MAP
// __ct__7cCameraFP11sInitCamera (Camera.cpp) and the header-inline (multidef) ctor PS2 0x002b9ff0
// `sInitCamera(const sInitCObject&, cRect, Quaternion, Vector, unsigned int, int, int, unsigned char, int, float)`.
// Moved here 2026-12-17 from a TU-local copy in Secondaries.cpp (discovery docs/ai/discovery/Camera.md).
// Field NAMES are [inferred] (no oracle). +0x60 bitfields LSB-first (PS2 ctor masks F8/F7/EF/9F/80); all
// declared with 4-byte types so MSVC keeps the five in the one dword (a 1-byte type would open a new unit).
struct sInitCamera {
    sInitCObject object;   // +0x00 0x34 B -> cObject ctor
    cRect        rect;     // +0x34 -> cCamera +0x1b0 view rect
    Quaternion   quat;     // +0x44 -> +0x194, SetOrientation
    Vector       pos;      // +0x54 -> +0x188, SetPosition
    unsigned int b0_2 : 3; // +0x60 bits 0-2 (ctor param 5, unsigned int; unused by the cCamera ctor)
    int          b3   : 1; // bit 3 (param 6)
    int          b4   : 1; // bit 4 (param 7)
    unsigned int b5_6 : 2; // bits 5-6 (param 8 is `unsigned char`; 4-byte type here, see above)
    unsigned int b7   : 1; // bit 7 (param 9; read unsigned at 0x004ba05e) -> cCamera +0x314 projection mode
    float        f64;      // +0x64 (param 10) -> cCamera +0x31c alternate fov

    // The attested header-inline ctor (cGameManager::CreateCamera 0x00408a10 expands it).
    sInitCamera(const sInitCObject &init, cRect r, Quaternion q, Vector v, unsigned int p5, int p6, int p7,
                unsigned char p8, int p9, float p10)
        : object(init), rect(r), quat(q), pos(v), b0_2(p5 & 7), b3(p6 & 1 ? -1 : 0), b4(p7 & 1 ? -1 : 0), b5_6((unsigned int)p8 & 3), b7((unsigned int)p9 & 1), f64(p10) {}
};
// The 0x0065307c pointee. It is WIDER than a screen size: +0x18 is the dither-enable setting that
// Rendering.cpp passes to SetRenderState(0x1a == D3DRS_DITHERENABLE) on <=16-bit modes. The name is a
// narrow legacy reading kept because ~40 read sites already use it; LR2.MAP attests neither the struct
// nor the global. TODO attest -- this is very likely the display-mode/settings block.
struct sScreenSize {
    int w;              // +0x00
    int h;              // +0x04
    int depth;          // +0x08  colour depth (cMenuManager::SaveMenuData compares it with sScreenResStore::depth)
    int fullScreen;     // +0x0c  [inferred] CreateMainWindow (0x004b472c) passes it to the function that opens the window
    int m_unknown10;    // +0x10  cleared by cPS2Renderer::Initialise
    float aspect;       // +0x14  height / width, stored by cPS2Renderer::Initialise (0x004ac130)
    int ditherEnable;   // +0x18  -> SetRenderState(D3DRS_DITHERENABLE)
    // +0x1c..+0x34 are the other settings of the rendering options dialog 0x0049a820; names after its registry values.
    int antiAliasing;       // +0x1c  "AntiAliasing"
    int writeOnlyVBs;       // +0x20  "WriteOnlyVBs"
    int largeVertexStorage; // +0x24  "LargeVBs": 1 = sPCVertexStorage::Allocate takes at least 256 KB, else 64 KB
    int hardwareTransformAndLighting; // +0x28
    int nVidia;             // +0x2c  "NVidia"
    int vSync;              // +0x30  "VSync"
    int tripleBuffer;       // +0x34  "TripleBuffer"

    // Port: how many times wider than 4:3 the screen is, 1 for narrower ones.
    float Widening() const { return w * 3 > h * 4 ? (float)(w * 3) / (float)(h * 4) : 1.0f; }
};
extern sScreenSize *g_screenSize;                          // 0x0065307c (screen dimensions)
// Header inline, name [inferred]: expanded three times in PC 0x004ac130 (Rendering.cpp) with one load of the pointer, where
// PS2 repeats it too, and in DegradeVideoRAMScheme 0x004dc250 (PCTextures.cpp).
inline void SetScreenMode(sScreenSize *settings, int width, int height, int depth, int fullScreen)
{
    settings->w = width;
    settings->h = height;
    settings->depth = depth;
    settings->fullScreen = fullScreen;
    settings->aspect = (float)height / (float)settings->w;
}
// 0x004ba810 WAS declared here as `cViewportSetter::SetViewport(sViewRect)`. That class does not
// exist: "cViewportSetter" appears ZERO times in LR2.MAP, while the oracle attests
// `SetDimensions__7cCameraF5cRect ... found in Camera.cpp` (PS2 0x002086E0). It is a cCamera METHOD.
// The invented spelling was declared-only and never called, so nothing depended on it -- but it
// would have minted a mangled name matching nothing had it ever been used. Corrected 2026-08-01.

// **REAL MULTIPLE INHERITANCE 2026-08-06.** cCamera is `cCamera : cObject, cMobilePhysics` -- the same
// direct shape as cGeneralMobile and cTerrain2, all three identified by the shared dtor tail (a branchless
// `this ? this+0x58 : 0` guarded store of cFadableBase_vt58, i.e. an INLINED ~cMobilePhysics, then a CALL
// to ~cObject 0x004a2ed0). Deriving for real is what makes MSVC emit the adjustor thunk at 0x004bb1a0
// (`83 e9 58` SUB ECX,0x58 + `e9` JMP 0x004ba140), attested as @88@__dt__7cCameraFv and unwritable by hand.
struct cCamera : cObject, cMobilePhysics {
    cCamera(sInitCamera *init);                // 0x004b9e40 (PS2 0x00207a90; LR2.MAP L399)
    // 0x004bb120 (PS2 PointAtThereFromHere__7cCameraFRC6VectorRC6VectorRC6Vector) -- NAMED
    // 2026-08-01 from the cCarBuilderManager::UpdateCameras twin. Aim the camera: eye at `from`,
    // looking at `at`, with `up` as the roll reference.
    int  PointAtThereFromHere(const struct Vector &from, const struct Vector &at,
                              const struct Vector &up);
    void  InitialiseObject();                  // 0x004ba1c0  (cObject vtable slot 4)
    virtual void ShutDownObject();      // slot 7, 0x004ba270 (folded)
    void  Use();                               // 0x004ba280  make current + push transform to the renderer
    float GetZOrder(const Vector *v);          // 0x004ba370  painter's-order depth key
    void  SetFov(float fov) { m_fov = fov; }   // [inferred]
    void  SetCameraActive();                   // 0x004ba3b0
    // 0x004ba810 (PS2 SetDimensions__7cCameraF5cRect @0x002086E0) -- set the camera's screen
    // rectangle. The rect is passed BY VALUE on PC (16 bytes, built straight into the outgoing
    // arg area); the PS2 twin passes a pointer instead.
    void  SetDimensions(cRect r);
    int   FlyCamera();                         // 0x004bade0 (PS2 FlyCamera__7cCameraFv 0x208f30)
    // ??1 0x004ba160 + ??_G 0x004ba140 + adjustor{88} thunk 0x004bb1a0, all three from this declaration.
    virtual ~cCamera();
    // PHASE B 2026-08-06 -- slot 11 ONLY (slot 12 NOT overridden). Thunk 0x004bb190 found in .rdata at
    // 0x0053602c; minus 0x2c = 0x00536000 = cCamera's secondary vtable ⇒ slot 11. DECLARED-ONLY: the real
    // body 0x004ba930 is not reconstructed and the thunk's jmp is a masked reloc.
    virtual int UpdatePhysics();        // slot 11  -> @88@ thunk 0x004bb190 -> 0x004ba930
    // 0x004ba9f0 -- latch this frame's camera velocity from the position delta. NAME INFERRED BY
    // ELIMINATION (see the .cpp): LR2.MAP attests cCamera::StoreCamVel() in Camera.cpp and it is the only
    // cCamera function in this size class left unaccounted for; corroborated by the sibling
    // StoreSubFrameState 0x004ba870, which is what stores the "old" position this differences against.
    void  StoreCamVel();                       // 0x004ba9f0
    // 0x004ba870, 0xc0 bytes. NAME AND SIGNATURE BOTH ATTESTED (unlike StoreCamVel above, which is
    // inferred): LR2.MAP line 7484 gives StoreSubFrameState__7cCameraFRC6VectorRC10Quaternion in
    // Camera.cpp, and line 13677 demangles it as cCamera::StoreSubFrameState(const Vector&, const
    // Quaternion&) at PS2 0x00208760 / 0xB8. The PC terminator `c2 08 00` = two pushed args, which is
    // exactly two references -- so the signature is confirmed by the binary, not just the map.
    void  StoreSubFrameState(const Vector &pos, const Quaternion &quat);
    int   GetCameraMode() { return 3; }                     // 0x004ba110  (vtable +0x40)
    // cCamera's OWN virtuals, slots 20..26 of the primary vtable 0x00536050 (read 2026-12-11: 0x004ba100,
    // 0x004ba120, 0x004ba130, 0x00403910, 0x004ba130, 0x004bac60, 0x004bab40). Every name is PS2-attested
    // (Camera.cpp); declaration order = slot order.
    virtual int         GetObjectSize() { return 0x350; }               // slot 20 (+0x50) 0x004ba100
    virtual int         GetTargetCameraMode() { return m_target->GetCameraMode(); }         // slot 21 (+0x54) 0x004ba120
    virtual float       GetRequiredQuatInterpolant() { return 0.0f; }  // slot 22 (+0x58) 0x004ba130 (ICF-folded with slot 24)
    virtual Quaternion *GetRequiredQuat() { return 0; }             // slot 23 (+0x5c) PS2 0x00208b40 bare `return 0`; PC ICF stub 0x00403910
    virtual float       GetTargetInterpolant() { return 0.0f; }        // slot 24 (+0x60) 0x004ba130
    virtual void        GetBackAndAboveParams(float &back, float &above);   // slot 25 (+0x64) 0x004bac60
    virtual void        GetPoleParams(float &pole, float &height);          // slot 26 (+0x68) 0x004bab40
    // 0x004baa90, 0xa6 bytes. Camera-mode handler for CASE 0 of the switch in cCamera::UpdatePhysics
    // 0x004ba930. Name ATTESTED by elimination over the oracle's ARITIES: Camera.cpp has exactly four
    // methods taking cAtomPhysics* -- LookFromObjectCentre, CameraOnPole, CameraBackAbove (1 arg each)
    // and PointAtObjectFromHost (2 args). PointAtObjectFromHost is pinned as the only 2-arg handler
    // (0x004baf90); CameraOnPole and CameraBackAbove are each immediately preceded by their own params
    // getter (GetPoleParams 0x004bab40 -> 0x004bab60, GetBackAndAboveParams 0x004bac60 -> 0x004bac80);
    // this is what remains, corroborated by PS2 order (StoreSubFrameState -> StoreCamVel ->
    // LookFromObjectCentre mirrors the PC sequence exactly). PS2 0x002089F0.
    int   LookFromObjectCentre(struct cAtomPhysics *phys);
    // The other three per-mode handlers, same role, each ORACLE-ATTESTED with its exact signature
    // (LR2.MAP, Camera.cpp): CameraOnPole 00208B70 size 0x180, CameraBackAbove 00208D20 size 0x204,
    // PointAtObjectFromHost 00209210 size 0x22C (the only 2-arg handler). Bodies are not yet
    // reconstructed -- declared-only, so UpdatePhysics can call the attested identity instead of an
    // invented view.
    int   CameraOnPole(struct cAtomPhysics *phys);        // 0x004bab60
    int   CameraBackAbove(struct cAtomPhysics *phys);     // 0x004bac80
    int   PointAtObjectFromHost(struct cAtomPhysics *a, struct cAtomPhysics *b);  // 0x004baf90

    // ===== OWN DATA (02.12.2026) ===== cObject (0x58) + cMobilePhysics (0x128) end at 0x180, so this is
    // the first own member. +0x180 = the camera's target object: GetTargetCameraMode 0x004ba120 tail-jumps
    // its slot 16; cLegoNormalRacer::SetModeOnFoot/SetModeDriving store the minifig / car here.
    cObject *m_target;                         // +0x180
    // +0x184 -- the second object of mode 4: UpdatePhysics hands its physics (+0x54) to PointAtObjectFromHost
    // as the FIRST argument, the target's as the second. [name inferred]
    cObject *m_host;                           // +0x184
    Vector     m_eyePos;                       // +0x188  StoreSubFrameState writes it; Use pushes it to the renderer
    Quaternion m_eyeQuat;                      // +0x194  StoreSubFrameState writes it; Use builds the view matrix from it
    float    m_fov;                            // +0x1a4  field of view: Use reads it; cCinematicOperator writes it
    float    m_viewDist;                       // +0x1a8  Use: SetProjection arg (c) [name inferred]
    float    _unk1ac;                          // +0x1ac  Use: SetProjection arg
    cRect    m_viewRect;                       // +0x1b0  screen rect (SetDimensions; InitialiseObject defaults it to full screen)
    int      m_active;                         // +0x1c0  SetCameraActive raises; ReturnCamera3D etc. clear
    unsigned int m_viewport;                  // +0x1c4  renderer viewport index (CreateViewport result; SetViewport/DeleteViewport take it)
    int      m_viewer;                         // +0x1c8  whose view it is, -1 for the cameras of the menus [inferred]
    int      m_affectsWorld;                   // +0x1cc  Use retargets the occlusion determiner when set
    float    m_proj1d0;                        // +0x1d0  SetProjectionMatrix float args 2/3 (PS2 signature: 5 floats + int)
    float    m_proj1d4;                        // +0x1d4
    // +0x1d8: a second cCullingPlanes (0x98 B, ends exactly at +0x270): the planes in CAMERA space. PS2/PC
    // cOcclusionDeterminer::CreateViewingFrustumInformation(cCamera&) reads its normals @+0x1d8 and points @+0x220,
    // rotates both into the occluder's frame and offsets the points by the eye. Name [inferred].
    cCullingPlanes m_cameraPlanes;             // +0x1d8
    cCullingPlanes m_cullingPlanes;            // +0x270, PAL/PC cModel::RenderShadowVolume
    // [inferred] name; inlined in cWaterCourse::RenderDirectly 0x00501270, where the radius is copied for it.
    int IsSphereInside(const Vector *centre, float radius)
    {
        return m_cullingPlanes.IsSphereInside(centre, radius);
    }
    Vector   m_forward;                        // +0x308  view forward axis = rotation-matrix column 2 (StoreSubFrameState; GetZOrder)
    int      m_projMode;                       // +0x314  Use: SetProjection mode; nonzero picks m_fov, 1 = 90-degree distance scale
    int      _unk318;                          // +0x318
    float    m_altFov;                         // +0x31c  Use: the fov when m_projMode == 0
    float    m_flySpeed;                       // +0x320  FlyCamera: ramps +0.002/frame while a move button is held, 0 otherwise [name inferred]
    Vector   m_flyAngles;                      // +0x324  FlyCamera: rotation angles fed to RotAnglesToMatrix (x += axis 1, y -= axis 0) [name inferred]
    Vector   m_eyeOffset;                      // +0x330  StoreSubFrameState adds it to the eye position
    Vector   m_hostOffset;                     // +0x33c  PointAtObjectFromHost: the eye in the host's axes [inferred]
    int      m_velSuppress;                    // +0x348  frames StoreCamVel skips (a cinematic cut sets 2)
    int      _unk34c;                          // +0x34c
    // [names inferred from use; offsets from Camera.cpp / Secondaries.cpp / CinematicOperator.cpp bodies]
};
LR2_CHECK((unsigned)&((cCamera *)0)->m_target == 0x180);
LR2_CHECK((unsigned)&((cCamera *)0)->m_fov == 0x1a4);
LR2_CHECK((unsigned)&((cCamera *)0)->m_eyeQuat == 0x194);
LR2_CHECK((unsigned)&((cCamera *)0)->m_viewRect == 0x1b0);
LR2_CHECK((unsigned)&((cCamera *)0)->m_viewport == 0x1c4);
LR2_CHECK((unsigned)&((cCamera *)0)->m_forward == 0x308);
LR2_CHECK((unsigned)&((cCamera *)0)->m_velSuppress == 0x348);
LR2_CHECK(sizeof(cCamera) == 0x350);   // GetObjectSize 0x004ba100 = 0x350
LR2_CHECK(sizeof(sInitCamera) == 0x68);

// cRegisterCamera -- the object-registry factory for cCamera (PS2 cRegisterCamera, Camera.cpp; vtable PC
// 0x00535ff0 = PS2 0x0039ab40, sib #4126). File-scope instance RegisterCamera 0x00679e98 (PS2 .bss
// 0x003bf3e0, sib #39883), built by the initializer 0x004b9a50. Same pattern as cRegisterAISupervisor.
struct cRegisterCamera : cClassRegistration {
    cRegisterCamera();                                // 0x004b9a50  the file-scope initializer
    void *MakeGameObj(int version, void *initData);   // 0x004b9a70  (PS2 0x00209730)
    int   ConvertInitDataToNewFormat(void *data, unsigned int &size, int version,
                                     unsigned int avail);   // 0x004b9ae0 (PS2 0x00209810)
};

extern cCamera *gCurrentCamera;   // 0x00679ef0 (set by cCamera::Use 0x004ba280)

#endif // LR2_CAMERA_H
