// Object Motion.cpp -- cObjectList per-frame physics/collision step. PS2 twin ".obj" = "Object Motion.cpp"
// (LR2.MAP), which is DISTINCT from "Object Control.cpp"; one-obj-one-file, so cObjectList's motion-step
// methods live here, NOT in src/object/ObjectControl.cpp.
//
// ANCHORED (LR2.MAP, attested oracle names):
//   * StoreOldPQ__11cObjectListFv                 PS2 0x217d20  -> PC FUN_004e6a00 (this file)
//   * MoveAllObjects__11cObjectListFf             PS2 0x217930  -> PC FUN_004e67c0 (float delta)
//   * PassPositionInfoToCollisionSystem__11cObjectListFv  PS2 0x217e70
//   * RespondToCollisions__11cObjectListFRP14cCollisionInfo PS2 0x217f90 -> PC 0x004e6ad0
//   * UpdateCollObjectPosition__7cObjectFv        PS2 0x217d90  -> PC FUN_004e6a30 (declared in ObjectControl.cpp)
//   * ContactController (cContactForceController)  global @bss PS2 0x3d0670 size 0x665c
// The earlier PC-inferred names for this cluster (cObjectList::PostMove / RenderSetup) were fictions;
// FUN_004e6a00 is the ATTESTED StoreOldPQ (body-confirmed vs the PS2 twin: an identical down-counting
// walk of the active object list calling each object's physics StoreOldPQ). RenderSetup(FUN_004e67c0) is
// really MoveAllObjects(float) -- kept under its old name for now (562B REIMPL; reattribution TODO).
#include "GameLoopTimeController.h"   // first: its static's guard byte 0x006ff500 is one symbol only if the $S count is equal in all files
#include "Times.h"
#include "ObjectList.h"

#include "ForceObjects.h"   // cContactForceController
#include "CollisionSystem.h"
#include "MobilePhysics.h"
#include "Object.h"
#include "MathsConstants.h"
#include "GenMobile.h"

// THE contact-force controller (PS2 .bss `ContactController` 0x3d0670, 0x665c, Object Motion.cpp). Defining it
// here is what emits, in THIS .obj, its dynamic initializer (PC 0x004e66a0/0x004e66c0), the atexit
// registration (0x004e6780) + teardown thunk (0x004e6790), and the vtable's COMDATs
// cContactForceController::GetObjectSize (0x004e6730) and its ??_G scalar-deleting dtor (0x004e6740) --
// which is why those sit just before MoveAllObjects 0x004e67c0 on PC.
cContactForceController ContactController;   // 0x0067dd40

// cObjectList::MoveAllObjects(float)  (OG 0x004e67c0; PS2 MoveAllObjects__11cObjectListFf 0x217930) -- one physics step:
// respond to the collisions, prepare every active object, then update them back to front. The objects at the end of the
// list that answer 1 to slot 14 get four extra updates.
void cObjectList::MoveAllObjects(float dt)
{
    if (m_field1 != 0)
        return;

    gTheReplayChecker.DoMobileReplayCheck((int)cGameLoopTimeController::GetLoopTimeController().m_f4, 10);
    cAtomPhysics::UniqueFrameID++;
    float step = dt;
    cMobilePhysics::DeltaTime = step;
    PassPositionInfoToCollisionSystem();
    {
        cTimed timed("Collisions");
        cCollisionInfo *contacts;
        int numContacts = RespondToCollisions(contacts);
        ContactController.ClearAll();
        ContactController.AddContacts(contacts, numContacts);
    }

    int i;
    for (i = 0; i < (int)NumPhysicalObjects; i++) {
        cObject *object = MainpPhysicalList[i];
        if (object->m_State.IsSleeping())
            continue;
        cMobilePhysics *physics = (cMobilePhysics *)object->m_physics;
        if (physics != 0 && physics->IsMobile(0)) {
            if (physics->m_a1) {
                physics->m_owner->m_State.SetFlag1(1);
                physics->m_a1 = 0;
            }
            if (object->m_State.IsSleeping())
                continue;
            if (physics->m_a0) {
                physics->m_owner->m_State.SetFlag1(0);
                physics->m_a0 = 0;
            }
        }
        object->PreparePhysics();
    }

    for (i = (int)(NumPhysicalObjects - 1); i >= 0; i--) {
        cObject *object = MainpPhysicalList[i];
        if (object->GetSpecialType() == 1)
            break;
        if (!object->m_State.IsSleeping())
            object->UpdatePhysics();
    }
    int last = i;
    for (int pass = 0; pass < 4; pass++) {
        for (i = last; i >= 0; i--) {
            cObject *object = MainpPhysicalList[i];
            if (object->GetSpecialType() != 1)
                break;
            if (!object->m_State.IsSleeping())
                object->UpdatePhysics();
        }
    }
    for (; i >= 0; i--) {
        cObject *object = MainpPhysicalList[i];
        if (!object->m_State.IsSleeping())
            object->UpdatePhysics();
    }

    gTheReplayChecker.DoMobileReplayCheck((int)cGameLoopTimeController::GetLoopTimeController().m_f4, 20);
}


