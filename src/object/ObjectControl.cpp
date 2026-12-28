#include "Renderer.h"   // cRenderer::UpdateResources 0x004c0910 + gpRenderer
#include "MemorySystem.h"   // cMemorySystem::GetMemorySys()->GetMemoryHigh / FreeMemory (list realloc)
#include "MathsConstants.h"

// ObjectControl.cpp — cObject (engine object base) + cLayerMask (collision-layer bitset).
// PS2 twin: Object Control.cpp (LR2.MAP). PC cObject cluster anchored HIGH by vtable 0x535240
// (= cObject::__vt): FUN_004a2f10 sets DAT_005499b8 = cObject::ObjectsNeedOccluding (map sdata),
// with render-obj@+0x54 / physics@+0x48 / occlusion layout. cLayerMask methods are co-located
// (map: cLayerMask::IsLayerOn @0x217210 0x48, FlipLayer @0x217260 0x48, both Object Control.cpp).
// Fields via offset from `this`; names derived from LR2.MAP + behavior. Backend: TBD (sweep).

// A 3-float world position and a 4-float orientation quaternion. Only ever passed by const-ref here
// (a single pointer per arg), so opaque forward-decls suffice for the byte-match.
struct Vector;       // 3 floats (position)
struct Quaternion;   // 4 floats (orientation)

// cRenderObject sub-object (Render Object.cpp); its render-side setters are declared-only.
#include "RenderObject.h"   // cRenderObject spine (SetFading/SetPosition/SetOrientation + dtors)
#include "Models.h"         // cModel::m_collShell (+0x40) -- InitialiseObject's collision registration

// EnsureHeirarchyOrder()s failure text. Ours was TRUNCATED: "failed to find the parent object" is only a
// PREFIX of the image entry -- the whole-image NUL-terminated count of the short form is 0 (it
// matches only as a substring), while "failed to find the parent object in the list!" counts 1 at
// 0x00549a04, pushed at 0x004a3441.

// cPhysics sub-object (@cObject+0x54). ValidatePhysicalAndCollidables calls its vtable[0] with 0 (a
// collidable/active query) and reads a flag @+0x08. NOTE: `IsActive` is a DESCRIPTIVE local name for the
// vtable slot -- it has no standalone PS2 symbol (a bare vcall); the class/field offsets are PC-verified.
struct cAtomPhysics;   // opaque physics body (the parent's cPhysics, passed as cAtomPhysics* on PS2)


struct cLayerMask;                       // defined near the end of this TU
#include "InitCObject.h"                 // sInitCObject -- object spawn descriptor (cObject ctor param)
// Fixed 24-byte name buffer (PS2 String24). Its default ctor is out-of-line (FUN_004a2170); modelled via a
// thiscall helper so the ctor call sites reproduce `mov ecx,buf; call`.
#include "String24.h"   // 24-byte fixed name buffer (spine value type)
#include "ControlInterface.h"   // cControlInterface spine (singleton @0x0054a330)
struct String24Init { void Construct(); };   // FUN_004a2170 (String24::String24()); in-place ctor helper

#include "Object.h"   // the spine cObject (this TU is its owner)
#include "MobilePhysics.h"   // cAtomPhysics (m_physics) / cMobilePhysics (parent linking)
#include "CollisionSystem.h"   // cCollisionSystem::Add / Delete / EnableCollisions


#include "TerrainOcclusion.h"   // cOcclusionDeterminer -- the arg type and the 0x004d3fc0 callee
#include "GameControl.h"

// cObject::LinkToOcclusion(cOcclusionDeterminer*)  (OG 0x004a30e0, 0x35 bytes; PS2 0x00216540, 0x4C)
// -- register this object with the terrain occlusion determiner. Bails out unless the render object at
// +0x48 and its model exist, cache the model's radius into +0x50 and ask the determiner for this object's
// occlusion link (GetOcclusionLink 0x004d40a0, PS2 0x0030dc60) at the render object's position. The cached
// radius is what cGeneralMobile::RelinkToOcclusion (0x004bcf30) later re-sends.
void cObject::LinkToOcclusion(cOcclusionDeterminer *det)
{
    if (m_renderObject != 0 && m_renderObject->m_model != 0) {
        m_occlRadius = m_renderObject->m_model->GetRadius();
        det->GetOcclusionLink(m_renderObject->m_position, m_occlRadius, m_occlusionLink);
    }
}

