// Walker Skeleton.cpp - cWalkerSkeleton. PS2 twin Walker Skeleton.cpp / cWalkerSkeleton. Backend base.

#include "WalkerSkeleton.h"
#include "PortableMaths.h"
#include "AnimMaster.h"   // cAnimMaster::m_elems (ProcessFootsteps)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"

struct sSkelBase { void Ctor(sInitSkeleton *init); };   // 0x004c1ee0 shared base ctor (thiscall)

// cWalkerSkeleton::cWalkerSkeleton(sInitSkeleton&)  (OG 0x00452460, 0x4a; PS2 __ct__15cWalkerSkeletonFR13sInitSkeleton)
// -- base-construct, seed +0x2e8=1 and zero five state fields, then install the two (MI) vtables.
// t1169: the six seed stores moved OUT of the body and into the MEMBER-INITIALIZER slot (the slot
// helper lives in include/WalkerSkeleton.h). The comment that used to sit here said the byte-match
// "had to be given up" because MSVC installs both vptrs right after the base-ctor call -- true of
// the ctor BODY, and the whole of the ctor vptr-ordering floor rested on that one shape having been
// tested. t1168 measured the member-init slot and found it lands BEFORE the vptr stores, which is
// exactly where retail put these six.
cWalkerSkeleton::cWalkerSkeleton(sInitSkeleton &init)
    : cSkeleton(init), m_seed2e8(this)
{
}


#include "FloatToInt.h"   // FloatToInt (attested header inline)
#include "SoundEffect.h"   // cSoundEffect::StartSound (slot 13) on the footstep sounds

// cWalkerSkeleton::ProcessFootsteps(int)  (OG 0x00453210, 0x102; PS2
// ProcessFootsteps__15cWalkerSkeletonFi 0x34bbd0) -- body-confirmed.
// Advance the footstep cycle for one leg. The animation is sampled at a reference 30 fps: scale the
// leg's current time (+0x14 of the anim entry) by 30/rate. Clear the "cycle finished" latch (+0x334)
// once time wraps below the recorded end (+0x330). When the scaled time reaches the current step's
// trigger (the 0xc-stride table based at +0x33c) and the latch is clear, play the step sound, advance
// the step index (+0x32c), wrap it at the step count (+0x338) -- setting the latch and recording the
// end time -- and, when footstep effects are enabled (+0x2fc), fire the emitter this step names
// (the surface index at step+8, skipped when negative).
void cWalkerSkeleton::ProcessFootsteps(int leg)
{
    if (m_footsteps.enabled == 0)
        return;
    {
        cAnimPlayer *player = m_animMaster->m_elems[leg];
        float time = player->m_frame.time;
        sAnimSlot   *anim   = player->m_entry;
        float rate;
        if (anim != 0)
            rate = anim->frameRate;
        else
            rate = 30.0f;
        float now = (30.0f / rate) * time;
        if (m_footsteps.m_stepLatch != 0 && now < m_footsteps.m_stepEndTime)
            m_footsteps.m_stepLatch = 0;
        sWalkerStep *step = &m_footsteps.m_steps[m_footsteps.m_stepIndex];
        int frame = FloatToInt(now);   // dead in retail too (PC 0x00453210 fistp's it, never reads it); PS2 drops it
        if (now >= step->trigger && m_footsteps.m_stepLatch == 0) {
            GetPosition();      // result unused -- PS2 0x34bbd0 makes the same call (secondary base slot 5)
            m_footsteps.m_stepIndex = m_footsteps.m_stepIndex + 1;
            if (m_footsteps.m_stepIndex >= m_footsteps.m_stepCount) {
                m_footsteps.m_stepIndex = 0;
                m_footsteps.m_stepLatch = 1;
                m_footsteps.m_stepEndTime = now;
            }
            if (m_footstepFx != 0) {
                int surface = step->surface;
                if (surface >= 0)
                    m_footsteps.sounds[surface]->StartSound();
            }
        }
    }
}


