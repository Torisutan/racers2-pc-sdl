#ifndef LR2_SCRIPTEDEVENTS_H
#define LR2_SCRIPTEDEVENTS_H
#include "LayoutCheck.h"

#include "Maths.h"   // Vector in sInitCinematicEvent
#include "String24.h" // cTextBoxEvent::m_text

// Scripted Events.cpp — the cScriptedEvent Command-pattern hierarchy (~24 event subclasses each with a
// small ctor(sInit&) + tiny virtual Execute()/Stretch). PS2 oracle: Scripted Events.cpp. PC cluster
// ~0x00480400-0x00481200. Base vtable 0x0053335c. Anchored via the cEventList::Keyword* parse handlers
// (Script Parsing.cpp, DONE): each does operator new(size) then the matching event ctor then
// cEventList::__NewEvent (named AddEvent until t1196).
//
// Ctor layout: +0 vptr, +4 event-type id, then packed copies of the sInit blob (init.f4->+8,
// init.f0->+0xc, then own fields from init.f8..). The hierarchy is real C++ (cScriptedEvent below); the
// compiler emits every vptr store. (08.12.2026: the dead F/VPTR_BASE/VPTR macros and the hand vt_ externs
// of the old view model were removed; the vtable addresses are kept as a table further down.)

// f4 is the event's start time: it lands in cScriptedEvent::m_time, which GetNextEventTime and
// cCinematicEvent::Initialise compare/subtract as a float (fld/fcomp).
struct sInitScriptedEvent { int f0; float f4; int f8, fc, f10, f14, f18, f1c, f20, f24, f28; };

// sInitActorLinkEvent -- LR2.MAP names cActorLinkEvent's init record distinctly from sInitScriptedEvent,
// exactly as it does for sInitCinematicEvent below. Same TU ("Scripted Events.cpp") for both, so the
// owner field does NOT separate them here; what does is how the bodies read their argument:
//
//   sInitScriptedEvent&  -> cYesNoEvent / cCameraShakeEvent / cSparkyMenuEvent ctors (56B on PS2, 0x1e on
//                           PC): each reads EXACTLY TWO fields, +0x00 and +0x04, and nothing further.
//   sInitActorLinkEvent& -> cActorLinkEvent ctor (96B on PS2, 0x4d on PC): reads SEVEN fields, +0x00,
//                           +0x04, +0x08, +0x0c, +0x10, +0x14, +0x18.
//
// The oracle's type split lines up with the observed field extent, which corroborates that the split is
// real rather than a demangler quirk. It is NOT proof of the layout: the fields below are only the ones
// the single reader touches, and the struct's true extent past +0x18 is UNATTESTED (no
// sInitActorLinkEvent::sInitActorLinkEvent symbol exists in the map, unlike sInitCinematicEvent's).
// Safe as written because nothing in the tree constructs or aggregate-initialises one -- it is only ever
// taken by reference. TODO: size/extent if a constructor or an allocation site ever turns up.
struct sInitActorLinkEvent {
    int f0, f4, f8, fc;
    Vector offset;   // +0x10 [inferred name] copied whole into cActorLinkEvent::m_offset (OG 12-byte struct copy)
};

struct sBlk6 { int a[6]; };   // 24-byte struct-copy -> REP MOVSD

// sInitCinematicEvent — LR2.MAP names cCinematicEvent's init record distinctly from sInitScriptedEvent,
// and it is genuinely larger (out to +0x48). The first three fields line up with every other event's.
struct cEventList;
struct sInitCinematicEvent {
    // Typed from the writer (cEventList::KeywordCinematic, PS2 0x2dc3f0: atof into +0x10/+0x1c/+0x48, three-float
    // vectors into +0x24/+0x30/+0x3c) and the reader (cCinematicEvent's ctor copies each into the matching
    // sCinematicShot field). Names follow those shot fields [inferred].
    cEventList *owner;                // +0x00  shared with sInitScriptedEvent
    float  time;                      // +0x04
    int    type;                      // +0x08  -> sCinematicShot::type
    int    zoomType;                  // +0x0c  -> zoomType
    float  zoomValue;                 // +0x10  -> zoomValue
    int    object;                    // +0x14  actor slot (< 0xc) or cObject* -> cCinematicEvent::m_objectRef
    int    target;                    // +0x18  same, -> m_targetRef
    float  endTime;                   // +0x1c  -> endTime
    int    mode;                      // +0x20  -> mode
    Vector objPos;                    // +0x24  -> objPos
    Vector objDir;                    // +0x30  -> objDir
    Vector targetOffset;              // +0x3c  -> targetOffset
    float  f38;                       // +0x48  -> sCinematicShot::f38 (default 16.0f)    // 0x00480440 -- LR2.MAP attests `sInitCinematicEvent::sInitCinematicEvent()` in Scripted Events.cpp,
    // bracketed one-to-one between cSoundEvent::Execute and cCinematicEvent::cCinematicEvent. It leaves
    // f0/f4/f10/f20 UNTOUCHED, which is why they are not assigned in the body. Size-neutral (no virtuals);
    // nothing in the tree aggregate-initialises this struct -- it is only ever taken by reference -- so
    // suppressing the implicit default ctor cannot break an existing initialiser.
    sInitCinematicEvent();                        // 0x00480440
};