// cObject::LinkToParent(cObject*, int)  (OG FUN_004a3040, 0x43 bytes; PS2 0x216420) -- attach this object to
// `parent`. If this has an active physics body (IsActive(0)) and the parent has one too, chain the physics
// (LinkToParentPhysics); set the parent link (+0x40); and unless `flag` suppresses it, fire the object's
// own post-link notify (vtable slot 2).
void cObject::LinkToParent(cObject *parent, int flag)
{
    if (m_physics != 0) {
        if (m_physics->IsMobile(0) != 0 && parent->m_physics != 0)
            ((cMobilePhysics *)m_physics)->LinkToParentPhysics(parent->m_physics, flag);
    }
    m_objParent = parent;
    if (flag == 0)
        YouveBeenLinked();   // slot 2: post-link notify
}

// cObject::UnlinkFromParent(int)  (OG FUN_004a3090, 0x43 bytes; PS2 0x2164b0) -- detach this object from its
// parent. If this has an active physics body and the parent has one, detach the physics
// (UnlinkFromParentPhysics); clear the parent link (+0x40 = 0); and unless `flag` suppresses it, fire the
// object's own post-unlink notify (vtable slot 3).
void cObject::UnlinkFromParent(int flag)
{
    if (m_physics != 0) {
        if (m_physics->IsMobile(0) != 0 && m_objParent->m_physics != 0)
            ((cMobilePhysics *)m_physics)->UnlinkFromParentPhysics(flag);
    }
    m_objParent = 0;
    if (flag == 0)
        YouveBeenUnlinked();   // slot 3: post-unlink notify
}


// cObject::ShutDownObject()  (OG FUN_004a2fe0, 0x30 bytes; PS2 0x216380) -- if this object has both a render
// object (+0x48) and a physics body (+0x54), and the render object is armed (+0x08 != 0), release the physics
// body's collision object (+0x08) through the collision system.
void cObject::ShutDownObject()
{
    if (m_renderObject != 0 && m_physics != 0 && m_renderObject->m_model != 0) {
        cCollisionObject *collisionObj = m_physics->m_collObj;
        if (collisionObj != 0)
            cCollisionSystem::Delete(collisionObj);
    }
}


#include "CollisionSystem.h"   // cCollisionSystem::Enable/DisableCollisions @0x004b9850/0x004b9830


// cObject::InitialiseObject()  (OG FUN_004a2f10, 0xcc bytes; PS2 0x216220) -- bring an object online. Arm the
// occlusion pass; sync the packed order words (+0x08/+0x0c) per the "already-initialised" bit23; run the
// physics per-init hook; if the object has a render shell and a physics body, register a collision object with
// the collision system and, once armed, enable it and push its position; clear the parent link and, if the
// object names a parent (+0x28), find & link to it; finally set the initialised bit23 (and clear the transient
// bit0). `bVar1` (whether this is a fresh init vs a restore) gates the collision-object creation.
void cObject::InitialiseObject()
{
    cObject::ObjectsNeedOccluding = 1;
    int bVar1 = 1;
    if (m_State.flag23) {
        bVar1 = 0;
        m_State = BackupState;
    } else {
        BackupState = m_State;
    }
    if (m_physics != 0)
        m_physics->StoreOldPQ();   // cAtomPhysics slot 16
    cModel *model;
    if (m_renderObject != 0 && m_physics != 0 && (model = m_renderObject->m_model) != 0) {
        if (bVar1) {
            cCollisionObject *collisionObj = (cCollisionObject *)cCollisionSystem::Add(model->m_collShell, m_physics);
            m_physics->m_collObj = collisionObj;
        }
        if (model->m_collShell != 0) {
            cCollisionSystem::EnableCollisions(m_physics->m_collObj);
            UpdateCollObjectPosition();
        }
    }
    m_objParent = 0;
    if (m_objParent == 0 && m_objParentName.d[0] != 0) {
        cObject *parent = cObject::GetcObject(m_objParentName, 1, 0);
        LinkToParent(parent, 0);
    }
    m_State.flag23 = 1;
    m_State.SetActive(0);
}


