#ifndef LR2_EVENTLIST_H
#define LR2_EVENTLIST_H
#include "LayoutCheck.h"

#include "Maths.h"    // Vector / Quaternion (the restore pose)
#include "Object.h"   // cObject spine -- the real base teardown (cObject::ShutDownObject 0x004a2fe0)
#include "FileName.h" // sFileName + String24 (sound records, script name)
#include "ScriptObject.h"

// Scripted Event List.cpp — cEventList, the cObject-derived scripted-cinematic event runtime + parser.
// PS2 oracle: Scripted Event List.cpp (LR2.MAP). This is a GOD-OBJECT split across several PC .objs
// (runtime 0x0047f0xx-0x004802xx, parser 0x0047c-0x0047exxx, keyvalue 0x0047cbxx); its methods live in
// different TUs but on ONE class.
//
// SPINE HEADER: previously defined 4x — ScriptedEventList.cpp (runtime methods, raw-offset field access),
// ScriptParsing.cpp (full 0xac0 layout + parser/Keyword methods), and two thin views (BonusGames.h
// IsRunning, ScriptKeyValuePairs.cpp ValueForKey). Unified here as the union. Every name/address is
// LR2.MAP-attested or [inferred] as marked in the owning TU.
struct cLegoRacer;
struct cScriptActor;
struct cSplineLinker;
struct cSoundEffect;

// One SOUND record of the list (8 inline @+0x74, stride 0xa8). Layout read from the ctor 0x0047efa0: per
// record it default-constructs a String24 @+0 (0x004a2170) and an sFileName @+0x18 (0x004a2360) and zeroes
// +0xa0. +0xa4 is the emitter pointer StartSound plays / ShutDownObject stops. Real member types since
// 15.12.2026 (the cEventList ctor now exists and builds them exactly so). Names [inferred].
struct sEventListSound {
    sEventListSound() : loaded(0) {}
    String24  name;                 // +0x00  sound id
    sFileName fileName;             // +0x18  sample file
    cObject *owner;                 // +0x98  KeywordSetSound: the named owner object, else the list itself
    int   hasOwner;                 // +0x9c  KeywordSetSound: owner named (-> sInitSoundEffect flagsD8)
    int   loaded;                   // +0xa0  ctor 0; KeywordSetSound keyword 0x15 sets 1 (-> sInitSoundEffect flagsF0)
    cSoundEffect  *emitter;         // +0xa4  StartSound / ShutDownObject
};