// cObjectList::StoreOldPQ()  (OG FUN_004e6a00, 42B; PS2 StoreOldPQ__11cObjectListFv 0x217d20) -- walk the
// per-frame active list and snapshot each object's old position/quaternion via its physics body. Operates
// on the file-scope active-list globals (dead `this`). Down-counting UNSIGNED counter (OG guard = JBE).
void cObjectList::StoreOldPQ()
{
    cObject         **list = cObjectList::MainpPhysicalList;
    unsigned int      n    = cObjectList::NumPhysicalObjects;   // cached: invariant across the physics call -> OG's `jbe` guard
    for (unsigned int i = 0; i < n; i++) {    // MSVC strength-reduces to walking-ptr + down-counter
        cAtomPhysics *phys = list[i]->m_physics;   // cAtomPhysics::StoreOldPQ = vtable slot 16
        if (phys != 0)
            phys->StoreOldPQ();
    }
}

// cObjectList::PassPositionInfoToCollisionSystem()  (OG FUN_004e6aa0, 37B; PS2 0x217e70) -- walk the
// per-frame collidable list and push each object's new position/orientation into the collision system via
// its per-object UpdateCollObjectPosition. On PS2 the per-object body is inlined; PC factored it into a
// direct call to cObject::UpdateCollObjectPosition. Reads the file-scope collide-list globals (dead `this`).
// End-pointer loop: `end = list + count` -> `lea edi,[esi+eax*4]`; `p != end` -> cmp/jnz.
void cObjectList::PassPositionInfoToCollisionSystem()
{
    cObject **list = cObjectList::MainpCollidableList;
    cObject **end  = list + cObjectList::NumCollidableObjects;
    for (cObject **p = list; p != end; p++)
        (*p)->UpdateCollObjectPosition();
}

// ---- cObject::UpdateCollObjectPosition (OG FUN_004e6a30, 111B; PS2 UpdateCollObjectPosition__7cObjectFv
// 0x217d90) -- the per-object body PassPositionInfo drives. Compute a collision "state code" from the
// object's physics body, then push its current position/orientation into the attached cCollisionObject.
// Physics body = cObject::m_physics (cAtomPhysics): slots 0 IsMobile(int), 1 GetPhysicsGroup(), 5 GetPosition(),
// 6 GetRotationMat(); fields m_owner@+4, m_collObj@+8, flags@+0xc (views retired 2026-12-11).
//
// collObj->Update(*GetPosition() [Vector, slot5], *GetRotationMat() [Matrix, slot6], state) -- MSVC
// right-to-left push reproduces the OG `push &state; call slot6; push; call slot5; push` exactly.
void cObject::UpdateCollObjectPosition()
{
    cAtomPhysics *phys = m_physics;
    int state;
    if (phys->m_immobile)
        state = -2;
    else if (phys->IsMobile(0) && phys->m_owner->m_State.IsSleeping())
        state = -1;
    else
        state = phys->GetPhysicsGroup();
    phys->m_collObj->Update(*phys->GetPosition(), *phys->GetRotationMat(), state);
}

// [inferred] Retail moves the two floats through the FPU, as an inline call with float parameters does.
static inline void SetCollisionBody(cPhysicsCollInfo &info, Vector *linearMomentum, Vector *angularMomentum,
                                    float inverseMass, const Matrix *inverseInertia, float restitution)
{
    info.linearMomentum = linearMomentum;
    info.angularMomentum = angularMomentum;
    info.inverseMass = inverseMass;
    info.inverseInertia = inverseInertia;
    info.restitution = restitution;
}