// The cleared-shot template cCinematicEvent's ctor copies into this+0x10 is the real static member
// cCinematicOperator::m_ClearShot (sCinematicShot, 0x0056fa28; CinematicOperator.h). The former sCineBlk23 /
// cCinematicOperatorStatics view was retired 15.12.2026.

// Event vtables (PC .rdata; compiler-generated ??_7<class>@@6B@, listed for reference only):
//   cScriptedEvent          0x0053335c  base
//   cTextBoxEvent           0x0053337c  (REP MOVSD, +1 tail field)
//   cAnimationEvent         0x0053338c  (REP MOVSD, +2 tail fields)
//   cSoundEvent             0x0053334c  (1 own)
//   cExpressionEvent        0x0053339c  (3 own)
//   cCinematicEvent         0x0053336c  (REP MOVSD template + 3 Vector copies)
//   cActorPositionEvent     0x005333ac (2 own)
//   cActorMotionEvent       0x005333bc  (2 own)
//   cYesNoEvent             0x005333dc  (0 own)
//   cScreenFadeEvent        0x005333ec  (1 own)
//   cCameraShakeEvent       0x005333fc  (0 own)
//   cSpinnerEvent           0x0053340c  (2 own)
//   cMobileMotionEvent      0x0053341c  (5 own)
//   cMobilePositionEvent    0x0053342c (2 own)
//   cJibberEvent            0x0053343c  (1 own)
//   cRenderSleepEvent       0x0053344c  (2 own)
//   cSmokeEvent             0x0053345c  (1 own)
//   cSparkyMenuEvent        0x0053346c  (0 own)
//   cMobileFadeEvent        0x0053347c  (2 own)
//   cActorLinkEvent         0x005333cc  (5 own)


// 0x00554490: was `void *g_npcTextMgr` here, a second symbol on it -- the "jibber sink" IS the NPC-text
// manager, and the jibber flag lands at its +0x6c. Collapsed 2026-07-30.
#include "NPCText.h"   // cNPCTextManager + g_npcTextMgr @0x00554490
#include "EffectsManager.h"   // g_effectsManager @0x0055449c (cEffectsManager*)
#include "Foyer.h"   // cFadeHost / cFader + g_fadeHost @0x005544a0 (fader @+0x58)

// ---- REAL VIRTUAL HIERARCHY since 30.11.2026 (user ruling: hand-written vtable stores are RAW) -----------
// VTABLE READ FROM THE IMAGE: every event table is 4 slots, 0x10 apart -- base 0x0053335c = { _purecall,
// 0x004038d0 `ret`, 0x004038d0 `ret`, 0x00403930 `ret 4` }, cCinematicEvent 0x0053336c = { Execute
// 0x00480540, Initialise 0x004805d0, Shutdown 0x00480800, Stretch 0x00480860 }. The PS2 oracle attests the
// base's own empty cScriptedEvent::Initialise() / Shutdown() / Stretch(float) (8-byte bodies each).
// The base ctor is inlined everywhere (no oracle symbol): its (type, init) signature is ours [inferred].
// The compiler now emits both vptr stores (base, then final) -- PROTOTYPED byte-identical on the 0/1/2/3-own
// field shapes before conversion (scratch proto, 30.11.2026). Members typed float are initialised from the
// int init slot's BITS (`*(float *)&init.fN`): a plain dword copy, which is what the OG does.
struct cEventList;
struct cScriptActor;
struct cSpinner;
struct cSpline;
struct cObject;
struct cGeneralMobile;
struct cScriptedEvent {
    int         m_type;   // +0x04  event-type id
    float       m_time;   // +0x08  init.f4 -- start time on the script clock (fld'd by GetNextEventTime)
    cEventList *m_list;   // +0x0c  init.f0 -- the owning event list
    cScriptedEvent(int type, sInitScriptedEvent &init)
        : m_type(type), m_time(init.f4), m_list((cEventList *)init.f0) {}
    float GetTime() const { return m_time; }       // [inferred], inline in cEventList::PushEvents
    void  SetTime(float time) { m_time = time; }   // [inferred]
    virtual void Execute() = 0;          // slot 0
    virtual void Initialise() {}         // slot 1  (0x004038d0 in the base table)
    virtual void Shutdown() {}           // slot 2  (0x004038d0)
    virtual void Stretch(float s) {}     // slot 3  (0x00403930)
};

