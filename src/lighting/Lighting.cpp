// Lighting.cpp -- the cRegisterLight* class-registration family plus cModelAndSpotLight::ShutDownObject.
//
// ORACLE COMPILAND: `Lighting.cpp` (LR2.MAP 8063-8100). THIS IS NOT src/lighting/PS2Lighting.cpp --
// `PS2 Lighting.cpp` (MAP 2795-2799, 4966-4968, 5807-5813, 6253-6258, 7614-7615) is a DIFFERENT
// compiland holding the cLight family. The two are separate .objs, so the plain-`Lighting.cpp` family
// gets its own src file here rather than being appended to PS2Lighting.cpp (one OG .obj = one src file).
//
// SEVEN bodies, 186 bytes: five static-registration ctors (the 0x1a idiom), 
// cRegisterLightDir::ConvertInitDataToNewFormat and cModelAndSpotLight::ShutDownObject. The compiland's
// larger bodies -- the five MakeGameObj factories, cModelAndSpotLight::InitialiseObject / SetDirection /
// ~cModelAndSpotLight, cRegisterAmbientLight::ConvertInitDataToNewFormat and the two PC-only float
// file-scope initializers -- are OUT OF BAND for this batch and are NOT here; the registration ctors
// reach their vtables through an `extern int <cls>_vt`, so the unwritten MakeGameObj does not block link.
//
// Build variant: backend base, flags `/nologo /c /O2 /Gd /Gy- /GF- /Zl` (read off the sibling rows in
// this directory, not guessed).

#include "ClassRegistration.h"   // cClassRegistration + m_vt; base ctor PC 0x004bd200
#include "Lighting.h"            // cSpotLight
#include "Object.h"              // cObject::ShutDownObject  (PC 0x004a2fe0)
#include "FileName.h"            // sFileName
#include "RenderObject.h"        // cRenderObject::ShutDown  (PC 0x004a9b40)
#include "MathsConstants.h"

// TU-LOCAL VIEWS -- none of these six types is declared in include/ or in any other src/ file (measured:
// a grep of src/ + include/ for cModelAndSpotLight and for the five cRegisterLight* names returns
// nothing but the MakeGameObj mis-attribution comments in Lighting.h / Laser.h). They therefore stay
// local to this compiland instead of becoming shared-spine types nobody else consumes.
//
// cClassRegistration::cClassRegistration(char *) copies the name into m_name and sorted-inserts `this`
// into the cClassRegister table; each derived ctor then overwrites the base vtable with its own, which
// is why the ctor body ends in one `mov [<object>],<derived vtable>`.
struct cRegisterLightDir : cClassRegistration {
    cRegisterLightDir();                                                        // 0x004ff9a0
    int ConvertInitDataToNewFormat(void *, unsigned int &, int, unsigned int);  // 0x004ffa90
    void *MakeGameObj(int version, void *initData);
};
struct cRegisterLightPoint : cClassRegistration {
    cRegisterLightPoint();                                                      // 0x004ffad0
    void *MakeGameObj(int version, void *initData);
};
struct cRegisterLightSpot : cClassRegistration {
    cRegisterLightSpot();                                                       // 0x004ffbf0
    void *MakeGameObj(int version, void *initData);
};
struct cRegisterModelAndSpotLight : cClassRegistration {
    cRegisterModelAndSpotLight();                                               // 0x004ffdc0
    void *MakeGameObj(int version, void *initData);
};
struct cRegisterAmbientLight : cClassRegistration {
    cRegisterAmbientLight();                                                    // 0x00500130
    void *MakeGameObj(int version, void *initData);                             // 0x00500150
    int ConvertInitDataToNewFormat(void *, unsigned int &, int, unsigned int);  // 0x005001a0
};

// cModelAndSpotLight is the REGISTERED class (MAP 8088-8092: __vt__18cModelAndSpotLight,
// ShutDownObject / InitialiseObject / SetDirection / __dt__). Only the one field this TU touches is
// modelled, at the offset the retail bytes show; the class derives from cObject, which is what makes
// the base teardown a direct call.
// REBASED 15.12.2026 (was a base-less view whose body cast `this` to cObject by hand): PS2
// cModelAndSpotLight::__vt 0x0039fbb0 (2 header + 21 slots) pairs with PC 0x005373c8 slot-for-slot
// (tools/vtable_pair.py): own overrides at 0 (~, 0x005000e0), 4, 7 and 20 (SetDirection); every other slot
// is cObject's. The +0x48 the body reads is therefore cObject::m_renderObject.
// 15.12.2026: the base is cSpotLight. The inlined ctor (MakeGameObj 0x004ffde0) fills the whole cSpotLight
// layout and stores its vtable 0x00537364 before this class's own 0x005373c8; InitialiseObject calls
// cSpotLight::SetLightInfo on `this`. Own member names [inferred]; the size is the factory's push 0xe4.
struct sInitModelAndSpotLight : sInitSpotLight {
    sFileName modelFile;                            // +0x98
};

