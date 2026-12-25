// Mech AI.cpp - cMechAIObject. PS2 twin Mech AI.cpp / cMechAIObject. Anchored by GetObjectSize = `mov eax,0x2e0; ret`
// (unique @0x00459940, single vtable ref -> no ICF fold). GetObjectSize sweep. See [[legoweapons-subsystem]].

#ifndef MECHAI_H
#define MECHAI_H
#include "LayoutCheck.h"

#include "CarAI.h"  // cLegoAIObject

// (the ctor takes the plain sInitCObject: LR2.MAP __ct__13cMechAIObjectFR12sInitCObject)

// The PAL factory at 0x003337f0 constructs cObject, cAIObject, cLegoAIObject and
// cMechAIObject in order. Member names below describe their measured uses.
struct cMechAIObject : cLegoAIObject {
    float m_stateTime;              // +0x2a8  counted down by UpdateObject
    unsigned int m_reset2ac;        // +0x2ac  ResetObject clears this word; its use is unknown
    int m_state;                    // +0x2b0  selects the movement or recovery state
    float m_speed;                  // +0x2b4  length of the mobile velocity
    float m_directionTime;          // +0x2b8  accumulated disagreement in CheckpointTest
    float m_checkpointElapsed;      // +0x2bc  time between CheckpointTest calls
    float m_stuckTime;              // +0x2c0  time spent at the same section and node
    unsigned int m_reset2c4;        // +0x2c4  ResetObject clears this word; its use is unknown
    Vector m_velocityDirection;     // +0x2c8  normalised mobile velocity
    int m_lineDirection;                  // +0x2d4  direction passed to IsPointInFront
    float m_weaponTime;             // +0x2d8  UpdateObject expires the weapon flag
    char _unk2dc[4];

    cMechAIObject(sInitCObject &init);  // 0x00459910 (PS2 __ct__13cMechAIObjectFR12sInitCObject)
    virtual void InitialiseObject();                // 0x00459950 InitialiseObject, folded with Berg
    virtual int UpdateObject(float dt);         // 0x00459ad0 UpdateObject
    virtual void ResetObject();             // 0x004599a0
    virtual int GetObjectSize() { return sizeof(cMechAIObject); }            // 0x00459940
    virtual void StartSequenceInitiated();  // 0x00459ab0
    virtual void PinkMe();                  // 0x0045ae60
    void ExaminePerception();               // 0x0045a740 (PS2 ExaminePerception__13cMechAIObjectFv)
    int  DoObstacleAvoid();                 // 0x0045a8c0 (PS2 0x00332b60)
    int  DoCheckpointInteraction();         // 0x0045ab70 (PS2 0x00332f30)
    void DecideWhereToGo(float dt);         // 0x00459ed0
    void Recovering();                      // 0x0045a4e0 (PS2 0x00332640)
    void CheckpointTest(float dt);          // 0x0045b060, PAL 0x00333580
};
LR2_CHECK(offsetof(cMechAIObject, m_stateTime) == 0x2a8);
LR2_CHECK(offsetof(cMechAIObject, m_lineDirection) == 0x2d4);
LR2_CHECK(sizeof(cMechAIObject) == 0x2e0);

// cRegisterMechAIObject — object-registry factory for cMechAIObject (PS2 cRegisterMechAIObject, Mech AI.cpp).
#include "ClassRegistration.h"
struct cRegisterMechAIObject : cClassRegistration {
    cRegisterMechAIObject() : cClassRegistration((char *)"cMechAIObject") {}
    void *MakeGameObj(int version, void *initData);   // 0x004598e0  new(0x2e0) + cMechAIObject ctor
};

// Registration pointer(s) the link pass calls GetVersionNum (vtable slot 2) through. NAMES ATTESTED:
// LR2.MAP .sdata of this compiland; the PC slot holds the registration object whose ctor registers
// the class named in the comment.
struct cClassRegistration;
extern cClassRegistration *pMechAIObj;   // 0x005435a8  (Mech AI.cpp, "cMechAIObject")

#endif // MECHAI_H