// cWalkerSkeleton::SetForwardDirFromQuat(const Quaternion&)  (OG 0x00452a40, 0x39; PS2 0x0034b4a0)
// -- turn the quaternion into a rotation matrix and keep its THIRD COLUMN as the forward direction.
//
// The 36-byte stack block is a Matrix: the OG does `lea ecx,[esp+8]` on a `sub esp,36` frame and calls
// 0x004a4d30, which include/Maths.h already attests as Matrix::operator=(const Quaternion&). Matrix is
// a row-major 3x3 (float m[9]), so the three reads at matrix +8, +20 and +32 are m[2], m[5] and m[8] --
// the third COLUMN, which is the forward axis. Nothing here was invented: the callee, the type and the
// element layout are all already in the tree.
#include "Maths.h"   // Matrix (row-major 3x3) + Matrix::operator=(const Quaternion&) @0x004a4d30
#include "MobilePhysics.h"   // cMobilePhysics::DeltaTime / PhysicsDampingConst / AccelDueToGravity
#include "LegoRacer.h"   // cLegoRacer::m_flags / m_magnaTrack (PreparePhysics)
#include "GameControl.h"      // gTheGameManager.m_screenPrint (PreventCollisionImpulse)
#include "RaceData.h"         // gpRaceData->m_terrain
#include "Terrain2.h"         // cTerrain2::GetSupportPoint
#include "CollisionSystem.h"  // cCollisionInfo
#include <math.h>   // sin / cos

void cWalkerSkeleton::SetForwardDirFromQuat(const Quaternion &q)
{
    Matrix m;
    m = q;
    // PARKED AT 62.5%, CF 100%, 16 v 16 insns, LOGIC 6 -- and the SIX are exactly the three float
    // copies: the OG moves them through the FPU (fld [esp+12] / fstp [esi+696]) where ours bit-copies
    // them with integer movs. THREE DESTINATION SPELLINGS MEASURED, ALL IDENTICAL at 62.5%: a raw
    // *(float *)(this + 0x2b8), this Vector form, and a float[] form. So the destination TYPE is not the
    // lever. A five-backend sweep is ALSO uniform at 62.5% -- which by the standing rule means the SOURCE
    // SHAPE is still wrong rather than that a floor has been reached.
    // SAME MICRO-PATTERN AS THE PARKED cCarAIObject::DoCheckpointInteraction 0x00458160: extract a
    // matrix COLUMN (m[2], m[5], m[8]) into three floats, OG fld/fstp versus our mov. Solving it once
    // would move BOTH functions.
    Vector *fwd = &m_forwardDir;
    float fx = m.m[2];
    fwd->x = fx;
    float fy = m.m[5];
    fwd->y = fy;
    float fz = m.m[8];
    fwd->z = fz;
}

// cWalkerSkeleton::InitialiseWalkingValues(cLegoRacer*, int)  (OG 0x004524c0, 0xe1 bytes, ret 8;
// PS2 0x0034afd0) -- the walking state is reset to its rest values: the first-contact flag/vector stores
// (+0x2a8, +0x2ac..+0x2b4 = (0,1,0), +0x2b8 forward = 0, +0x2c4 = (0,1,0) copied into +0x2d0, +0x2dc
// last contact = 0), the footstep counters (+0x2f0, +0x2f4 = 1.0f, +0x2f8, +0x2fc = 0), the racer
// (+0x2a4) and the flag argument (+0x2ec).
void cWalkerSkeleton::InitialiseWalkingValues(struct cLegoRacer *racer, int flag)
{
    // The three rest vectors are assigned from Vector temporaries: the OG stages (0,1,0) and (0,0,0)
    // in a stack temp before each member store.
    _unk2a8 = 0;
    _unk2f4 = 1.0f;
    _unk2f8 = 0;
    m_surfaceNormal = Vector(0.0f, 1.0f, 0.0f);
    m_unk2c4 = Vector(0.0f, 1.0f, 0.0f);
    m_forwardDir = Vector(0.0f, 0.0f, 0.0f);
    m_unk2d0 = m_unk2c4;
    _unk2f0 = 0.0f;
    m_msgTarget = racer;
    m_flag2ec = flag;
    m_lastContact = Vector(0.0f, 0.0f, 0.0f);
    m_footstepFx = 0;
}