// cObject::SetFading(int)  (OG 0x004a3120, 0x14 bytes) — forward to the render object if present.
// The object's own `this` is only used to fetch renderObj (dead-this forwarder). PS2 twin 0x216590.
void cObject::SetFading(int fade)
{
    if (m_renderObject != 0)
        m_renderObject->SetFading(fade);
}

// cObject::StoreSubFrameState(const Vector&, const Quaternion&)  (OG FUN_004a3010, 0x21 bytes; PS2 0x2163e0;
// cObject vtable slot 1) -- push this frame's interpolated pose down into the render object: set its position
// (Vector) then its orientation (Quaternion). No null-guard on renderObj (the OG assumes it is present when
// this virtual is invoked); `this` is saved in esi because both forwards read renderObj (+0x48).
void cObject::StoreSubFrameState(const Vector &pos, const Quaternion &rot)
{
    m_renderObject->SetPosition(pos);
    m_renderObject->SetOrientation(rot);
}

#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem(int) @0x004af2f0 -- the canonical getter

// cObject's scalar deleting destructor ??_GcObject@@UAEPAXI@Z (OG 0x004534e0, 0x1e bytes) is COMPILER-GENERATED
// from the virtual ~cObject() below: run ~cObject(), then operator delete(this) iff bit0 of the hidden flag is
// set. ICF-folded: this single thunk is shared by ~50 vtables (every thin cObject-derived class whose own
// destructor is trivial points its slot 0 here).

// The master object list. The list header object is a Meyers function-static @0x578be8 (guard @0x578bf4)
// with two zeroed dwords; the element array + count + the derived active/collidable lists live in the
// separate file-scope globals below (the engine keeps the list metadata in globals).
#include "ObjectList.h"   // cObjectList spine (master object list; method bodies owned by this TU)

static cObject *StaticObjList[32];   // 0x00578b68
int cObjectList::StaticBuff = 1;   // 0x005499ac
cObject **cObjectList::MainpObjectList = StaticObjList;   // 0x005499b0
int cObjectList::MaxObjects = 32;   // 0x005499b4
int cObject::ObjectsNeedOccluding = 1;   // 0x005499b8
unsigned int cObjectList::NumOfWorldObjects;   // 0x00578bf8
unsigned int cObjectList::NumCollidableObjects;   // 0x00578bfc
unsigned int cObjectList::NumPhysicalObjects;   // 0x00578c00
cObject **cObjectList::MainpPhysicalList;   // 0x00578c04
cObject **cObjectList::MainpCollidableList;   // 0x00578c08
int cObjectList::PhysicalAndCollidablesValid;   // 0x00578c0c

// cObject::~cObject()  (OG 0x004a2ed0, 0x40 bytes) — the ROOT engine-object destructor. The compiler
// re-installs cObject's vtable (0x00535240 @+0) on entry; unless the engine is shutting down (gate +0xc), stop this object's 3D sound via
// the sound interface (slot +0x40); then unlink it from the master object list (GetpObjList() ensures the
// list singleton, RemoveObjectFromList(this) compacts it out). No base call (cObject is the root).
// Placed BEFORE GetpObjList's definition so that call stays out-of-line (matching the OG `call 0x4a2dd0`).
cObject::~cObject()
{
    if (cMemorySystem::GetMemorySys()->field0c == 0) {
        cSoundInterface *snd = cSoundInterface::GetSoundSystem(0);
        if (snd != 0)
            snd->SfxRemoveAllFromObj(this);   // slot 16 (PAL SfxRemoveAllFromObj)
    }
    cObjectList::GetpObjList()->RemoveObjectFromList(this);
}


// GetpObjList()  (OG FUN_004a2dd0) -- the master-list header singleton; the trivial 2-field ctor is
// inlined into the function-static guard; VC6 registers an empty stub (0x004a2e10) for any static with a ctor.
cObjectList *cObjectList::GetpObjList()
{
    static cObjectList TheList;         // 0x00578be8
    return &TheList;
}

// Derived per-frame filter lists (rebuilt by ValidatePhysicalAndCollidables).