// cEventList derives from cObject (ctor 0x0047efa0 calls cObject::cObject 0x004a2e20 with eObjType(7);
// teardown chains cObject::ShutDownObject; dtor tail-jumps ~cObject). Field layout from that ctor + the
// runtime bodies; names [inferred] from use unless noted.
struct cEventList : cObject {
    int   m_state;                  // +0x058  0 idle, 1 start, 2 playing, 3 yes/no, 4 sparky menu (ctor 0)
    int   m_viewportState;          // +0x05c  cinematic viewport state cached by Activate, restored by DeActivate
    cLegoRacer *m_racer;            // +0x060  racer the list is bound to (Activate)
    int   m_racerMode;              // +0x064  racer->m_cameraMode at Activate (2 = on foot)
    sScriptObject m_trigger;        // +0x068  the trigger object, an int in retail (ctor 0)
    cScriptActor *m_actors;         // +0x06c  actor array (new[]; stride sizeof(cScriptActor) 0x94)
    int   m_numActors;              // +0x070  (ctor 0)
    sEventListSound m_sounds[8];    // +0x074
    int   m_numSounds;              // +0x5b4  (ctor 0)
    struct cScriptedEvent *events[256];              // +0x5b8  event-object pointer array
    int   eventCount;               // +0x9b8  number of events collected (ctor 0)
    int   m_eventCursor;            // +0x9bc  next event to fire
    float m_endTime;                // +0x9c0  default event time / position limit (ctor 0)
    float m_clock;                  // +0x9c4  script clock
    int   m_skipEnabled;            // +0x9c8  skip button honoured (ctor 1)
    int   m_fadeOnEnd;              // +0x9cc  DeActivate fades when set (ctor 1)
    int   m_skipArmed;              // +0x9d0  skip edge detector (latched while released)
    // +0x9d4/+0x9e4: two directional markers (position @+0x58, orientation @+0x64) ProcessStateActive 0x0047f4b0
    // moves the racer (+0x9d4) and its vehicle mobile (+0x9e4) to when the pre-roll ends. Names [inferred].
    struct cDirectionalObj *m_racerStart;    // +0x9d4
    Vector m_racerStartDir;         // +0x9d8  [inferred] KeywordGlobal: m_racerStart's orientation, matrix column 2 (forward)
    struct cDirectionalObj *m_mobileStart;   // +0x9e4
    int   m_cutScene;               // +0x9e8  list runs as a cut-scene (ctor 0)
    int   m_restoreRacer;           // +0x9ec  DeActivate puts the racer back to its mode (ctor 0)
    int   m_restoreCamera;          // +0x9f0  DeActivate restores the two camera targets (ctor 0)
    // The racer pose DeActivate restores through cLegoRacer::SetPosition (slot 23, const Vector&) and
    // SetOrientation (slot 24, const Quaternion&) -- the slot signatures type both (was float[3] x2 + pad).
    Vector     m_restorePos;        // +0x9f4  [name inferred]
    Quaternion m_restoreQuat;       // +0xa00  [name inferred]
    int   m_ffState;                // +0xa10  fast-forward: 0 idle, 1 holding, 2 fast-forwarding
    float m_speed;                  // +0xa14  replay speed (SetSpeed)
    float m_ffTimer;                // +0xa18  fast-forward hold/ramp timer
    cSplineLinker *m_linkers[2];    // +0xa1c
    float m_linkerSpeed[2];         // +0xa24  per-linker base speed (StartSplineLinker)
    // +0xa2c yes/no scratch. Both writers (the ctor 0x0047efa0 and EnterYesNoState 0x00480060) clear it
    // HIGH INDEX FIRST, and the ctor does so in the member-construction phase (before the +0xa40 copy), so it
    // is a member with its own clearing ctor. [type name inferred]
    struct sYesNoScratch {
        sYesNoScratch() { Clear(); }
        void Clear() { v[0] = v[1] = v[2] = v[3] = 0; }   // [inferred], both writers expand it
        int &operator[](int i) { return v[i]; }
        int v[4];
    } m_yesNo;
    int   m_finish;                 // +0xa3c  how the list ended: 1 skipped, 2 yes, 3 no
    sFileName scriptName;           // +0xa40  script file name (copied from the ctor's argument: rep movsd)
    String24 m_name;                // +0xac0  list name (ctor "noname"; GetEventList key)
    int   m_continuationScript;     // +0xad8  (ctor 0) story continuation-script id; cScriptTrigger::Activate asks the story manager to play it [name inferred]
    int   m_jumpPoint;              // +0xadc  pending jump-point world (Activate diverts to the foyer)

    // --- class statics: NAMES ATTESTED by LR2.MAP (Scripted Event List.cpp); PC addresses by use ---
    static cEventList *m_pListsLoaded[64]; // 0x00572e1c  loaded-list stack (PS2 0x004835c0, 256 B)
    static int   m_numLoaded;              // 0x00572f80  live entries in m_pListsLoaded (PS2 0x003a2b48)
    static int   m_bAnyScriptActive;       // 0x00572f94  Activate 1 / DeActivate 0 (PS2 0x003a2b5c = gp-0x6614,
                                           //             written at the same point of PS2 DeActivate 0x2d79a0)
    // Parser state (PS2 .sbss/.bss order m_numLoaded, m_pBuffer, m_pCurrent, m_pEnd, m_TimeStamp,
    // m_bAnyScriptActive == PC 0x572f80..0x572f94 dword for dword; m_Keyword right after the list array).
    static char *m_pBuffer;                // 0x00572f84  whole script file (Build allocates/frees)
    static char *m_pCurrent;               // 0x00572f88  read cursor
    static char *m_pEnd;                   // 0x00572f8c  end of buffer
    static float m_TimeStamp;              // 0x00572f90  current event time (KeywordTime fstp; float is copied by dword moves)
    static char  m_Keyword[0x40];          // 0x00572f28  current token (PS2 0x004836c0, 64 B; ValueForKey's strcmp key)