struct cModelAndSpotLight : cSpotLight {
    cModelAndSpotLight(sInitModelAndSpotLight *init);
    virtual ~cModelAndSpotLight() { DeleteRenderObject(); }   // slot  0  0x005000e0 (PS2 0x003347d0)
    virtual void InitialiseObject();                // slot  4  0x004fffc0 (PS2 0x003348c0)
    virtual void ShutDownObject();                  // slot  7  0x005000c0
    virtual void SetDirection(Vector &dir);         // slot 20  0x004fff70 (PS2 0x00334860)

    Quaternion m_modelQuat;   // +0xc8  turns the model along the beam
    Vector     m_up;          // +0xd8  up vector for m_modelQuat
};
LR2_CHECK(sizeof(cModelAndSpotLight) == 0xe4);

// ---------------------------------------------------------------------------------------------------
// The five registration ctors. 0x1a each, identical shape, absolute-addressing encoding:
//   `68 <imm32>` push <class-name string>          (5B)
//   `b9 <imm32>` mov  ecx,<file-scope object>      (5B)   -- `this` is MATERIALISED, not received:
//                                                            these bodies are compiler-emitted from a
//                                                            file-scope object declaration
//   `e8 <rel32>` call  0x004bd200                  (5B)   -- cClassRegistration::cClassRegistration
//   `c7 05 <abs32> <imm32>` mov [object],<vt>      (10B)
//   `c3` ret                                       (1B)   ... 5+5+5+10+1 == 0x1a, then SIX 0x90 pad.
//
// NO PS2 __ct__ SYMBOL EXISTS FOR ANY OF THE FIVE (measured: LR2.MAP has no __ct__17cRegisterLightDir /
// __ct__19cRegisterLightPoint / __ct__18cRegisterLightSpot / __ct__26cRegisterModelAndSpotLight /
// __ct__21cRegisterAmbientLight line -- EWCC inlined them). That is a recorded NEGATIVE, not a gap: the
// class identity rests on the MAP __vt__ + MakeGameObj lines for the same class, the measured vtable
// slot[1] = that class MakeGameObj, and the registered name string read out of retail .rdata.
//
// THE PUSHED STRING IS NOT THE WRAPPER NAME. It names the REGISTERED class ("cDirectionalLight"), while
// the wrapper class is cRegisterLightDir -- the pair is attested per class in MAP, so the name below is
// never inferred from the string it pushes.


inline cRegisterLightDir::cRegisterLightDir()
    : cClassRegistration((char *)"cDirectionalLight")   // 0x0054b9ec, read from retail .rdata
{
}

cRegisterLightDir RegisterLightDir;   // 0x006f9b60  (MAP 8066 RegisterLightDir; .bss, zero at load)
cClassRegistration *pRegisterLightDir = &RegisterLightDir;   // 0x0054b9d8

// PC 0x004ff9c0, PAL 0x00334d10.
void *cRegisterLightDir::MakeGameObj(int, void *initData)
{
    return new cDirectionalLight((sInitDirectionalLight *)initData);
}

// cRegisterLightDir::ConvertInitDataToNewFormat(void *,unsigned int&,int,unsigned int)
// (OG 0x004ffa90, 0x27 bytes; PS2 0x00334E80, PS2 size 0x34; MAP 8069 / 18560.) __thiscall with `this`
// UNUSED (ecx is never read), four stack args, `ret 0x10`. If the int argument is 0 AND the referenced
// unsigned int is 0x80, rewrite it to 0x70 and report 1; otherwise 0. MULTI-RETURN is benign here: both
// false paths fall into one shared `xor eax,eax / ret 0x10` tail, which is what retail shows.
//
// OPERAND ORDER IS LOAD-BEARING: retail tests the int argument ([ESP+0xc]) BEFORE dereferencing the
// reference ([ESP+8]). Reversing the two && operands makes 0x004ffa96 the first divergence.
// PC arg numbering sits one lower than the PS2 param index because PC passes `this` in ecx; the PS2 twin
// decompiles to the same condition, so PC numbering wins and the semantics are identical.
int cRegisterLightDir::ConvertInitDataToNewFormat(void *, unsigned int &rInitFlags, int nVersion,
                                                  unsigned int)
{
    if (nVersion == 0 && rInitFlags == 0x80) {
        rInitFlags = 0x70;
        return 1;
    }
    return 0;
}


inline cRegisterLightPoint::cRegisterLightPoint()
    : cClassRegistration((char *)"cPointLight")   // 0x0054ba00
{
}

cRegisterLightPoint RegisterLightPoint;   // 0x006f9b00
cClassRegistration *pRegisterLightPoint = &RegisterLightPoint;   // 0x0054b9dc

