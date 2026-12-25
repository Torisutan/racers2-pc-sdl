#ifndef LR2_SCRIPTACTOR_H
#define LR2_SCRIPTACTOR_H
#include "LayoutCheck.h"

// Script Actor.cpp — cScriptActor: a script-driven actor (a podium/cutscene character with a skeleton, a
// factory-managed model, and cached face expressions). PS2 oracle: Script Actor.cpp. Fields are reached via
// (char*)this offset casts and discovered per-method. NOTE: the ~cScriptActor dtor lives in Scripted Event
// List.cpp on PS2, but Shutdown + the rest of the class are Script Actor.cpp.
struct cSkeleton;
struct cSpline;   // added 39/40a for StartMotion's PS2-attested parameter type
struct Vector;
struct cMobilePhysics;   // added 40b for LinkToMobile's PS2-attested parameter type
struct Quaternion;   // added 42c for SetOrientation's PS2-attested parameter type
#include "String24.h"
struct cScriptActor {
    // --- layout (02.12.2026). Stride 0x94 = cEventList's actor array (new[] cookie, End/Start/UpdateActors
    // stepping). Offsets from the Script Actor.cpp bodies; names [inferred] from use. ---
    // Empty inline destructor: PS2 __dt__12cScriptActorFv 0x2d6cc0 is the weak (header) copy, and
    // cEventList::ShutDownObject's `delete[] m_actors` frees through the new[] count cookie (PC: arr-4).
    ~cScriptActor() {}
    cScriptActor();                 // 0x0047c060 (PS2 0x2ea350)
    static float m_Speed;           // 0x00572b58  the replay speed cEventList::SetSpeed publishes (LR2.MAP m_Speed__12cScriptActor)
    cSkeleton *m_skeleton;          // +0x00  SetSkeleton; cEventList::GetActorSkeleton
    int   m_actorType;              // +0x04  factory actor id (Initialise NewActor / Shutdown DeleteActor;
                                    //        7/8 = podium actors, StartScript/SetupPodiumActor)
    struct cLegoMiniFig *m_minifig; // +0x08  the skeleton's minifig (cLegoSkeleton::m_minifig @+0x39c; Shutdown reads curHead)
    String24 m_animName;            // +0x0c  InitAnimIntoSlot name
    int   m_faceTexturesRequired;   // +0x24  SetFaceTexturesRequired = 1
    String24 m_queuedName;          // +0x28  SetNextAnim's queued request
    float m_queuedSpeed;            // +0x40  SetNextAnim queued speed
    float m_queuedDuration;         // +0x44  SetNextAnim queued duration
    int   m_anim48;                 // +0x48  Initialise 0
    float m_anim4c;                 // +0x4c  Initialise 0; SetNextAnim queues while it is < 0.4 (fcomp)
    float m_anim50;                 // +0x50
    int   m_anim54;                 // +0x54  Initialise 0
    float m_animSpeed[2];           // +0x58  per-slot play speed (Initialise 1.0f; SetNextAnim [slot])
    float m_manualSpeed0;           // +0x60  SetManualSpeed(0, ..)
    float m_manualSpeed1;           // +0x64  SetManualSpeed(1, ..)
    int   m_expression;             // +0x68  SetNextExpression (Initialise 10)
    float m_expr6c;                 // +0x6c  seconds the expression has been on; SetNextExpression 0
    float m_exprTime;               // +0x70  SetNextExpression t
    int   m_expr74;                 // +0x74  SetNextExpression 0
    float m_expr78;                 // +0x78
    struct cSplineSkeleton *m_splineSkeleton;   // +0x7c  cSplineSkeleton (Initialise new; Shutdown frees)
    int   m_linked;                 // +0x80  LinkToMobile 1 / StartMotion,StopMotion 0
    const cMobilePhysics *m_linkMobile; // +0x84  LinkToMobile
    float m_linkOffset[3];          // +0x88  LinkToMobile (a Vector by value; float[3] because Vector's
                                    //        user ctor would give the class implicit ctor work)
    // impl-0047c090: the OG initialiser (PC 0x0047c090, PS2 cScriptActor::Initialise 0x2ea390, owner
    // compiland Script Actor.cpp). Builds the sInitSplineSkeleton blob on the stack, news the
    // cSplineSkeleton, asks cActorFactory for the model, re-caches the 8 face expressions.
    // thiscall with no arguments (the body ends in a bare `ret`).
    void Initialise();
    void SetSkeleton(cSkeleton *skel);  // 0x0047c260 (PS2 0x2ea660)  store the actor's skeleton pointer @+0
    void SetFaceTexturesRequired();  // 0x0047c270 (PS2 0x2ea670)  flag that this actor needs its face textures (@+0x24=1)
    void Shutdown();          // 0x0047c1f0 (PS2 cScriptActor::Shutdown 0x2ea590)
    void StartScript();       // 0x0047c280 (PS2 cScriptActor::StartScript 0x2ea680)
    void EndScript();         // 0x0047c370 (PS2 cScriptActor::EndScript 0x2ea7f0)
    // Added 40a. Sibling of StopMotion below; PS2 order runs SetNextExpression -> StartMotion -> StopMotion
    // and the PC matches 1:1. Both forward to the cSplineSkeleton sub-object at +0x7c.
    void StartMotion(cSpline *spline);   // 0x0047c900 (PS2 cScriptActor::StartMotion(cSpline*) 0x2eb0b0)
    void StopMotion();        // 0x0047c930 (PS2 cScriptActor::StopMotion 0x2eb0f0)
    // Added 40b. Third of the three functions in the 0xc8 hole after StopMotion; PS2 order runs
    // SetPosition 0x2eb100 -> SetOrientation 0x2eb150 -> LinkToMobile 0x2eb1b0 and the PC hole holds
    // exactly three occupants at 0x0047c940 / 0x0047c970 / 0x0047c9c0. THIS is the one with TWO arguments
    // (`ret 8`), which is what distinguishes it from the other two (both `ret 4`).
    void LinkToMobile(const cMobilePhysics *mob, const Vector &offset);   // 0x0047c9c0 (PS2 0x2eb1b0)
    // Added 42b, and it SETTLES the 31y class-attribution question. include/ScriptedEvents.h declares
    // this address as `cEventTarget::FireActorPos1(void *)`, but **cEventTarget HAS ZERO SYMBOLS IN THE
    // WHOLE ORACLE** -- it is an invented cast-view name -- while LR2.MAP owns Script Actor.cpp entirely
    // with cScriptActor (16 symbols, no other class) and lists SetPosition(const Vector&) 0x2eb100 right
    // after StopMotion 0x2eb0f0, matching the PC order 1:1. `ret 4` confirms the single argument.
    void SetPosition(const Vector &pos);   // 0x0047c940 (PS2 cScriptActor::SetPosition 0x2eb100)
    // Added 42c -- the MIDDLE occupant of the same hole, and the last of its three. Same attestation as
    // SetPosition above: LR2.MAP lists SetOrientation(const Quaternion&) 0x2eb150 between SetPosition
    // 0x2eb100 and LinkToMobile 0x2eb1b0, matching the PC 1:1, and `ret 4` fixes the single argument.
    void SetOrientation(const Quaternion &ori);   // 0x0047c970 (PS2 0x2eb150)
    void Update(float dt);    // 0x0047c3d0 (PS2 cScriptActor::Update 0x2ea8a0)
    void SetupPodiumActor();  // 0x0047ca00 (PS2 cScriptActor::SetupPodiumActor 0x2eb1e0)
    void SetNextExpression(int expr, float t);   // 0x0047c870 (PS2 0x002eafd0)
    void SetNextAnim(struct String24 &name, float speed, float duration);   // 0x0047c780 (PS2 0x2eae70)
};

LR2_CHECK(sizeof(cScriptActor) == 0x94);
LR2_CHECK((unsigned)&((cScriptActor *)0)->m_animName == 0xc);
LR2_CHECK((unsigned)&((cScriptActor *)0)->m_queuedName == 0x28);
LR2_CHECK((unsigned)&((cScriptActor *)0)->m_anim48 == 0x48);
LR2_CHECK((unsigned)&((cScriptActor *)0)->m_splineSkeleton == 0x7c);

#endif // LR2_SCRIPTACTOR_H