// cObjectList::ValidatePhysicalAndCollidables()  (OG FUN_004a34a0, PS2 0x216ac0) -- walk the master list,
// (1) collect objects whose physics is active AND flagged (+0x08) into the collidable list, and (2) collect
// active/collidable objects and a set of object types (3/4/5/6/0xe) into the active list; then mark the
// list caches valid (0x578c0c = 1). Operates on the file-scope globals (dead `this`).
void cObjectList::ValidatePhysicalAndCollidables()
{
    cObjectList::NumPhysicalObjects = 0;
    cObjectList::NumCollidableObjects = 0;
    for (int i = 0; i < (int)cObjectList::NumOfWorldObjects; i++) {
        {
            cObject *obj = cObjectList::MainpObjectList[i];
            int collidable = 0;
            cAtomPhysics *phys = obj->m_physics;
            if (phys != 0) {
                if (phys->IsMobile(0) != 0)
                    collidable = 1;
                if (phys->m_collObj != 0 && collidable) {
                    cObjectList::MainpCollidableList[cObjectList::NumCollidableObjects] = obj;
                    cObjectList::NumCollidableObjects++;
                }
            }
            int type = obj->m_objType >> 8;
            if (collidable || type == 3 || type == 4 || type == 5 || type == 6 || type == 0xe) {
                cObjectList::MainpPhysicalList[cObjectList::NumPhysicalObjects] = obj;
                cObjectList::NumPhysicalObjects++;
            }
        }
    }
    cObjectList::PhysicalAndCollidablesValid = 1;
}

#include "DebugHandling.h"   // Fatal 0x004ab2a0

// App vtable view: canonical cApplication (IsEditor slot 5, GetMaxcObjects slot 25, AllowListRealloc slot 26).
// (The slot-4 render-sub-object hand-off below is a separate C-style cast, not this struct.)
#include "Application.h"
// The control-interface singleton @0x0054a330. TYPED cControlInterface* (include/ControlInterface.h,
// attested class name via the PS2 oracle Control Interface.cpp). It was declared `char *` HERE and
// `cControlInterface *` in GameControl.h / InitEngine.cpp / TimeController.cpp -- SAME NAME, DIFFERENT
// TYPE, which C++ data mangling makes into TWO DISTINCT SYMBOLS, so the shared name was never actually
// shared. `field18` @+0x18 is the net value this TU stored.
//
// ⚠ ITS ONLY USER LEFT AT t1262 (DoNetworkStoreRecall moved to src/network/Networking.cpp, taking a
// copy of this declaration with it). The declaration is KEPT rather than deleted because the comment
// above it is the evidence for the name/type collision, and orphaning that would lose more than the
// dead line costs. An unused `extern` emits nothing.

// cObjectList::DoNetworkStoreRecall [declared-only] -- the body moved to src/network/Networking.cpp
// at t1262. LR2.MAP attests `DoNetworkStoreRecall__11cObjectListFRUi (func,global) found in
// Networking.cpp`, and its PS2 `.text` line shows Networking.cpp contributes that ONE function and
// nothing else. It was filed here BY CLASS; the PC address 0x004e7ae0 was already known to sit in a
// separate .obj from this file's cObjectList cluster. This TU keeps no call to it.