struct cTextBoxEvent : cScriptedEvent {          // type 0x2
    int   m_npcType;    // +0x10  -1 -> 0x3d in Execute
    String24 m_text;    // +0x14  the localisation key (24-byte REP MOVSD from init+0xc)
    float m_duration;   // +0x2c  <0 = run until the next text-box event
    cTextBoxEvent(sInitScriptedEvent &init);   // 0x00480880
    void Initialise();                         // 0x004808d0 (PS2 0x2d8d20)  slot 1
    void Execute();                            // 0x004809b0
};
struct cAnimationEvent : cScriptedEvent {        // type 0x3
    cScriptActor *m_actor;     // +0x10
    sBlk6         m_anim;      // +0x14  animation name (String24 by value)
    float         m_duration;  // +0x2c
    float         m_speed;     // +0x30
    cAnimationEvent(sInitScriptedEvent &init);   // 0x004809e0
    void Execute();                              // 0x00480a30
    void Stretch(float s);                       // 0x00480a50
};
struct cSoundEvent : cScriptedEvent {            // type 0x0
    int m_sound;        // +0x10
    cSoundEvent(sInitScriptedEvent &init);       // 0x00480400
    void Execute();                              // 0x00480430
};
struct cExpressionEvent : cScriptedEvent {       // type 0x4
    cScriptActor *m_actor;       // +0x10
    int           m_expression;  // +0x14
    float         m_blend;       // +0x18  SetNextExpression's float; scaled by Stretch
    cExpressionEvent(sInitScriptedEvent &init);  // 0x00480a70
    void Execute();                              // 0x00480ab0
    void Stretch(float s);                       // 0x00480ad0
};
struct cActorLinkEvent : cScriptedEvent {        // type 0x7
    cScriptActor *m_actor;       // +0x10
    void         *m_mobile;      // +0x14  the cMobilePhysics to link to
    Vector        m_offset;      // +0x18  link offset, passed to LinkToMobile
    cActorLinkEvent(sInitActorLinkEvent &init);  // 0x00480ba0
    void Execute();                              // 0x00480bf0
};
struct cActorPositionEvent : cScriptedEvent {    // type 0x5
    cScriptActor *m_actor;       // +0x10
    cDirectionalObj *m_marker;   // +0x14  position @+0x58 / orientation @+0x64 (PS2 twin: SetPosition/SetOrientation of them)
    cActorPositionEvent(sInitScriptedEvent &init);   // 0x00480ae0
    void Execute();                                  // 0x00480b20
};
struct cActorMotionEvent : cScriptedEvent {      // type 0x6
    cScriptActor *m_actor;       // +0x10
    cSpline      *m_spline;      // +0x14
    cActorMotionEvent(sInitScriptedEvent &init);     // 0x00480b50
    void Execute();                                  // 0x00480b90
};
struct cYesNoEvent : cScriptedEvent {            // type 0x8
    cYesNoEvent(sInitScriptedEvent &init);           // 0x00480c10
    void Execute();                                  // 0x00480c40
};
struct cScreenFadeEvent : cScriptedEvent {       // type 0x9
    int m_fade;                  // +0x10
    cScreenFadeEvent(sInitScriptedEvent &init);      // 0x00480c50
    void Execute();                                  // 0x00480c80
};
struct cCameraShakeEvent : cScriptedEvent {      // type 0xa
    cCameraShakeEvent(sInitScriptedEvent &init);     // 0x00480ca0
    void Execute();                                  // 0x00480cd0
};
struct cSpinnerEvent : cScriptedEvent {          // type 0xc
    cSpinner *m_spinner;         // +0x10
    float     m_value;           // +0x14  pushed into the spinner's +0x64
    cSpinnerEvent(sInitScriptedEvent &init);         // 0x00480cf0
    void Execute();                                  // 0x00480d30
};
struct cMobileMotionEvent : cScriptedEvent {     // type 0xe
    int             m_linker;    // +0x10
    cGeneralMobile *m_mobile;    // +0x14
    cSpline        *m_spline;    // +0x18
    int             m_mode;      // +0x1c
    float           m_duration;  // +0x20  divided by Stretch
    cMobileMotionEvent(sInitScriptedEvent &init);    // 0x00480d40
    void Execute();                                  // 0x00480d90
    void Stretch(float f);                           // 0x00480db0
};
struct cMobilePositionEvent : cScriptedEvent {   // type 0xd
    cGeneralMobile  *m_target;   // +0x10  its cMobilePhysics (+0x58) slots 8/9 take the source's pose
    cDirectionalObj *m_source;   // +0x14
    cMobilePositionEvent(sInitScriptedEvent &init);  // 0x00480dc0
    void Execute();                                  // 0x00480e00
};
struct cJibberEvent : cScriptedEvent {           // type 0x11
    int m_jibber;                // +0x10
    cJibberEvent(sInitScriptedEvent &init);          // 0x00480e50
    void Execute();                                  // 0x00480e80
};
struct cRenderSleepEvent : cScriptedEvent {      // type 0x12
    cObject *m_target;           // +0x10  its flag word (+0x08) gets bits 2/3
    int      m_sleep;            // +0x14
    cRenderSleepEvent(sInitScriptedEvent &init);     // 0x00480e90
    void Execute();                                  // 0x00480ed0
};
struct cSmokeEvent : cScriptedEvent {            // type 0xb
    cPositionalObj *m_target;    // +0x10  smoke fires at its +0x58 position
    cSmokeEvent(sInitScriptedEvent &init);           // 0x00480f40
    void Execute();                                  // 0x00480f70
};
struct cSparkyMenuEvent : cScriptedEvent {       // type 0x13
    cSparkyMenuEvent(sInitScriptedEvent &init);      // 0x00480f90
    void Execute();                                  // 0x00480fc0
};
struct cMobileFadeEvent : cScriptedEvent {       // type 0xf
    cObject *m_target;           // +0x10
    int      m_fade;             // +0x14
    cMobileFadeEvent(sInitScriptedEvent &init);      // 0x00480fd0
    void Execute();                                  // 0x00481010
};