// cWalkerSkeleton::MoveWalkerSkeleton(float, int)  (OG 0x004525b0, 0x48a bytes, ret 8; PS2 0x0034b040) -- push the walker so
// that it reaches the speed its animation moves at. The part of the change along the ground normal is left out, and there is
// no push in the air or while it slides off a steep slope. Then stand the forward direction upright on the up vector.
void cWalkerSkeleton::MoveWalkerSkeleton(float speed, int flag)
{
    Vector move = m_rootMove;
    Matrix m;
    m = *GetQuaternion();
    move *= m;
    _unk2a8 &= ~8;
    if (move.GetLengthSquared() < 0.001f)
        _unk2a8 |= 8;
    move *= speed;
    move *= _unk2f4;

    Vector change = move;
    change -= m_vel;
    float dot = change.Dot(m_surfaceNormal);
    Vector along = change;
    if (dot != 0.0f && along.GetLength() != 0.0f) {
        along.Normalise();
        along *= dot;
        change -= along;
    }

    Vector force = change;
    force *= 1.0f / cMobilePhysics::DeltaTime;
    force *= m_mass * 0.4f;
    if (flag == 0)
        _unk2f8 = 0.0f;
    if (_unk2f8 > 0.0f || (_unk2a8 & 4) == 0)
        force = Vector(0.0f, 0.0f, 0.0f);
    SetExternalForce(force);
    _unk2a8 |= 0x10;

    // The forward direction made square to the up vector again and normalised.
    {
        Vector dir = m_forwardDir;
        Vector up = m_unk2c4;
        Vector side, out;
        side.CrossProduct(up, dir);
        float length = side.GetLength();
        if (length != 0.0f) {
            side *= -1.0f / length;
            out.CrossProduct(up, side);
            length = out.GetLength();
            if (length != 0.0f) {
                float scale = 1.0f / length;
                out.x = scale * out.x;
                out.y = scale * out.y;
                out.z = scale * out.z;
                m_forwardDir = out;
            }
        }
    }

    if (m_seed2e8.value != 0) {
        Quaternion q = *GetQuaternion();   // stays if there is no such direction; the original has q unset then
        q.CreateLineOfSightOri(m_forwardDir, Vector(0.0f, 0.0f, 0.0f), m_unk2c4, 0);
        SetOrientation(q);
    }
    _unk2f8 -= cMobilePhysics::DeltaTime;
    if (_unk2f8 < 0.0f)
        _unk2f8 = 0.0f;
}

// cWalkerSkeleton::SteerWalkerSkeletonByAngle(float)  (OG 0x00452a80, 0xa9 bytes, ret 4; PS2 0x0034b4e0)
// Half the turn of this physics step (degrees -> radians, scaled by the step length) makes a quaternion about the up
// vector; its matrix rotates the forward direction. The cosine is taken first, on both platforms.
void cWalkerSkeleton::SteerWalkerSkeletonByAngle(float angle)
{
    float toRadians = PI * (1.0f / 180.0f);
    angle *= toRadians;
    angle *= cMobilePhysics::DeltaTime;
    Vector axis = m_unk2c4;
    angle *= 0.5f;
    float c = (float)Cos(angle);
    angle = (float)Sin(angle);
    axis *= angle;
    Quaternion q(axis, c);
    Matrix m;
    m = q;
    m_forwardDir *= m;
}

// cWalkerSkeleton::PreventCollisionImpulse(cCollisionInfo*)  (OG 0x00452b30, 0x29a; PS2 0x0034b5a0) -- secondary slot 13:
// a walker never bounces. Note what it stands on: on the terrain the ground's normal and surface, elsewhere the contact
// normal of a walkable (surface 100) object, and how steep the ground is against the walker's own up.
int cWalkerSkeleton::PreventCollisionImpulse(cCollisionInfo *info)
{
    cAtomPhysics *body = info->bodyA;
    if (body == m_physics)
        body = info->bodyB;
    cObject *other = body->m_owner;
    _unk300 = other;
    _unk2a8 |= 1;
    m_surfaceNormal = Vector(0.0f, 1.0f, 0.0f);

    if (m_msgTarget) {
        sPhysicalSurfaceProps &surface = m_msgTarget->m_surfaceFX;
        gTheGameManager.m_screenPrint->PrintSpec(0, "");
        if (other == gpRaceData->m_terrain) {
            Vector at = *GetPosition();
            Vector support, normal;
            ((cTerrain2 *)gpRaceData->m_terrain)->GetSupportPoint(at, support, normal);
            m_surfaceNormal = normal;
            _unk2a8 |= 2;
            if (m_flag2ec)
                m_unk2c4 = m_surfaceNormal;
            else
                m_unk2c4 = Vector(0.0f, 1.0f, 0.0f);
            ((cTerrain2 *)gpRaceData->m_terrain)->GetSurfacePropsAtPos(surface, pos, 2.0f);
        } else if (other->m_physics) {
            sPhysicalSurfaceProps *props = other->m_physics->GetSurfaceProps();
            if (props && props->m_surfaceId == 100) {
                m_unk2c4 = info->normal;
                m_surfaceNormal = info->normal;
                _unk2a8 |= 2;
                if (m_msgTarget)
                    surface = *props;
            }
        }
    }

    m_lastContact = *GetPosition();
    Vector up(0.0f, 1.0f, 0.0f);
    if (m_msgTarget && (m_msgTarget->m_flags & 4))
        up = m_surfaceNormal;
    float slope = up.Dot(m_surfaceNormal);
    if (slope < 0.2f) {
        _unk2f8 = 0.5f;
        if (slope < 0.0f)
            slope = 0.0f;
    }
    _unk2f4 = slope;
    return 0;
}

