// Material Animators.cpp — the shield-animator link table. PS2 twin Material Animators.cpp (LR2.MAP).
// The two cGameManager shield-animator methods are EMITTED INTO THIS .obj even though the class spine
// lives in GameControl.h -- the same split already recorded for cGameManager::InitialiseInitRaceData
// (owned by Game Data.cpp). Backend base.
//
// The table is a fixed 190-entry array of {render object, rate} pairs held in file-scope globals at
// 0x00570490 with the live count at 0x00570c20. On PS2 the array is the named global `ShieldLinks`.
// NOTE the callers reach these through the gTheGameManager singleton OBJECT at 0x005543f8 (`mov ecx,imm32`),
// so they are __thiscall members even though neither body ever touches `this`.

#include "GameControl.h"
#include "PortableMaths.h"
#include "MathsConstants.h"
#include "RaceStartConstants.h"
#include "SubFrame.h"
#include "MaterialAnimators.h"   // sShieldLink + ShieldLinks / NumShieldLinks / NumTankTrackLinks

int NumShieldLinks;   // 0x00570c20
int NumTankTrackLinks;   // 0x00570c2c


// The TANK-TRACK link table: a 16-entry array of 16-byte records at 0x00570b18, live count at 0x00570c2c.
// The stride is proven by the OG's `shl eax,4`; the field offsets by its four stores. +0x08 is written zero
// on every append and its meaning is not established here, so it keeps a positional name.
struct sTankTrackLink {
    cRenderObject  *obj;    // +0x00
    cMobilePhysics *phys;   // +0x04
    int             f8;     // +0x08  zeroed on append; purpose unknown
    int             id;     // +0x0c
    sTankTrackLink();       // the array's load-time construction loop, OG 0x0045ec20
};

// The table is CONSTRUCTED at load time, which is why 0x0045ec20 exists at all: a 16-iteration loop
// over a 0x10 stride writing +0x00, +0x04 and +0x0c and leaving +0x08 alone. Reading that back gives
// the ctor exactly -- three assignments in the OG's store order, and f8 deliberately NOT assigned
// (a fourth store would change both the size and the shape).
//
// The array was `extern` here until now; it is DEFINED here because this TU owns its initialiser.
// ATTRIBUTION: sandwiched between rowed src/materialanimators functions, and the consumer signal is
// TU-EXCLUSIVE -- every reference to 0x00570b18 in the whole image is inside this file
// (cGameManager::AddToTankTrackAnimator 0x0045edf0 and ::RemoveFromTankTrackAnimator 0x0045ee30).
inline sTankTrackLink::sTankTrackLink()
{
    obj  = 0;
    phys = 0;
    id   = -1;
}

sShieldLink           ShieldLinks[190];     // 0x00570490
sTankTrackLink        TankTrackLinks[16];   // 0x00570b18  -- DEFINITION (was extern)

// cGameManager::AddToShieldAnimator(cRenderObject*, float)  (OG 0x0045e930, 0x2c bytes; PS2 0x00364ca0)
// Append a render object and its animation rate to the shield-animator table, unless it is already full
// (190 entries). Body-confirmed 1:1 against the twin; PC stores the object first then the rate, where PS2
// stores the rate first -- PC order is the deliverable.
void cGameManager::AddToShieldAnimator(cRenderObject *obj, float rate)
{
    if (NumShieldLinks != 190) {
        sShieldLink *p = &ShieldLinks[NumShieldLinks];
        ++NumShieldLinks;
        p->obj = obj;
        p->rate = rate;
    }
}

// cGameManager::RemoveFromShieldAnimator(cRenderObject*)  (OG 0x0045e960, 0x4a bytes; PS2 0x00364ce0)
// Drop every link for `obj` by SWAP-REMOVE: overwrite the hit with the last live entry and shrink the count,
// WITHOUT advancing the cursor -- the swapped-in entry must be re-tested. The PC steps back with `i--` inside
// the counted loop (OG `dec edx` / `inc edx`); the PS2 decompile shows the same thing folded into an `else`.
void cGameManager::RemoveFromShieldAnimator(cRenderObject *obj)
{
    for (int i = 0; i < NumShieldLinks; i++) {
        if (ShieldLinks[i].obj == obj) {
            NumShieldLinks--;
            ShieldLinks[i] = ShieldLinks[NumShieldLinks];
            i--;
        }
    }
}