// cObjectList::ReallocList(int)  (OG FUN_004a3170, 0x112 bytes; PS2 0x216630) -- (re)allocate the master
// object list to `count` slots (0 => query the app's default GetMaxcObjects), copy the live objects across,
// free the previous (owned) buffers, then reallocate the parallel physical + collidable filter lists to the
// same capacity and invalidate the caches. `StaticBuff` marks the current buffer as engine-provided/static
// (not freed on realloc); after the first realloc the list is heap-owned (StaticBuff = 0). Runs only when
// there is a buffer to grow (StaticBuff set) or an explicit non-zero count was requested.
// Byte-identical with an indexed copy; each free fetches the memory system before re-reading its list, as PS2 does.
void cObjectList::ReallocList(int count)
{
    if (cObjectList::StaticBuff != 0 || count != 0) {
        if (count == 0)
            count = cApplication::GetApp()->GetMaxcObjects();
        int byteSize = count * (int)sizeof(cObject *);
        cObject **newList = (cObject **)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)byteSize, "Main Object List");
        cObject **src = cObjectList::MainpObjectList;
        for (int i = 0; i < (int)cObjectList::NumOfWorldObjects; i++)
            newList[i] = src[i];
        if (cObjectList::StaticBuff == 0) {
            cMemorySystem *ms = cMemorySystem::GetMemorySys();
            ms->FreeMemory(cObjectList::MainpObjectList);
        }
        cObjectList::StaticBuff = 0;
        cObjectList::MainpObjectList = newList;
        cObjectList::MaxObjects = count;
        if (cObjectList::MainpPhysicalList != 0) {
            cMemorySystem *ms = cMemorySystem::GetMemorySys();
            ms->FreeMemory(cObjectList::MainpPhysicalList);
        }
        if (cObjectList::MainpCollidableList != 0) {
            cMemorySystem *ms = cMemorySystem::GetMemorySys();
            ms->FreeMemory(cObjectList::MainpCollidableList);
        }
        cObjectList::MainpPhysicalList  = (cObject **)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)byteSize, "Main physical List");
        cObjectList::MainpCollidableList = (cObject **)cMemorySystem::GetMemorySys()->GetMemoryHigh((size_t)byteSize, "Main collidable List");
        cObjectList::PhysicalAndCollidablesValid = 0;
    }
}

// cObjectList::AddObjectToList(const cObject*)  (OG FUN_004a3290, 0xb5 bytes; PS2 0x2167b0) -- insert `obj`
// (not const here: the list hands it out for writing) into the master list keeping it sorted by hierarchy order (+0x04). First honour any pending realloc (static
// buffer + gate) and grow the buffer if full (when the app allows it); then find the first slot whose object
// out-ranks `obj`, shift the tail up one, drop `obj` in, and bump the count / invalidate the cache.
void cObjectList::AddObjectToList(cObject *obj)
{
    if (cObjectList::StaticBuff != 0) {
        cMemorySystem::GetMemorySys();
        if (cMemorySystem::MemorySystemOK == 1)
            ReallocList(0);
    }
    if (cObjectList::NumOfWorldObjects >= (unsigned)cObjectList::MaxObjects) {
        // Port: always. Retail asks AllowListRealloc, which says no, and writes past the end of the list.
        ReallocList(cObjectList::MaxObjects + 0x100);
    }
    int i = 0;
    if ((int)cObjectList::NumOfWorldObjects > 0) {
        cObject **p = cObjectList::MainpObjectList;
        do {
            if ((unsigned)(*p)->m_objType > (unsigned)obj->m_objType)
                break;
            i++;
            p++;
        } while (i < (int)cObjectList::NumOfWorldObjects);
    }
    unsigned int n = cObjectList::NumOfWorldObjects;
    while ((int)n > i) {
        cObjectList::MainpObjectList[n] = cObjectList::MainpObjectList[n - 1];
        n--;
    }
    cObjectList::MainpObjectList[i] = obj;
    cObjectList::NumOfWorldObjects++;
    cObjectList::PhysicalAndCollidablesValid = 0;
}

// ReInitialiseAllObjects calls pCollisionSystem slot 6 (+0x18 = 0x004f4c50) = cCollisionSystem::ClearAll, the
// PS2-attested ciCollisionSystem::ClearAll (0x00228200). (cCollisionSysReinit view retired 2026-12-11.)


#include "MobilePhysics.h"   // cMobilePhysics spine (ResetPhysicsValues = FUN_004a6190)
extern void ForceEngineObjectLinking();                  // FUN_004e7080 (Engine Linking.cpp)
extern void ForceGameObjectLinking();                    // FUN_0049a490 (Ensure Objects Linked.cpp)