// cWalkerSkeleton::UpdatePhysics()  (OG 0x00452fc0, 0x24b bytes; PS2 0x0034b9f0) -- secondary slot 11.
// PS2 shape: consume the "drop the force" (0x40000) and external-force (0x20000) flags, stop a slow walker
// (+0x2a8 bit 8) dead, run the footstep latch (+0x2a8 bits 0/1 -> bit 2 for five steps), then blend the up
// vector back towards (0,1,0) over a second unless +0x300 asks for a snap, and take the standard step.
int cWalkerSkeleton::UpdatePhysics()
{
    if (m_skelFlags & 0x40000) {
        m_skelFlags &= ~0x40000;
        m_accumFC.Set(0.0f, 0.0f, 0.0f);
    }
    if (m_skelFlags & 0x20000) {
        Vector force = GetForce();
        force += m_externalForce;
        SetForce(force);
        m_skelFlags &= ~0x20000;
    }
    if ((_unk2a8 & 8) && m_vel.x * m_vel.x + m_vel.y * m_vel.y + m_vel.z * m_vel.z < 0.1f) {
        m_vel = Vector(0.0f, 0.0f, 0.0f);
        SetMomentum(Vector(0.0f, 0.0f, 0.0f));
    }
    _unk2a8 &= ~4;
    if (m_footstepFx != 0)
        m_footstepFx--;
    if (_unk2a8 & 3) {
        _unk2a8 |= 4;
        m_footstepFx = 5;
    }
    _unk2a8 &= ~3;
    if (_unk300 != 0) {
        m_unk2d0 = m_unk2c4;
        _unk2f0 = 0.0f;
        _unk300 = 0;
        return StandardUpdatePhysics();
    }
    _unk2f0 += cMobilePhysics::DeltaTime;
    float t = _unk2f0;
    if (t > 1.0f)
        t = 1.0f;
    m_unk2c4.LinearInterpolation(Vector(0.0f, 1.0f, 0.0f), m_unk2d0, t);
    _unk300 = 0;
    return StandardUpdatePhysics();
}

// cWalkerSkeleton::PreparePhysics()  (OG 0x00452dd0, 0x1e5 bytes; PS2 0x0034b890) -- secondary slot 12.
// PS2 shape: clear the angular accumulators; a walker flagged (+0x2a8 bit 2) only marks the physics flags.
// A walker whose racer is magna-tracked (racer flags bit 2) is damped and pulled along the stored up
// vector by `grip` of its weight, the remainder straight down; everything else takes the standard step.
int cWalkerSkeleton::PreparePhysics()
{
    SetTorque(Vector(0.0f, 0.0f, 0.0f));
    m_angVel = Vector(0.0f, 0.0f, 0.0f);
    SetAngMomentum(Vector(0.0f, 0.0f, 0.0f));
    if (_unk2a8 & 2) {
        m_skelFlags |= 0x40000;
        return 0;
    }
    {
        cLegoRacer *racer = m_msgTarget;
        if (racer != 0 && (racer->m_flags & 4) != 0) {
            SetForce(Vector(0.0f, 0.0f, 0.0f));
            float grip = racer->m_magnaTrack.m_strength;
            m_accum108.SetScaled(m_angMomentum, PhysicsDampingConst);
            m_accumFC.SetScaled(m_linMomentum, PhysicsDampingConst);
            float g = cMobilePhysics::AccelDueToGravity * m_mass;
            Vector up = m_unk2c4;
            up *= g * grip;
            m_accumFC += up;
            m_accumFC.y += (1.0f - grip) * g;
            return 0;
        }
        StandardPreparePhysics();
        return 0;
    }
}
