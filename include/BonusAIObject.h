// cBonusAIObject (Bonusgame AI.cpp) — PC reconstruction. Byte-match target.
// PS2 oracle: __vt__14cBonusAIObject. **PC primary vtable 0x00531fd4. Object size 0x2b4.**
//
// ⛔⛔ CORRECTED AT t1233: THIS CLASS'S VTABLE IS 0x00531fd4, NOT 0x005302fc.
// ------------------------------------------------------------------------
// The header used to say "HOW LOCATED (PC): the unique GetObjectSize leaf `mov eax,0x2b4; ret`
// @0x0041c3f0 (only such leaf in image); its vtable 0x005302fc gives the cluster slot0 ??_G
// 0x0041c400 / slot4 InitialiseObject 0x0041c430 / slot7 ShutDownObject 0x0041c4d0 / slot20
// GetObjectSize 0x0041c3f0 (a second size-0x2b4 sibling vtable 0x00531fd8 ICF-shares the slot-20
// leaf)."  **That parenthesis was the refutation, sitting inside the claim it refutes.** A leaf
// reachable from two vtables is an ICF FOLD, and a folded leaf is the one address that cannot name
// a class. The fold is real — cMenuManager is also 0x2b4 bytes — but it reaches 0x0041c3f0 at ITS
// slot 20 while this class reaches it at slot 21.
//
// READ AT THE RIGHT BASE, cBonusAIObject's own vtable is 0x00531fd4 and every other slot is its own:
//
//     slot  0  0x00454d40   ~cBonusAIObject [??_G]        slot  6  0x00454eb0  UpdateObject(float)
//     slot  4  0x00455d60   InitialiseObject, folded with cCarAIObject's (PS2 has both)
//     slot  7  0x004a2fe0   (cObject::ShutDownObject      — NOT overridden here)
//     slot 20  0x00454d80   ResetObject                   slot 21  0x0041c3f0  GetObjectSize [FOLD]
//     slot 24  0x00455900   PinkMe
//
// **NOT ONE of 0x0041c310 / 0x0041c400 / 0x0041c420 / 0x0041c430 / 0x0041c4d0 is in it.** Those five
// are cMenuManager's and now live in src/menu/MenuCtor.cpp + include/MenuCtor.h, which carries the
// full evidence (the vtable, an eight-long order-preserving run against LR2.MAP's Menu.cpp .text
// order, and the field layout). Four of them were byte-DONE with green goldens the whole time —
// a golden validates the COMPOSITION of your names, not any one of them.
//
// cBonusAIObject : cLegoAIObject : cAIObject : cObject. Its own cluster is 0x00454c90..0x00455900,
// at the head of Bonusgame AI.cpp's .obj (initialisers 0x00454c10/0x00454c30/0x00454c60 open it).
//
// ⚠ WHAT IS NOT RE-ESTABLISHED HERE: the field layout below was derived from the cMenuManager
// bodies that have now left. Size 0x2b4 still holds (the folded GetObjectSize is genuinely this
// class's too), and ChaseStuff's own field reads (+0x58, +0x70, +0x258, +0x260, +0x284, +0x2b0)
// all fit inside it — but the handles[] array at +0x230 was cMenuManager's evidence, not this
// class's, so it is NOT carried over. Re-derive this layout from cBonusAIObject's own bodies before
// reconstructing any more of it.

#ifndef BONUSAIOBJECT_H
#define BONUSAIOBJECT_H

#include "CarAI.h"   // cLegoAIObject -- the attested base (cBonusAIObject : cLegoAIObject : cAIObject : cObject)

// cBonusAIObject — the bonus-game AI chaser. Size 0x2b4, from the ICF-folded GetObjectSize the
// class reaches at its vtable slot 21.
struct cBonusAIObject : cLegoAIObject {
    int   m_instanceIndex;                   // +0x2a8  ctor: ++BonusAIRefCount
    float m_recoverTime;                     // +0x2ac  [inferred] Recovering adds DeltaTime each tick, PinkMe after 5 s
    float m_retargetTimer;                   // +0x2b0  [inferred] ChaseStuff only retargets once it is <= 0

    static int BonusAIRefCount;              // 0x0056f7c0  name [inferred]; how many exist

    cBonusAIObject(sInitCObject &init);          // 0x00454ce0
    virtual ~cBonusAIObject() { --BonusAIRefCount; }    // deleting destructor 0x00454d40 (PS2 0x002d34f0)

    virtual int  UpdateObject(float dt);     // slot 6   0x00454eb0 (PS2 0x002d2570)
    virtual void InitialiseObject();   // slot 4, 0x00455d60 (folded with cCarAIObject)
    virtual int GetObjectSize() { return sizeof(cBonusAIObject); }   // slot 21  0x0041c3f0 (PS2 0x002d3580)
    virtual void ResetObject();              // slot 20  0x00454d80 (PS2 ResetObject__14cBonusAIObjectFv 0x2d2440)
    virtual void PinkMe();                   // slot 24  0x00455900 (PS2 PinkMe__14cBonusAIObjectFv 0x2d32c0)
    void DecideWhereToGo(float dt);          // 0x00455070 (PS2 DecideWhereToGo__14cBonusAIObjectFf 0x2d27c0)
    void Following(float dt);                // 0x00455610 (PS2 Following__14cBonusAIObjectFf 0x2d2ee0)
    void Recovering();                       // 0x004554e0 (PS2 Recovering__14cBonusAIObjectFv 0x2d2d60)
    void ChaseStuff();                       // 0x004557a0 (PS2 ChaseStuff__14cBonusAIObjectFv 0x2d30d0)
};

#include "ClassRegistration.h"   // cClassRegistration

struct cRegisterBonusAIObject : cClassRegistration {
    cRegisterBonusAIObject() : cClassRegistration("cBonusAIObject") {}   // inlined in the start-up code 0x00454c90
    void *MakeGameObj(int version, void *initData);   // 0x00454cb0 (PS2 0x002d3590)
};
extern cRegisterBonusAIObject RegisterBonusAIObject;   // 0x0056f788 LR2.MAP name, without the g (answer of 24.12)

// Registration pointer(s) the link pass calls GetVersionNum (vtable slot 2) through. NAMES ATTESTED:
// LR2.MAP .sdata of this compiland; the PC slot holds the registration object whose ctor registers
// the class named in the comment.
extern cClassRegistration *pBonusAIObj;   // 0x00543578  (Bonusgame AI.cpp, "cBonusAIObject")

#endif // BONUSAIOBJECT_H