// PC 0x004e6ad0, PAL 0x00217f90 (Object Motion.cpp).
// Not matched (407 of 409): m_angVel.z times the x of the second hit point has its operands the other way round.
int cObjectList::RespondToCollisions(cCollisionInfo *&contacts)
{
    if (!pCollisionSystem)
        return 0;

    int count = pCollisionSystem->FindCollision(contacts);
    cCollisionInfo *contact = contacts;
    for (int remaining = count; remaining > 0; --remaining, ++contact) {
        cAtomPhysics *a = contact->bodyA;
        cAtomPhysics *b = contact->bodyB;
        if (!a->IsMobile(1)) {
            contact->SwapObjects(0, a, b);
            b = a;
            a = contact->bodyA;
        }

        contact->secondHitPoint = *a->GetPosition();
        contact->secondHitPoint -= *b->GetPosition();
        contact->secondHitPoint += contact->hitPoint;
        contact->secondHitPoint.AddScaled(contact->dist, contact->normal);
    }

    for (unsigned pass = 0; pass < 2; ++pass) {
        contact = contacts;
        int appliedImpulse = 0;
        for (int remaining = count; remaining > 0; --remaining, ++contact) {
            cAtomPhysics *a = contact->bodyA;
            cAtomPhysics *b = contact->bodyB;
            // The dispatcher put the responsive mobile first. The spine models
            // cMobilePhysics and its cAtomPhysics prefix as separate types.
            cMobilePhysics *mobileA = (cMobilePhysics *)a;
            cMobilePhysics *mobileB = b->IsMobile(0) ? (cMobilePhysics *)b : 0;
            const Vector &wA = mobileA->m_angVel;
            contact->impulse.CrossProduct(wA, contact->hitPoint);
            contact->impulse += mobileA->m_vel;
            if (b->IsMobile(0)) {
                const Vector &wB = mobileB->m_angVel;
                Vector velocityB;
                velocityB.CrossProduct(wB, contact->secondHitPoint);
                velocityB += mobileB->m_vel;
                contact->impulse -= velocityB;
            }

            float normalSpeed = contact->normal.Dot(contact->impulse);
            if (normalSpeed <= -0.5f * cPassiveForceObject::m_MaxContactNormalSpeed) {
                contact->flags = 1;
                a->m_flag1 = 0;
                b->m_flag1 = 0;
            } else if (normalSpeed >= cPassiveForceObject::m_MaxContactNormalSpeed) {
                contact->flags = 0x10;
            } else {
                contact->flags = 2;
            }

            int prevented = 0;
            if (a->PreventCollisionImpulse(contact))
                prevented = 1;
            if (b->PreventCollisionImpulse(contact))
                prevented = 1;
            if (prevented) {
                contact->flags &= 0x40;
            } else {
                a->CollisionEffectCallBack(contact);
                b->CollisionEffectCallBack(contact);
                if (contact->flags == 1) {
                    appliedImpulse = 1;
                    cPhysicsCollInfo infoA;
                    SetCollisionBody(infoA, &mobileA->m_linMomentum, &mobileA->m_angMomentum, mobileA->m_invMass, &mobileA->m_matD8, mobileA->m_restitution);
                    if (b->IsMobile(0)) {
                        if (b->IsMobile(1)) {
                            cCollisionPhysics::MoveEmbeddedMobiles(mobileA, mobileB, *contact);
                            cPhysicsCollInfo infoB;
                            SetCollisionBody(infoB, &mobileB->m_linMomentum, &mobileB->m_angMomentum, mobileB->m_invMass, &mobileB->m_matD8, mobileB->m_restitution);
                            cCollisionPhysics::ObjectCollisionImpulse(infoA, infoB, *contact);
                            a->CollisionCallBack(contact, infoA);
                            b->CollisionCallBack(contact, infoB);
                            mobileB->m_linMomentum += infoB.v14;
                            mobileB->m_angMomentum += infoB.v20;
                            mobileB->UpdateVelAndw();
                        } else {
                            cCollisionPhysics::MoveEmbeddedObject(mobileA, *contact);
                            cPhysicsCollInfo infoB;
                            SetCollisionBody(infoB, &mobileB->m_linMomentum, &mobileB->m_angMomentum, mobileB->m_invMass, &mobileB->m_matD8, mobileB->m_restitution);
                            cCollisionPhysics::ObjectCollisionImpulse(infoA, infoB, *contact);
                            a->CollisionCallBack(contact, infoA);
                            b->CollisionCallBack(contact, infoB);
                        }
                    } else {
                        cCollisionPhysics::MoveEmbeddedObject(mobileA, *contact);
                        float restitution = b->m_restitution;
                        infoA.restitution *= restitution;
                        cCollisionPhysics::TrackCollisionImpulse(infoA, *contact);
                        a->CollisionCallBack(contact, infoA);
                    }
                    mobileA->m_linMomentum += infoA.v14;
                    mobileA->m_angMomentum += infoA.v20;
                    mobileA->UpdateVelAndw();
                    a->m_owner->m_State.SetFlag1(0);
                    b->m_owner->m_State.SetFlag1(0);
                }
            }
        }
        if (!appliedImpulse)
            break;
    }
    return count;
}