    // --- runtime (Scripted Event List.cpp) ---
    int   IsRunning() const;                 // 0x004801c0 (PS2 0x2d83a0)
    struct cSkeleton *GetActorSkeleton(int actor) const; // 0x004801a0 (PS2 0x2d8310)
    cObject *GetTriggerObject() const;   // 0x004801e0 (PS2 0x2d8390)
    int   HasValidTriggerObject() const;     // 0x00480200 (PS2 0x2d83e0)
    void  StartSound(int actor) const;       // 0x0047fe40 (PS2 0x2d7ed0)
    void  Start();                           // 0x0047fd10 (PS2 0x2d7ca0)
    void  End();                             // 0x0047fda0 (PS2 0x2d7d90)
    void  SetSpeed(float speed);             // 0x0047ff90 (PS2 0x2d8080) -- BYTE-MATCHED 2026-07-31
    void  ProcessFastForward(float &dt);     // 0x0047fe60 (PS2 0x2d7f00) press-and-hold FF state machine
    void  EnterYesNoState();                 // 0x00480060 (PS2 0x2d8190)
    void  EnterSparkyMenuState();            // 0x004800f0 (PS2 0x2d8240)
    void  UpdateActors(float dt);            // 0x0047fe00 (PS2 0x2d7e60)
    void  ExecutePendingEvents();            // 0x0047f6e0 (PS2 0x2d7250)
    void  FlushPositionEvents();             // 0x0047f730 (PS2 INLINED; address-less LR2.MAP symbol
                                             // FlushPositionEvents__10cEventListFv)
    int   ProcessStateSparkyMenu(float dt);  // 0x0047f6a0 (PS2 0x2d71d0)
    int   ProcessStateYesNo(float dt);       // 0x0047f630 (PS2 0x2d7140)
    int   ProcessStateActive(float dt);      // 0x0047f4b0 (PS2 0x2d6f50) [FP]
    int   UpdateObject(float dt);            // 0x0047f420 (PS2 0x2d6ea0)
    void  DeActivate();                      // 0x0047fb70 (PS2 0x2d79a0)
    void  Activate(cLegoRacer *racer, int a);// 0x0047fa00 (PS2 Activate__10cEventListFP10cLegoRaceri)
    // 0x00480140 -- start/stop spline linker `idx` (@+0xa1c/+0xa20): v!=0 stores v (@+0xa24/+0xa28) and
    // starts it scaled by the replay speed (+0xa14); v==0 stops it. (cGeneralMobile/cSpline fwd-declared below.)
    void  StartSplineLinker(int idx, struct cGeneralMobile *mobile, struct cSpline *spline, int a, float v);  // 0x00480140
    static cEventList *GetEventList(const char *name);  // 0x0047f990 (PS2 0x2d76c0)
    // Layout-neutral static declarations (same kind as GetEventList above -- no vptr, no members added).
    static void Destroy(struct sFileName &name);        // 0x0047f910 (Destroy__10cEventListFR9sFileName)
    static cEventList *Create(struct sFileName &name);  // 0x0047f820 (Create__10cEventListFR9sFileName)
    void  InitialiseObject();                // 0x0047f0b0 (PS2 0x2d6890) actors, linkers, Build, event start-up
    void  ShutDownObject();                  // 0x0047f330 (PS2 0x2d6d10) teardown: base + actor/event/sound/linker frees
    cEventList(sFileName &name);             // 0x0047efa0 (PS2 0x2d66a0)
    virtual ~cEventList();                   // 0x0047f0a0, scalar deleting destructor 0x0047f080