// cGameManager::SetShieldAnimator(cRenderObject*, float)  (OG 0x0045e9b0, 0x29 bytes, `ret 8` at
// 0x0045e9d6 then SEVEN `90`; PS2 SetShieldAnimator__12cGameManagerFP13cRenderObjectf @0x00364d50) --
// the third of the shield trio: retune the rate on EVERY link that names `obj`.
//
// **IT DOES NOT STOP AT THE FIRST HIT.** The OG's `add eax,8` / `dec ecx` / `jnz` runs unconditionally
// after the store, so a duplicate object gets every one of its links updated. There is no `break`.
//
// The loop is a plain `for`: the OG's `test ecx,ecx` / `jle` in front of a bottom-tested `dec`/`jnz` loop is
// what /O2 makes of one.
//
// The OG walks a cursor that starts at `&ShieldLinks[0].rate` and reads the object back through
// `[eax-4]`; that is MSVC's own strength reduction of the array index, not a source-level base pointer.
void cGameManager::SetShieldAnimator(cRenderObject *obj, float t)
{
    int n = NumShieldLinks;
    int i;
    for (i = 0; i < n; i++) {
        if (ShieldLinks[i].obj == obj)
            ShieldLinks[i].rate = t;
    }
}

// cGameManager::AddToTankTrackAnimator(cRenderObject*, cMobilePhysics*, int)
// (OG 0x0045edf0, 0x3a bytes; PS2 0x00365280)
// The direct counterpart of AddToShieldAnimator above: append unless the table is full, with the count
// bumped BEFORE the stores (the OG writes the count back before it touches the record). Store order is the
// OG's -- +0x00, +0x04, +0x0c, then the zero at +0x08.
void cGameManager::AddToTankTrackAnimator(cRenderObject *obj, cMobilePhysics *phys, int id)
{
    if (NumTankTrackLinks != 16) {
        sTankTrackLink *p = &TankTrackLinks[NumTankTrackLinks];
        ++NumTankTrackLinks;
        p->obj = obj;
        p->phys = phys;
        p->id = id;
        p->f8 = 0;
    }
}

// cGameManager::RemoveFromTankTrackAnimator(cRenderObject*)  (OG 0x0045ee30, 0x5d bytes; PS2 0x003652c0)
// The same swap-remove as RemoveFromShieldAnimator above, over the 16-byte tank-track record: on a hit,
// copy the last live entry over the hit as a WHOLE-STRUCT assignment and shrink, without advancing the
// cursor. ebx/ebp/edi are pushed only inside the `n > 0` arm, so the early exit pops esi alone and skips
// the count writeback entirely.
void cGameManager::RemoveFromTankTrackAnimator(cRenderObject *obj)
{
    for (int i = 0; i < NumTankTrackLinks; i++) {
        if (TankTrackLinks[i].obj == obj) {
            NumTankTrackLinks--;
            TankTrackLinks[i] = TankTrackLinks[NumTankTrackLinks];
            i--;
        }
    }
}


#include "Textures.h"      // cMaterial / cMatPropBlock (the 0x4c prop block mode 2 initialises)
#include "Maths.h"         // Vector / Matrix -- only as the argument types of Matrix::RotAnglesToMatrix
#include "Random.h"        // cRandomWrapper::GetNonCriticalRandFloat (ShaftsMaterialAnimator)
#include <string.h>        // memcpy / strcmp

#include <math.h>          // sin / sqrt (the real CRT header, not a hand declaration)
#include "FloatToInt.h"    // FloatToInt (TankTrackMaterialAnimator)
#include "MobilePhysics.h" // cMobilePhysics::m_vel / GetRotationMat (TankTrackMaterialAnimator)
#include "Models.h"         // cModel / cDetailLevel (PortalMaterialAnimator)
#include "RenderObject.h"
#include "VertexBuffer.h"
#include "TextureUV.h"

// port: a rotation that goes on with each step, for the picture between two of them. `now` is the matrix of the last step.
static Matrix GetSubFrameRotation(const Matrix &now, const Vector &angles, const Vector &perStep)
{
    if (gSubFrame == 0.0f)
        return now;
    Matrix rotation;
    rotation.RotAnglesToMatrix(InSubFrame(angles, perStep));
    return rotation;
}