// cObjectList::InitialiseAllObjects()  (OG 0x004a3580, 0x69 bytes; LR2.MAP, unused) -- the per-frame
// object prepare+relink block. PS2 INLINES this into AppMainLoop (0x217490); the PC compiler out-lined it
// (called by AppMainLoop 0x4a3aa0), so only its name is left there. Grow the list to the
// app default, re-order the hierarchy, arm the physics reset, then for every object flagged (bit0 @+0x08) hand
// its name (m_objName +0x10) to cApplication::DisplayStatus (slot 4, variadic -> __cdecl) and relink the object itself (its own slot 4); finally mark
// the list prepared (field0 = 1) and force engine- then game-side object linking.
void cObjectList::InitialiseAllObjects()
{
    ReallocList(0);
    EnsureHeirarchyOrder();
    cMobilePhysics::ResetPhysicsValues();
    unsigned int i = 0;
    if (i < cObjectList::NumOfWorldObjects) {
        do {
            cObject *obj = cObjectList::MainpObjectList[i];
            if (obj->m_State.active) {
                cApplication::GetApp()->DisplayStatus("%s", obj->m_objName.d);
                obj->InitialiseObject();
            }
            i++;
        } while (i < cObjectList::NumOfWorldObjects);
    }
    m_field0 = 1;
    ForceEngineObjectLinking();
    ForceGameObjectLinking();
}

// cObjectList::ReInitialiseAllObjects()  (OG FUN_004a35f0, 0xc8 bytes; PS2 0x216c20) -- rebuild the object
// list, fire the object-control prepare hook and physics reset, then two passes: (1) for each reinitable
// object, if it is enabled (bit23) but not disabled (bit22) and not already active (bit0), set active (bit0);
// (2) for each active+reinitable object, hand its name (+0x10) to cApplication::DisplayStatus (slot 4, variadic __cdecl) and
// relink it (its own slot 4).
void cObjectList::ReInitialiseAllObjects()
{
    ReallocList(0);
    EnsureHeirarchyOrder();
    pCollisionSystem->ClearAll();
    cMobilePhysics::ResetPhysicsValues();

    int i = 0;
    if ((int)cObjectList::NumOfWorldObjects > 0) {
        do {
            cObject *obj = cObjectList::MainpObjectList[i];
            if (obj->ReInitialisable() != 0) {
                int ok = 1;
                if (obj->m_State.active)
                    ok = 0;
                if (!obj->m_State.flag23)
                    ok = 0;
                if (obj->m_State.flag22)
                    ok = 0;
                if (ok)
                    obj->m_State.SetActive(1);
            }
            i++;
        } while (i < (int)cObjectList::NumOfWorldObjects);
    }

    i = 0;
    if ((int)cObjectList::NumOfWorldObjects > 0) {
        do {
            cObject *obj = cObjectList::MainpObjectList[i];
            if (obj->m_State.active && obj->ReInitialisable() != 0) {
                cApplication::GetApp()->DisplayStatus("%s", obj->m_objName.d);
                obj->InitialiseObject();
            }
            i++;
        } while (i < (int)cObjectList::NumOfWorldObjects);
    }
}

// 0x00549dfc is the cRenderer god-object singleton. This TU's view type is kept (it encodes the slots
// this consumer uses) but reaches the ONE canonical global by cast -- a cast-only view adds no symbol.
struct cRenderer;

// cObjectList::UpdateAllObjects(float)  (OG 0x004a36c0, 0x48 bytes; LR2.MAP, unused) -- the
// per-frame object hook: for every object that is neither hidden (bit2 of flags @+0x08) nor otherwise excluded
// (bit4), run its cObject::UpdateObject(dt) (slot 6) with the physics delta; then flush the render manager
// (@0x549dfc). PS2 INLINES this into AppMainLoop (0x217490). `this`
// (the list) is dead; the loop walks the master-list globals and counts down. The two flag bits are folded into
// one OR'd test to reproduce the OG's single `and/shr/and/or/test` skip check (not two separate branches).
void cObjectList::UpdateAllObjects(float dt)
{
    cObject **p = cObjectList::MainpObjectList;
    // Guard reads the count into a scratch reg (there is no call before the test); the loop counter is copied
    // into a callee-saved reg only inside the branch, since the per-object vcall clobbers the caller-saved regs.
    if (0 < cObjectList::NumOfWorldObjects) {
        unsigned int n = cObjectList::NumOfWorldObjects;
        do {
            cObject *obj = *p;
            if (!obj->m_State.sleepUpdate && !obj->m_State.editorSleepAll)
                obj->UpdateObject(dt);
            p++;
            n--;
        } while (n != 0);
    }
    gpRenderer->UpdateResources();
}