// PC 0x004ffaf0, PAL 0x00334bd0.
void *cRegisterLightPoint::MakeGameObj(int, void *initData)
{
    return new cPointLight((sInitPointLight *)initData);
}


inline cRegisterLightSpot::cRegisterLightSpot()
    : cClassRegistration((char *)"cSpotLight")    // 0x0054ba0c
{
}

cRegisterLightSpot RegisterLightSpot;     // 0x006f9b80
cClassRegistration *pRegisterLightSpot = &RegisterLightSpot;   // 0x0054b9e0

// PC 0x004ffc10, PAL 0x003349e0.
void *cRegisterLightSpot::MakeGameObj(int, void *initData)
{
    return new cSpotLight((sInitSpotLight *)initData);
}


inline cRegisterModelAndSpotLight::cRegisterModelAndSpotLight()
    : cClassRegistration((char *)"cModelAndSpotLight")   // 0x0054ba18
{
}

cRegisterModelAndSpotLight RegisterModelAndSpotLight;   // 0x006f9b40
cClassRegistration *pRegisterModelAndSpotLight = &RegisterModelAndSpotLight;   // 0x0054b9e4

inline cModelAndSpotLight::cModelAndSpotLight(sInitModelAndSpotLight *init)
    : cSpotLight(init), m_modelQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f)
{
    CreateRenderObject(init->modelFile, &m_position, &m_modelQuat, 0);
}

// PC 0x004ffde0, PAL 0x00334590.
void *cRegisterModelAndSpotLight::MakeGameObj(int, void *initData)
{
    return new cModelAndSpotLight((sInitModelAndSpotLight *)initData);
}

// cModelAndSpotLight::SetDirection(Vector &)  (PC 0x004fff70, PAL 0x00334860) -- aim the light and turn its
// model the same way.
void cModelAndSpotLight::SetDirection(Vector &dir)
{
    m_direction = dir;
    m_modelQuat.CreateDirectionOri(m_direction, m_up, 0);
    m_renderObject->SetOrientation(m_modelQuat);
}

// PC 0x004fffc0, PAL 0x003348c0. The up vector must not line up with the beam.
void cModelAndSpotLight::InitialiseObject()
{
    if (m_direction.x <= 0.5f)
        m_up = Vector(1.0f, 0.0f, 0.0f);
    else
        m_up = Vector(0.0f, 1.0f, 0.0f);
    m_modelQuat.CreateDirectionOri(m_direction, m_up, 0);
    m_renderObject->SetPosition(m_position);
    m_renderObject->SetOrientation(m_modelQuat);
    m_renderObject->Initialise();
    cSpotLight::InitialiseObject();
}

// cModelAndSpotLight::ShutDownObject()  (OG 0x005000c0, 0x12 bytes; PS2 0x003349B0, PS2 size 0x2C;
// MAP 8089 / 18556; retail vtable slot 7.) Run the cObject base teardown, then shut the owned render
// object down. `this` is spilled to ESI because the base teardown clobbers ECX:
//   56 56 / 8b f1 / e8 <cObject::ShutDownObject> / 8b 4e 48 / e8 <cRenderObject::ShutDown> / 5e / c3
//
// +0x48 IS MEASURED FROM THE RETAIL BYTES AND IS [INFERRED] AS A LAYOUT FACT: it comes from the
// `8b 4e 48` at 0x005000cb of THIS one body only. The PS2 twin reads `*(int *)(this + 0x44)`; that is a
// PS2 ABI offset and has deliberately NOT been converted into a PC offset -- where the two disagree the
// retail PC bytes win. No second reconstructed body cross-checks the field.
void cModelAndSpotLight::ShutDownObject()
{
    cObject::ShutDownObject();
    m_renderObject->ShutDown();
}


inline cRegisterAmbientLight::cRegisterAmbientLight()
    : cClassRegistration((char *)"cAmbientLight")       // 0x0054ba2c
{
}

cRegisterAmbientLight gRegisterAmbientLight;   // 0x006f9b20  (MAP 8093 gRegisterAmbientLight)

// PC 0x00500150, PAL 0x00334240.
void *cRegisterAmbientLight::MakeGameObj(int, void *initData)
{
    return new cAmbientLight((sInitAmbientLight *)initData);
}

// PC 0x005001a0, PAL 0x00334360. Version 0 stored nothing but the colour.
int cRegisterAmbientLight::ConvertInitDataToNewFormat(void *data, unsigned int &size, int version,
                                                      unsigned int avail)
{
    if (version == 0 && size == sizeof(cRGBA) && avail >= sizeof(sInitAmbientLight)) {
        sInitAmbientLight *init = (sInitAmbientLight *)data;
        cRGBA colour = *(cRGBA *)data;
        *init = sInitAmbientLight(colour, 0);
        init->name = String24("Ambient Light");
        size = sizeof(sInitAmbientLight);
        return 1;
    }
    return 0;
}