// CrystalMaterialAnimator(cMaterial*,int)  (OG 0x0045e090, 0x1e5; PS2 0x003643d0)
// PS2 shape: three guarded function-local statics (matrix, translation, rotation; PS2 also guards the
// Intensity float, VC6 folds its zero into .bss), mode 0 hands the matrix/translation pair to the renderer
// for map types 1 and 9, mode 1 spins the rotation, rebuilds the matrix and pulses the first two colour
// groups from one sine.
int CrystalMaterialAnimator(cMaterial *material, int mode)
{
    static Matrix RotationMatrix;                       // 0x00570418
    static Vector Translation(0.0f, 0.0f, 0.0f);        // 0x005703c0
    static Vector Rotation(0.0f, 0.0f, 0.0f);           // 0x00570a88
    static const Vector RotationStep(0.0013f, 0.0025f, 0.004f);
    static float  Intensity = 0.0f;                     // 0x00570c18

    if (mode == 0) {
        Matrix rotation = GetSubFrameRotation(RotationMatrix, Rotation, RotationStep);     // port
        gpRenderer->SetMapTypeTransform((eMapType)1, rotation, Translation);
        gpRenderer->SetMapTypeTransform((eMapType)9, rotation, Translation);
        return 1;
    }
    if (mode == 1) {
        Rotation += RotationStep;
        RotationMatrix.RotAnglesToMatrix(Rotation);
        Intensity += (PI + PI) / (float)(cAtomPhysics::PhysicsFPS * 8);
        float s = (float)Sin(Intensity);
        float a = s * 0.15f + 0.45f;
        material->props.m_colour0 = sColour(a, a, a, a);
        s *= 0.5f;
        s += 0.5f;
        material->props.m_colour10 = sColour(s, s, s, s);
    }
    return 1;
}

// PC 0x0045e2b0, PS2 0x003645d0 -- the first crystal shares the plain crystal's animation.
int CrystalMaterialAnimator1(cMaterial *material, int mode)
{
    return CrystalMaterialAnimator(material, mode);
}

// CrystalMaterialAnimator2(cMaterial*,int)  (OG 0x0045e2d0, 0x1e1; PS2 0x003645e0)
// The plain crystal with a slower pulse (PhysicsFPS * 16) and a 0.3/0.7 second colour group: the PS2
// twin is the same body statement for statement, so it keeps CrystalMaterialAnimator's compound form.
int CrystalMaterialAnimator2(cMaterial *material, int mode)
{
    static Matrix RotationMatrix;                       // 0x00570388
    static Vector Translation(0.0f, 0.0f, 0.0f);        // 0x00570350
    static Vector Rotation(0.0f, 0.0f, 0.0f);           // 0x00570ac0
    static const Vector RotationStep(0.0013f, 0.0025f, 0.004f);
    static float  Intensity = 0.0f;                     // 0x00570c1c

    if (mode == 0) {
        Matrix rotation = GetSubFrameRotation(RotationMatrix, Rotation, RotationStep);     // port
        gpRenderer->SetMapTypeTransform((eMapType)1, rotation, Translation);
        gpRenderer->SetMapTypeTransform((eMapType)9, rotation, Translation);
        return 1;
    }
    if (mode == 1) {
        Rotation += RotationStep;
        RotationMatrix.RotAnglesToMatrix(Rotation);
        Intensity += (PI + PI) / (float)(cAtomPhysics::PhysicsFPS * 16);
        float s = (float)Sin(Intensity);
        float a = s * 0.15f + 0.45f;
        material->props.m_colour0 = sColour(a, a, a, a);
        s *= 0.3f;
        s += 0.7f;
        material->props.m_colour10 = sColour(s, s, s, s);
    }
    return 1;
}

// ShieldMaterialAnimator(cMaterial*,int)  (OG 0x0045e520, 0x24e; PS2 0x003647f0) -- like MechShieldMaterialAnimator,
// and mode 1 also runs the colour of the shield once round the hue circle in five seconds.
int ShieldMaterialAnimator(cMaterial *material, int mode)
{
    static Matrix RotationMatrix;                       // 0x00570ad0
    static Vector Translation(0.0f, 0.0f, 0.0f);        // 0x005703b0
    static Vector Rotation(0.0f, 0.0f, 0.0f);           // 0x005703d0
    static const Vector RotationStep(0.03f, 0.05f, 0.02f);
    static unsigned int Hue = 0;                        // 0x00570c24  16.16 degrees
    static int HueStep = (360 << 16) / (cAtomPhysics::PhysicsFPS * 5);   // 0x005703ac

    if (mode == 0) {
        cRenderObject *obj = gpRenderer->currentObject;
        Matrix rotation = GetSubFrameRotation(RotationMatrix, Rotation, RotationStep);     // port
        gpRenderer->SetMapTypeTransform((eMapType)1, rotation, Translation);
        int n = NumShieldLinks;
        sShieldLink *link = ShieldLinks;
        for (int i = 0; i < n; i++, link++) {
            if (link->obj == obj) {
                float rate = link->rate;
                material->props.m_unknown44 = rate;
                return 1;
            }
        }
    } else if (mode == 1) {
        Rotation += RotationStep;
        RotationMatrix.RotAnglesToMatrix(Rotation);
        Hue += (unsigned int)HueStep;
        cRGBA colour = gpRenderer->ConvertHSVToBGR((int)(Hue >> 16) % 360, 1023, 1023);
        sColour &light = material->props.m_lightColour;
        light.r = (float)colour.r * (1.0f / 255.0f);
        light.g = (float)colour.g * (1.0f / 255.0f);
        light.b = (float)colour.b * (1.0f / 255.0f);
        light.a = (float)colour.a * (1.0f / 255.0f);
    }
    return 1;
}