// cObjectList::ShutDownAllObjects()  (OG 0x004a3710, 0x68 bytes; no PS2 body) -- call ShutDownObject (slot 7) on every
// object whose bit 22 of m_State.GetWord() is clear. A shutdown can take objects out of the list; the index then follows the
// object to its new place, or stays where it is if the object itself is gone.
void cObjectList::ShutDownAllObjects()
{
    for (unsigned int i = 0; i < cObjectList::NumOfWorldObjects; i++) {
        unsigned int prevCount = cObjectList::NumOfWorldObjects;
        cObject *obj = cObjectList::MainpObjectList[i];
        if (!obj->m_State.flag22)
            obj->ShutDownObject();
        if (prevCount != cObjectList::NumOfWorldObjects) {
            int removed = (int)(prevCount - cObjectList::NumOfWorldObjects);
            for (int k = 0; k <= removed; k++) {
                if (i - (unsigned int)k < cObjectList::NumOfWorldObjects && cObjectList::MainpObjectList[i - (unsigned int)k] == obj) {
                    i -= (unsigned int)k;
                    break;
                }
            }
        }
    }
}

// cObjectControl — the editor/game object-control state holder. field0 is a byte flag word; bit4 = the
// "editor sleep all" flag. PS2 twin cObjectControl (Object Control.cpp).
#include "ObjectControlWord.h"   // cObjectControl with its constructor

// cObjectControl::GetEditorSleepAll()  (OG FUN_004a3140, 0x10 bytes; PS2 0x2165c0) -- return bit4 of the flags.
unsigned int cObjectControl::GetEditorSleepAll()
{
    return editorSleepAll;
}

// cObjectControl::AdjustStateForGame()  (OG FUN_004a3150, 0x20 bytes; PS2 0x2165d0) -- outside the editor,
// clear the editor-sleep-all flag (bit4).
void cObjectControl::AdjustStateForGame()
{
    if (cApplication::GetApp()->IsEditor() == 0)
        editorSleepAll = 0;
}

// cObjectList::EnsureHeirarchyOrder()  (OG FUN_004a33d0, PS2 0x216970) -- reorder the master list so every
// object with a parent (+0x40) whose order (+0x04) is <= its own is preceded by that parent: skip if the
// parent is already earlier in the list, otherwise find it later and swap it to just before the child
// (re-examining that slot); error if missing ("failed to find the parent object in the list!" @0x00549a04). Then clear the
// cache flag. Confirmed name (PS2 body + string). Counted loops with a found flag, as in the PS2 twin.
void cObjectList::EnsureHeirarchyOrder()
{
    for (int i = 0; i < (int)NumOfWorldObjects; i++) {
        cObject *obj = MainpObjectList[i];
        cObject *parent = obj->m_objParent;
        if (parent && (unsigned)parent->m_objType <= (unsigned)obj->m_objType) {
            int found = 0;
            for (int j = 0; j < i; j++)
                if (MainpObjectList[j] == parent) {
                    found = 1;
                    break;
                }
            if (!found) {
                int k;
                for (k = i + 1; k < (int)NumOfWorldObjects; k++)
                    if (MainpObjectList[k] == parent) {
                        found = 1;
                        break;
                    }
                if (!found)
                    Fatal("failed to find the parent object in the list!");
                MainpObjectList[i] = parent;
                MainpObjectList[k] = obj;
                i--;
            }
        }
    }
    PhysicalAndCollidablesValid = 0;
}

// cObjectList::RemoveObjectFromList(const cObject*)  (OG 0x004a3350, 0x72 bytes) — linear search for
// `obj`, compact the array over the hole, drop the count. Static __stdcall (operates on the file-scope
// list globals).
// Statement shape from the PS2 twin 0x002168f0: two counted loops, the shift with its own index (PS2 keeps
// i in a0 and computes i + 1 into a1, which drives the second loop).
void cObjectList::RemoveObjectFromList(const cObject *obj)
{
    unsigned int i;
    for (i = 0; i < cObjectList::NumOfWorldObjects; i++)
        if (cObjectList::MainpObjectList[i] == obj)
            break;
    for (unsigned int j = i + 1; j < cObjectList::NumOfWorldObjects; j++)
        cObjectList::MainpObjectList[j - 1] = cObjectList::MainpObjectList[j];
    cObjectList::NumOfWorldObjects--;
    cObjectList::PhysicalAndCollidablesValid = 0;
}