// cCinematicEvent — owns two allocated buffers (@+0x5c / +0x58, guarded by own-flags @+0x78 / +0x74) plus
// m_shot.target (cAtomPhysics, @+0x44), deleted through its virtual dtor at slot 18 (byte 0x48). Shutdown
// `delete`s all three (the delete idiom reproduces the OG's doubled null-guards). PS2: Scripted Events.cpp.
#include "CinematicOperator.h"   // sCinematicShot (0x5c) -- the record cCinematicEvent carries at +0x10
// LAYOUT 03.12.2026 (ScriptedEvents.cpp raw cleanup). Type 0x1, vtable 0x0053336c (ctor stores the base then
// this one). +0x10..+0x6b is an sCinematicShot: the ctor seeds it from cCinematicOperator::m_ClearShot
// (23 dwords) and Execute hands &m_shot to cCinematicDirector::SetViewportShot. Names [inferred].
struct cCinematicEvent : cScriptedEvent {
    sCinematicShot m_shot;          // +0x10
    // +0x6c / +0x70: the shot's object / target reference. Below 0xc it is an actor slot of the owning
    // event list (Execute resolves GetActorSkeleton(slot) + 0x58); otherwise a cObject pointer.
    cObject *m_objectRef;           // +0x6c
    cObject *m_targetRef;           // +0x70
    int      m_ownsCameraSpline;    // +0x74  m_shot.cameraSpline made by MakePath (Shutdown deletes it)
    int      m_ownsTarget;          // +0x78  m_shot.target / targetSpline made here (Shutdown deletes them)
    cCinematicEvent(sInitCinematicEvent &init);   // 0x00480480 (PS2 0x002d8680)
    void Initialise();              // 0x004805d0 (PS2 0x2d8920)  slot 1
    void Shutdown();                // 0x00480800 (PS2 0x2d8be0)  slot 2
    void Execute();                 // 0x00480540 (PS2 0x2d8860)  slot 0
    void Stretch(float s);          // 0x00480860 (PS2 Stretch__15cCinematicEventFf, inlined there) slot 3
    int  MakePath(void *obj);       // 0x004807d0 (PS2 MakePath__15cCinematicEventFP7cObject)
    int  MakePhysics(cObject *obj);  // 0x004806f0 (PS2 MakePhysics__15cCinematicEventFP7cObject)
};
LR2_CHECK((unsigned)&((cCinematicEvent *)0)->m_shot == 0x10);
LR2_CHECK((unsigned)&((cCinematicEvent *)0)->m_ownsTarget == 0x78);

// Owned plain buffer deleted by cCinematicEvent::Shutdown [inferred type — only its deletion is observed].
// A user-declared (empty) dtor is what makes VC6 keep `delete`'s own null-check instead of folding it into
// the caller's `if (ptr)` guard, which is what the OG does.
struct cCinematicBuffer { ~cCinematicBuffer() {} };


#endif // LR2_SCRIPTEDEVENTS_H