    // --- parser (Script Parsing.cpp / Script Key Value Pairs.cpp) ---
    int  ValueForKey(int category);          // 0x0047cb60 (PS2 0x2dde30; def in ScriptKeyValuePairs.cpp)
    // Token helpers. The PS2 build inlines them; LR2.MAP lists them as unused code of Script Parsing.cpp in the order
    // __NewEvent, GetSecondaryKeyword, GetObject, GetFloat, GetInt, GetValue, GetVector, GetActor, which is retail's.
    int  GetSecondaryKeyword();              // 0x0047cee0  next token is not "$end"
    cObject *GetObject(int category);        // 0x0047cf50  read a token, resolve it to the named object
    sScriptObject GetObjectOrActor();
    int  GetValue(int category);             // 0x0047d000
    int  GetInt();                           // 0x0047cfd0
    float GetFloat();                        // 0x0047cfa0
    void GetVector(struct Vector &out);      // 0x0047d040
    int  GetActor();                         // 0x0047d070
    float GetNextEventTime(float t, int type) const; // 0x0047d0b0 (PS2 0x2dbdb0) scan events for first of `type` past `t`
    void  PushEvents(float from, float by);           // 0x00480210 (PS2 0x2d83f0)
    void  StretchEvents(float start, float oldEnd, float newEnd);  // 0x00480270 (PS2 0x2d8470) [declared-only]
    int   FindEventWithTime(float time);              // 0x00480300 (PS2 0x2d8570)
    void __NewEvent(struct cScriptedEvent *ev);                 // 0x0047ccd0 (LR2.MAP, unused; takes a cScriptedEvent *)
    void KeywordYesNo();                     // FUN_0047dcf0 (PS2 0x2DD590)
    void KeywordSparkyMenu();                // FUN_0047e0e0 (PS2 0x2DDDC0)
    void KeywordJibber();                    // FUN_0047e020 (PS2 0x2DDC40)
    void KeywordEffect();                    // FUN_0047dd40 (PS2 0x2DD600)
    void KeywordFade();                      // FUN_0047dd70 (PS2 0x2DD6A0)
    void KeywordShake();                     // FUN_0047ddd0 (PS2 0x2DD740)
    void KeywordSmoke();                     // FUN_0047de20 (PS2 0x2DD7B0)
    void KeywordSpinner();                   // FUN_0047de80 (PS2 0x2DD860)
    void KeywordRenderSleep();               // FUN_0047e080 (PS2 0x2DDCE0)
    void KeywordTime();                      // FUN_0047dce0 (PS2 0x2DD540)
    void KeywordSubtitle();                  // FUN_0047dc30 (PS2 0x2DD400)
    void KeywordSound();                     // FUN_0047db60 (PS2 0x2DD2F0)
    void KeywordGlobal();                    // FUN_0047d650 (PS2 0x2DCA20)
    void KeywordSetSound();                  // FUN_0047d8e0 (PS2 0x2DCF70)
    void KeywordActor();                     // FUN_0047d100 (PS2 0x2DBE30)
    void KeywordCinematic();                 // FUN_0047d420 (PS2 0x2DC3F0)
    void KeywordMobile();                    // FUN_0047dee0 (PS2 0x2DD940)
    void Barf();                             // empty: 0x00479030 (PS2 0x2DBE20)
    void Build();                            // FUN_0047cd00 (PS2 0x2DBAE0) — the parse driver
    // Attested by LR2.MAP; no PC body of its own is identified (empty or folded, or not located). Return types [inferred].
};

// Compile-time layout checks (VC6-safe negative-array form). sizeof 0xae0 = Create's `push 2784`.
LR2_CHECK(sizeof(sEventListSound) == 0xa8);
LR2_CHECK(sizeof(cEventList) == 0xae4);

#endif // LR2_EVENTLIST_H