#include "LayerMask.h"   // cLayerMask spine (this TU owns IsLayerOn/FlipLayer; defs below)

// cLayerMask::IsLayerOn(unsigned char) — OG FUN_004a3a20. Test-bit form (dodges the movsx floor). Returns
// BOOL as a full-eax int (not `bool`) — callers compare the whole eax (ShutdownGameObjects `cmp eax,[f20]`).
int cLayerMask::IsLayerOn(unsigned char nn) const
{
    int n = nn;
    return (1 << (n % 32) & bits[(unsigned)n >> 5]) != 0;
}

// cLayerMask::FlipLayer(unsigned char) — OG FUN_004a3a60. Toggle bit n.
void cLayerMask::FlipLayer(unsigned char nn)
{
    int n = nn;
    int mask = 1 << (n % 32);
    unsigned int idx = (unsigned)n >> 5;
    unsigned int w = bits[idx];
    bits[idx] = w ^ (unsigned int)mask;
}

// cObjectList::GetcObject(const String24&, int, cLayerMask*)  (OG 0x004a3780, 0x6d bytes; the PS2 build expands it in
// cObject::GetcObject 0x216dc0, LR2.MAP lists the name as unused) --
// find the object whose 24-char name (+0x10) equals `key`; when `layer` is given, also require the object's
// layer (m_State.layer) to be enabled in it. `this` is dead (iterates the master list). String24::operator== is
// inlined on PC (PS2 calls it). The hit goes through a result local + break: per-hit returns lose the OG's
// `xor eax,eax` before the loop test.
cObject *cObjectList::GetcObject(const String24 &key, int /*unused*/, cLayerMask *layer)
{
    cObject *found = 0;
    for (unsigned int i = 0; i < cObjectList::NumOfWorldObjects; i++) {
        cObject *obj = cObjectList::MainpObjectList[i];
        if (obj->m_objName == key && (layer == 0 || layer->IsLayerOn(obj->m_State.layer))) {
            found = obj;
            break;
        }
    }
    return found;
}

// cObject::cObject(eObjType, sInitCObject*, cAtomPhysics*)  (OG FUN_004a2e20, 0xaa bytes; PS2 0x215d50) --
// construct the engine object base: stash the type/order (+0x04), zero the flags (+0x08) and +0x0c, default-
// construct the two String24 name buffers (own name +0x10, parent name +0x28), clear the link fields (parent
// +0x40, render +0x48), set the fade default (+0x50 = 0x4f000000) and physics (+0x54), install the cObject
// vtable, then -- if a spawn descriptor is supplied -- copy its state in (adjusting for game/editor), force the
// "active" bit0, and finally register with the master object list.
// Every member is an initializer (retail stores them before the vtable pointer); the two control words, the name buffers
// and the occlusion link are built by their own constructors.
cObject::cObject(eObjType objType, sInitCObject *init, cAtomPhysics *physics)
    : m_objType(objType.id), m_objParent(0), m_objInit(0), m_renderObject(0), m_occlRadius(2147483648.0f), m_physics(physics)
{
    if (init != 0) {
        m_objInit = init;
        m_State.SetWord((unsigned int)init->ctl);
        m_State.AdjustStateForGame();
        init->ctl = (int)m_State.GetWord();
        m_objName = init->name;
        m_objParentName = init->owner;
    }
    m_State.SetActive(1);
    cObjectList::GetpObjList()->AddObjectToList(this);
}

// cObject::GetcObject(const String24&, int, cLayerMask*)  (OG 0x004a37f0, 0x1c bytes; PS2 0x216dc0) -- the public way to
// look an object up by name. Static: on the PS2 the name is the first argument.
cObject *cObject::GetcObject(const String24 &name, int mode, cLayerMask *layer)
{
    return cObjectList::GetpObjList()->GetcObject(name, mode, layer);
}

// Empty (LR2.MAP); the linker folded it into 0x00479030.
void cObject::DontUnlinkMe()
{
}