// MechShieldMaterialAnimator(cMaterial*,int)  (OG 0x0045e7a0, 0x152; PS2 0x00364b20)
// PS2 shape: mode 0 takes the renderer's current object, hands over the map transform, then gives the
// material the rate of the first shield link naming that object; mode 1 spins the rotation.
int MechShieldMaterialAnimator(cMaterial *material, int mode)
{
    static Matrix RotationMatrix;                       // 0x00570440
    static Vector Translation(0.0f, 0.0f, 0.0f);        // 0x005703e0
    static Vector Rotation(0.0f, 0.0f, 0.0f);           // 0x005703f8
    static const Vector RotationStep(0.03f, 0.05f, 0.02f);

    if (mode == 0) {
        cRenderObject *obj = gpRenderer->currentObject;
        Matrix rotation = GetSubFrameRotation(RotationMatrix, Rotation, RotationStep);     // port
        gpRenderer->SetMapTypeTransform((eMapType)1, rotation, Translation);
        sShieldLink *link = ShieldLinks;
        for (int i = 0; i < NumShieldLinks; i++, link++) {
            if (link->obj == obj) {
                float rate = link->rate;
                material->props.m_unknown44 = rate;
                return 1;
            }
        }
    } else if (mode == 1) {
        Rotation += RotationStep;
        RotationMatrix.RotAnglesToMatrix(Rotation);
    }
    return 1;
}

// ShaftsMaterialAnimator(cMaterial*,int)  (OG 0x0045e9e0, 0x214; PS2 0x00364da0)
// PS2 shape: four guarded statics (Angle, AngleDelta, Scale, Emissive -- VC6 folds the two constant ones
// into .bss/.data), mode 0 clears the first two colour groups and lights the fourth with Emissive, mode 1
// advances the angle and, once per turn, re-rolls the flicker scale from the non-critical random stream.
int ShaftsMaterialAnimator(cMaterial *material, int mode)
{
    static float   Angle = 0.0f;                                                 // 0x00570c28
    static float   AngleDelta = (PI * 0.5f) / ((float)cAtomPhysics::PhysicsFPS * 2.0f);   // 0x00570348
    static float   Scale = 0.25f;                                                // 0x0054363c
    static sColour Emissive;                                                     // 0x00570a98

    if (mode == 0) {
        material->props.m_colour0 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        material->props.m_colour10 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        sColour &light = material->props.m_lightColour;
        light = Emissive;
    } else if (mode == 1) {
        Angle += AngleDelta;
        if (Angle > PI + PI) {
            Angle -= PI + PI;
            cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
            if (random->GetNonCriticalRandFloat() > 0.8f) {
                Scale = 0.4f;
            } else {
                random = cRandomWrapper::GetRandomWrapper();
                Scale = 0.25f * random->GetNonCriticalRandFloat();
            }
        }
        float s = (float)Sin(Angle);
        float e = s * Scale + 0.5f;
        Emissive = sColour(e, e, 0.0f, 0.0f);
    }
    return 1;
}

// TankTrackMaterialAnimator(cMaterial*,int)  (OG 0x0045ec40, 0x1a8; PS2 0x00364fe0)
// PS2 shape: mode 1 only flags an update; the next mode 0 first advances every link's 16.16 track offset
// (f8) by the vehicle's forward speed -- the velocity's component along the body's third matrix column,
// clamped to +-0.6 -- then, for the link of the object being rendered, sets its texture's animation frame.
int TankTrackMaterialAnimator(cMaterial * /*material*/, int mode)
{
    static int Update = 0;                              // 0x00570c30

    if (mode == 0) {
        cRenderObject *obj = gpRenderer->currentObject;
        if (Update == 1) {
            for (int i = 0; i < NumTankTrackLinks; i++) {
                cMobilePhysics *phys = TankTrackLinks[i].phys;
                Vector vel = phys->m_vel;
                float lenSq = vel.GetLengthSquared();
                float speed;
                if (lenSq > 0.001f) {
                    const Matrix *m = phys->GetRotationMat();
                    Vector fwd;
                    m->GetColumn(2, fwd);
                    float len = (float)sqrt(lenSq);
                    vel /= len;
                    speed = len * fwd.Dot(vel) * 0.02f;
                    if (speed > 0.6f)
                        speed = 0.6f;
                    else if (speed < -0.6f)
                        speed = -0.6f;
                } else {
                    speed = 0.0f;
                }
                TankTrackLinks[i].f8 += FloatToInt(speed * 65536.0f);
            }
            Update = 0;
        }
        sTankTrackLink *link = TankTrackLinks;
        for (int i = 0; i < NumTankTrackLinks; i++, link++) {
            if (link->obj == obj) {
                int id = link->id;   // [inferred, known only from the bytes (owner OK 24.12.2026)]
                sTextureBind *bind = gpRenderer->GetTextureBind(id, 1);
                if (bind)
                    bind->tex->SetAnimationFrame(link->f8);
                return 1;
            }
        }
    } else if (mode == 1) {
        Update = 1;
    }
    return 1;
}

// PortalMaterialAnimator(cMaterial*,int)  (OG 0x0045ee90, 0x715; PS2 0x00365340)
// PS2 shape: mode 0 lays the portal texture over the bounding rectangle of every "PORTAL" group of the model being
// rendered, turned, scaled and shifted; mode 1 advances the spin and the three pulses; mode 2 sets the colours once.
int PortalMaterialAnimator(cMaterial *material, int mode)
{
    static Matrix RotationMatrix;                       // 0x00570360
    static Matrix RotationMatrix2;                      // 0x00570468
    static Vector Translation(0.0f, 0.0f, 0.0f);        // 0x00570ab0
    static Vector Rotation(0.0f, 0.0f, 0.0f);           // 0x00570af8
    static float  Intensity = 0.0f;                     // 0x00570c34
    static Vector Up;                                   // 0x00570408
    static Vector Right;                                // 0x00570b08
    static float  Scale = 1.0f;                         // 0x00543640
    static float  XAngle = 0.0f;                        // 0x00570c38
    static float  YAngle = 0.0f;                        // 0x00570c3c
    static float  XOffset = 0.0f;                       // 0x00570c40
    static float  YOffset = 0.0f;                       // 0x00570c44

    cTextureUV pos, uv;

    static const float IntensityStep = (PI + PI) / (float)(cAtomPhysics::PhysicsFPS * 8);
    static const float XAngleStep = (PI + PI) / (float)(cAtomPhysics::PhysicsFPS * 10);
    static const float YAngleStep = (PI + PI) / (float)(cAtomPhysics::PhysicsFPS * 14);

    // port: from mode 1, so that mode 0 can do the same for a picture between two steps
    const auto turnTo = [](float turn, float intensity, float xAngle, float yAngle) {
        RotationMatrix.RotAnglesToMatrix(Vector(0.0f, 0.0f, turn));
        RotationMatrix2.RotAnglesToMatrix(Vector(0.0f, 0.0f, -turn * 3.0f));
        RotationMatrix2.GetColumn(0, Right);
        RotationMatrix2.GetColumn(1, Up);
        float s = (float)Sin(0.5f * intensity);
        s *= 0.5f;
        s += 0.5f;
        Scale = s;
        Scale = 0.1f + 0.8f * Scale;
        XOffset = (1.0f - Scale) * (0.5f * (float)Sin(xAngle));
        YOffset = (1.0f - Scale) * (0.5f * (float)Sin(yAngle));
    };

    if (mode == 0) {
        turnTo(InSubFrame(Rotation.z, 0.004f), InSubFrame(Intensity, IntensityStep), InSubFrame(XAngle, XAngleStep),
               InSubFrame(YAngle, YAngleStep));
        cModel *model = gpRenderer->currentObject->m_model;
        int levels = model->m_detailCount;
        char name[7] = "PORTAL";

        for (int i = 0; i < levels; i++) {
            cDetailLevel *detail = &model->m_detailLevels[i];
            cRenderGroup *group = detail->groups;
            int n = detail->groupCount;
            for (; n > 0; n--, group++) {
                cMaterial *groupMaterial = gpRenderer->GetMaterial((short)group->f4);
                if (groupMaterial != 0 && strcmp(groupMaterial->name, name) == 0) {
                    cVertexBuffer *buffer = group->fc;
                    group->SetFlag5(1);
                    if (buffer->Open(0, 0, 0, 0) == 1) {
                        Vector min, max;

                        buffer->SetVertex(0);
                        min = Vector(2147483648.0f, 2147483648.0f, 2147483648.0f);
                        max = Vector(-2147483648.0f, -2147483648.0f, -2147483648.0f);
                        for (int vertex = buffer->GetNumVertices(); vertex > 0; vertex--) {
                            min.Min(*buffer->GetVector());
                            max.Max(*buffer->GetVector());
                            buffer->SetNextVertex();
                        }
                        max -= min;
                        max.x = 1.0f / max.x;
                        max.y = 1.0f / max.y;

                        buffer->SetVertex(0);
                        for (int remaining = buffer->GetNumVertices(); remaining > 0; remaining--) {
                            pos.u = ((buffer->GetVector()->x - min.x) * max.x - 0.5f + XOffset) * Scale;
                            pos.v = ((buffer->GetVector()->y - min.y) * max.y - 0.5f + YOffset) * Scale;
                            uv.u = 0.5f + (pos.u * Right.x + pos.v * Right.y);
                            uv.v = 0.5f + (pos.u * Up.x + pos.v * Up.y);
                            buffer->SetTextureCoord(0, uv);
                            buffer->SetNextVertex();
                        }
                        buffer->Close(1);
                    }
                }
            }
        }
        gpRenderer->SetMapTypeTransform((eMapType)1, RotationMatrix, Translation);
        gpRenderer->SetMapTypeTransform((eMapType)9, RotationMatrix, Translation);
    } else if (mode == 1) {
        Rotation.z += 0.004f;
        Intensity += IntensityStep;
        XAngle += XAngleStep;
        YAngle += YAngleStep;
        turnTo(Rotation.z, Intensity, XAngle, YAngle);
        material->props.m_unknown44 = 0.4f + 0.2f * (float)Sin(Intensity);
    } else if (mode == 2) {
        material->props.m_colour0 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        material->props.m_colour10 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        material->props.m_colour20 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        material->props.m_lightColour = sColour(0.7f, 0.7f, 0.7f, 0.7f);
        material->props.m_unknown44 = 0.4f;
        material->props.m_blendMode = 1;
    }
    return 1;
}

// PC 0x0045f610, PS2 0x00365b10.
void cGameManager::RegisterMaterialAnimators()
{
    gpRenderer->RegisterMaterialAnimator((const unsigned char *)"CRYSTL", CrystalMaterialAnimator);
    gpRenderer->RegisterMaterialAnimator((const unsigned char *)"CRYSTL1", CrystalMaterialAnimator1);
    gpRenderer->RegisterMaterialAnimator((const unsigned char *)"CRYSTL2", CrystalMaterialAnimator2);
    gpRenderer->RegisterMaterialAnimator((const unsigned char *)"SHIELD", ShieldMaterialAnimator);
    gpRenderer->RegisterMaterialAnimator((const unsigned char *)"MSHIELD", MechShieldMaterialAnimator);
    gpRenderer->RegisterMaterialAnimator((const unsigned char *)"SHAFTS", ShaftsMaterialAnimator);
    gpRenderer->RegisterMaterialAnimator((const unsigned char *)"TRACKS", TankTrackMaterialAnimator);
    gpRenderer->RegisterMaterialAnimator((const unsigned char *)"PORTAL", PortalMaterialAnimator);
}

// PC 0x0045f6c0, PS2 0x00365bd0.
void cGameManager::UnregisterMaterialAnimators()
{
    gpRenderer->UnregisterMaterialAnimator(PortalMaterialAnimator);
    gpRenderer->UnregisterMaterialAnimator(TankTrackMaterialAnimator);
    gpRenderer->UnregisterMaterialAnimator(ShaftsMaterialAnimator);
    gpRenderer->UnregisterMaterialAnimator(MechShieldMaterialAnimator);
    gpRenderer->UnregisterMaterialAnimator(ShieldMaterialAnimator);
    gpRenderer->UnregisterMaterialAnimator(CrystalMaterialAnimator2);
    gpRenderer->UnregisterMaterialAnimator(CrystalMaterialAnimator1);
    gpRenderer->UnregisterMaterialAnimator(CrystalMaterialAnimator);
}
