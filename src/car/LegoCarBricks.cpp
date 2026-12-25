// Lego Car Bricks.cpp - cLegoCarBrick. PS2 twin Lego Car Bricks.cpp / cLegoCarBrick. Backend base.

#include "LegoCarBricks.h"
#include "PortableMaths.h"
#include "ObjectControlInline.h"   // PS2 calls that constructor for DefaultBrick
#include "RenderObject.h"
#include "Maths.h"   // Vector (override fields are Vectors)
#include "LegoRacer.h" // cLegoRacer::m_i60 (the racer physics group the bricks follow)
#include "LegoCar.h" // cLegoCar::racer (+0x1bc) -- the shield-check chain brick->m_manager->m_car->racer
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include <stdio.h>
#include <string.h>
#include "ShadowInfo.h"      // sShadowInfo::SetDimensions
#include "Renderer.h"        // gpRenderer->UsesShadowVolumes()
#include "Models.h"          // cModel::SetShadowable
#include "CollisionSystem.h" // cCollisionSystem::Delete
#include "UniqueBlocks.h"    // cLegoUniqueBlocks::GetUniqueModel
#include "MemorySystem.h"

cDetachedBricksManager gDetachedBricksManager;   // 0x0056d100

// cDetachedBricksManager::cDetachedBricksManager()  (OG 0x0043eab0, 0xc bytes)
cDetachedBricksManager::cDetachedBricksManager()
{
    Reset();
}

// cDetachedBricksManager::Reset()  (OG 0x0043eac0, 0x15 bytes)
void cDetachedBricksManager::Reset()
{
    m_next = 0;
    memset(m_bricks, 0, sizeof(m_bricks));
}

// cDetachedBricksManager::AddBrick(cLegoCarBrick*)  (OG 0x0043eae0, 0x28 bytes) -- flag the brick that loses
// its slot (bit 4: clean up)
void cDetachedBricksManager::AddBrick(cLegoCarBrick *brick)
{
    if (m_bricks[m_next] != 0)
        m_bricks[m_next]->m_state |= 0x10;
    m_bricks[m_next] = brick;
    m_next = (m_next + 1) & 15;
}

// cDetachedBricksManager::RemoveBrick(cLegoCarBrick*)  (OG 0x0043eb10, 0x27 bytes). The loop never uses its
// index: retail tests the next slot sixteen times.
void cDetachedBricksManager::RemoveBrick(cLegoCarBrick *brick)
{
    for (int i = 0; i < 16; i++) {
        if (m_bricks[m_next] == brick) {
            m_bricks[m_next] = 0;
            return;
        }
    }
}

// cCarBrickManager::cCarBrickManager(sInitCarBrickManager*)  (OG 0x0043eb40, 0x43 bytes; PS2 0x00292300)
cCarBrickManager::cCarBrickManager(sInitCarBrickManager *init)
    : cObject(10, init, 0), m_car(init->car), m_brickSource(init->brickSource), m_carModel(0), _unk6c(0)
{
}

// [inferred] The last brick of a saved car is its chassis. Used in InitialiseObject and ShutDownObject; BrickBuilder.cpp has one too.
static inline sBrickCreationBrick *GetChassis(sBrickCreationWrapper *car)
{
    return &car->m_bricks[car->m_lead - 1];
}

// [inferred] The two corners of a box, whatever way it is turned. The same text as the first half of
// cBoundingBox::CalculateCircular (RenderObject.h), on both platforms.
static inline void GetExtents(const cBoundingBox &box, Vector &low, Vector &high)
{
    low.Set(2147483647.0f, 2147483647.0f, 2147483647.0f);
    high.Set(-2147483647.0f, -2147483647.0f, -2147483647.0f);
    for (int i = 0; i < 8; ++i) {
        low.Min(box.m_corners[i]);
        high.Max(box.m_corners[i]);
    }
}

// [inferred] Both sizes go through it; by reference, by value VC6 orders the code differently.
static inline void Clamp(float &value, float low, float high)
{
    if (value < low)
        value = low;
    else if (value > high)
        value = high;
}

// [inferred] Fit a chassis' shadow to its size. Retail calls Vector::Min 0x0043f1c0 and Max 0x0043f200 from the loop in
// GetExtents, but expands the smaller inlines around it: the loop stands two inline levels deep.
static inline void FitShadow(cModel *model)
{
    Vector low;
    Vector high;
    GetExtents(*model->m_boundingBox, low, high);
    float sizeX = high.x - low.x;
    float sizeZ = high.z - low.z;
    Clamp(sizeX, 2.0f, 5.0f);
    Clamp(sizeZ, 2.0f, 5.0f);
    model->m_shadowInfo->SetDimensions(*model->m_boundingBox, 2.0f - (sizeX - 2.0f) / 3.0f,
                                       1.5f - 0.5f * ((sizeZ - 2.0f) / 3.0f));
}

// cCarBrickManager::InitialiseObject()  (OG 0x0043eb90, 0x622 bytes; PS2 0x00292360, slot 4) -- the last brick of the
// creation is the chassis: its model replaces the car's own and gets a shadow that fits its size. Every other brick
// becomes an object of its own and is attached to the car.
void cCarBrickManager::InitialiseObject()
{
    gDetachedBricksManager.Reset();
    static sInitLegoCarBrick DefaultBrick(
        sInitGeneralMobile(sInitCObject(cObjectControl(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), String24("LegoBrick"), String24("")),
                           sInitMobilePhysics(sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f),
                                                               Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f),
                                                               1.5f, 0.8f, 0),
                                              10.0f, MatDiag(0.1f, 0.1f, 0.1f)),
                           "game data\\objects\\bricks\\square\\1X1 black.MD2"),
        this, 0);

    if (!m_State.flag23) {
        static int BrickID;   // 0x0056d2e8
        m_brickCount = 0;
        cMemorySystem *memory = cMemorySystem::GetMemorySys();
        m_bricks = (cLegoCarBrick **)memory->GetMemoryHigh(m_brickSource->m_lead * sizeof(cLegoCarBrick *),
                                                           "array of GM ptrs for carbricks");
        cLegoCarBrick **brickSlot = m_bricks;
        cLegoUniqueBlocks *blocks = gTheGameManager.m_uniqueBlocks;
        int count = m_brickSource->m_lead;
        for (int i = 0; i < count; i++, brickSlot++) {
            sBrickCreationBrick *placed = &m_brickSource->m_bricks[i];
            if (placed == GetChassis(m_brickSource)) {
                cModel *model = blocks->GetUniqueModel(placed->uniqueId, 0);
                int type;
                char *name = blocks->GetName(placed->uniqueId, type);
                cRenderObject *render = m_car->cObject::m_renderObject;
                int length = strlen(name);
                const char *shadow = 0;
                m_carModel = render->m_model;
                render->m_model = model;

                int start = length;
                while (start >= 0 && name[start] != '\\')
                    start--;
                char file[0x20];
                if (length - start < sizeof(file)) {
                    // The chassis models that get the shadow of a flying car.
                    static const char *HoverChassis[] = {   // 0x005423ac
                        "lom_hover chassis.md2",
                        "lom_hover2 chassis.md2",
                        "lom_hover3 chassis.md2",
                        "arctic surfer.md2"
                    };
                    static int NumHoverChassis = sizeof(HoverChassis) / sizeof(HoverChassis[0]);   // 0x005423bc
                    strcpy(file, name + start + 1);
                    _strlwr(file);
                    int k;
                    for (k = 0; k < NumHoverChassis; k++) {
                        if (strcmp(file, HoverChassis[k]) == 0)
                            break;
                    }
                    if (k < NumHoverChassis)
                        shadow = "game data\\common\\effects\\shadow\\fly_shadow.tga";
                }
                render->SetShadowable(1, shadow, 1);

                FitShadow(model);
            } else {
                DefaultBrick.placement = placed;
                DefaultBrick.manager = this;
                char name[0x18];
                sprintf(name, "LegoBrick%d", BrickID++);
                strcpy(DefaultBrick.name.d, name);
                cLegoCarBrick *brick = new cLegoCarBrick(DefaultBrick);
                *brickSlot = brick;
                brick->cObject::m_State.SetFlag22(1);
                int id = placed->uniqueId;
                cModel *model = blocks->GetUniqueModel(id, 0);
                brick->cObject::m_renderObject->m_model = model;
                if (gpRenderer->UsesShadowVolumes() == 1)
                    model->SetShadowable(1, 0, 1);
                brick->ManageTextureAnimation(1, m_car);
                m_brickCount++;
            }
        }
        m_car->shellManager = new cCarShellManager();
        m_car->shellManager->InitialiseObject(m_car);
    }

    cObject::InitialiseObject();
    m_attachedCount = 0;
    int count = m_brickSource->m_lead;
    cLegoCarBrick **bricks = m_bricks;
    for (int i = 0; i < count; i++, bricks++) {
        if (&m_brickSource->m_bricks[i] != GetChassis(m_brickSource)) {
            cLegoCarBrick *brick = *bricks;
            brick->InitialiseObject();
            brick->m_state = 0;
            AttatchBrickToCar(i, 0.0f);
        }
    }
    m_unk74 = 0;
}

// cLegoCarBrick::InitialiseObject()  (OG 0x0043f920, 0x48 bytes; PS2 0x002937e0, slot 4) -- run the
// cGeneralMobile base init, stamp the brick's state field, then hook this brick's render object (+0x48) into
// the game manager's shield animator. The exact mirror of ShutDownObject below, which unhooks it again
// through the same *(*(f18c+0x58)+0x1bc) chain -- the chain include/LegoCarBricks.h already documents.
//
// SIZE CONFIRMED: `ret` at 0x0043f967, 0x0043f968 onward is `90` padding, so 0x48 is exact.
//
// THE FLAG EDIT IS A BITFIELD STORE: the 8-bit field at bits 13..20 gets 1. PS2 clears the whole field, the PC
// skips bit 13 because the `or` sets it, which is how VC6 stores a constant 1 into a bitfield. Written as a
// hand mask-and-set, the owner chain below got other registers (the old 77.3% "colouring floor").
// The bit-23 test reads the packed word; as a bitfield read it does not match.
void cLegoCarBrick::InitialiseObject()
{
    cGeneralMobile::InitialiseObject();   // cGeneralMobile::InitialiseObject 0x004bced0
    this->cObject::m_State.SetFlags13_20(1);
    if (!this->cObject::m_State.flag23
        && m_manager->m_car->racer->CanHaveShield() == 1)
        gTheGameManager.AddToShieldAnimator(this->cObject::m_renderObject, 0.0f);
}

// cLegoCarBrick::ShutDownObject()  (OG 0x0043f970, 0x33; slot 7) -- if the shield animator is running, unhook
// this brick's render object (+0x48) from it, then run the cGeneralMobile base teardown.
void cLegoCarBrick::ShutDownObject()
{
    if (m_manager->m_car->racer->CanHaveShield() == 1)
        gTheGameManager.RemoveFromShieldAnimator(this->cObject::m_renderObject);
    cGeneralMobile::ShutDownObject();   // cGeneralMobile::ShutDownObject PC 0x004bcef0 / PS2 0x00303760
}

// cLegoCarBrick::GetInitPosition() const  (OG 0x00440060, 7 bytes; PS2 0x00294080) -- return the stored
// init-position pointer at +0x190 (where the brick flies to during assembly).
const Vector *cLegoCarBrick::GetInitPosition() const
{
    return &m_placement->pos;
}

// The 16-byte table element GetInitOrientation hands out: a quaternion as {axis Vector, scalar w}. Modelled
// TU-LOCALLY and uniquely named -- the real `Quaternion` is still only forward-declared in the spine
// (include/Maths.h), and defining it there would touch every TU that includes Maths.h for the sake of one
// function. The constructor alone makes VC6 emit the function-local static's guard byte and the `atexit`
// registration of an empty stub (0x004401d0, a bare ret), so the element has no destructor.
// 2026-12-11: retrying with the real Quaternion(const Vector&, float) folds the axis constants (og=66 vs
// ours=40 insns, no 12-byte Vector temp), so this element type still stands in. TODO: find the dev form.
struct sBrickQuat {
    Vector v;
    float  w;
    sBrickQuat(const Vector &axis, float scalar) : v(axis), w(scalar) {}
};

// cLegoCarBrick::GetInitOrientation() const  (OG 0x00440070, 0x150 bytes; PS2 0x00294090) -- return the
// brick's initial orientation: one of the four 90-degree rotations about Y, selected by the index at
// (this->+0x190)->+0x10 and clamped to entry 0 when out of range. The table is a function-local static
// built on first call (guard byte @0x0056d240 bit 0, table @0x0056d2a8, stride 0x10).
// SIZE INVERSION vs the PS2 twin (337B here, 224B there) is expected and is NOT a wrong twin: MSVC builds
// the table at RUNTIME on first call, where GCC emits it as pre-initialised .data. Do not copy the PS2 body.
// Each entry's three-float axis is assigned as a VALUE (the OG builds it in scratch slots and copies it
// out), while the scalar w is a direct immediate store -- the Vector-value-assignment lever.
// The constant is the five-digit 0.70711f: 0x3f350529 at 0x004400d1, 0x0044013b, 0x00440162 and 0x00440187.
const void *cLegoCarBrick::GetInitOrientation() const
{
    static sBrickQuat orients[4] = {
        sBrickQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),           // identity
        sBrickQuat(Vector(0.0f, 0.70711f, 0.0f), 0.70711f),   // 90 deg about Y
        sBrickQuat(Vector(0.0f, 1.0f, 0.0f), 0.0f),           // 180 deg
        sBrickQuat(Vector(0.0f, 0.70711f, 0.0f), -0.70711f)   // 270 deg
    };

    int i = m_placement->rotation;
    if (i < 0 || i >= 4)
        return &orients[0];
    return &orients[i];
}

// cLegoCarBrick::ClearOverrides()  (OG 0x0043ffe0; PS2 0x00294060) -- clear the position-override Vector
// @+0x194, the flag @+0x1ac, and the orientation-override Vector @+0x1a0.
void cLegoCarBrick::ClearOverrides()
{
    // PS2 store order: both vectors, then the mask (the OG only schedules the mask store earlier).
    m_queuedPos = Vector(0, 0, 0);
    m_queuedVel = Vector(0, 0, 0);
    m_pendingMask = 0;
}

// cLegoCarBrick::cLegoCarBrick(sInitLegoCarBrick&)  (OG 0x0043f870, 0x54 bytes; PS2 0x00293710)
// The base gets the brick's object type 0xb (`push 0xb / call eObjType::eObjType` built in the outgoing
// argument slot) and the record itself; then the manager and placement words from +0xf0/+0xf4, and the
// pending mask and +0x1bc cleared -- the PS2 twin's order. cLegoCarBrick declares no destructor (slot 18 of
// its secondary vtable 0x005314bc is cGeneralMobileFadable's thunk 0x00493440); this ctor is what emits its
// vtables 0x0053150c / 0x005314bc and the slot-11/12 `@88@` thunks 0x004405f0 / 0x00440600.
cLegoCarBrick::cLegoCarBrick(sInitLegoCarBrick &init)
    : cGeneralMobileFadable(0xb, &init),
      m_manager(init.manager), m_placement(init.placement), m_pendingMask(0), _unk1bc(0)
{
}


// cCarBrickManager::ShutDownObject()  (OG 0x0043f250, 0x1d5 bytes; PS2 0x00292d20) -- take the car apart: detach every
// brick but the chassis (the last one) from its shared model and collision shape and shut it down, then, once the
// base teardown has run and the object is up, destroy the shells, the bricks and the brick array.
void cCarBrickManager::ShutDownObject()
{
    int count = m_brickSource->m_lead;
    cLegoCarBrick **bricks = m_bricks;
    int i;
    for (i = count - 1; i >= 0; i--) {
        if (&m_brickSource->m_bricks[i] != GetChassis(m_brickSource)) {
            cLegoCarBrick *brick = bricks[i];
            cRenderObject *render = brick->cObject::m_renderObject;
            cModel *model = render->m_model;
            brick->ManageTextureAnimation(0, m_car);
            if (gpRenderer->UsesShadowVolumes() == 1)
                model->SetShadowable(0, 0, 1);
            cCollisionObject *collision = brick->m_physics->m_collObj;
            if (collision != 0)
                cCollisionSystem::Delete(collision);
            render->m_model = 0;
            brick->ShutDownObject();
        }
    }
    m_car->cObject::m_renderObject->m_model = 0;
    cObject::ShutDownObject();

    if (m_State.flag23) {
        m_car->shellManager->ShutDownObject();
        delete m_car->shellManager;
        m_car->shellManager = 0;
        cLegoCarBrick **brick = &m_bricks[count - 1];
        cLegoUniqueBlocks *blocks = gTheGameManager.m_uniqueBlocks;
        for (i = count - 1; i >= 0; i--, brick--) {
            sBrickCreationBrick *placed = &m_brickSource->m_bricks[i];
            if (placed == GetChassis(m_brickSource)) {
                int id = placed->uniqueId;
                cModel *model = blocks->GetUniqueModel(id, 0);
                model->SetShadowable(0, 0, 1);
                m_car->cObject::m_renderObject->m_model = m_carModel;
            } else {
                int id = placed->uniqueId;
                blocks->GetUniqueModel(id, 0);
                delete *brick;
            }
        }
        cMemorySystem *ms = cMemorySystem::GetMemorySys();
        ms->FreeMemory(m_bricks);
    }
}

// cCarBrickManager::UpdateObject(float)  (OG 0x0043f430, 0x6a bytes; PS2 0x00293020) -- per-frame: for every
// brick currently attaching (bit1), tick its timer down by dt; when it expires, mark it attached (clear bit1,
// set bit0) and play the car's attach-brick sound. Always returns 1.
int cCarBrickManager::UpdateObject(float dt)
{
    int count = m_brickCount;
    cLegoCarBrick **bricks = m_bricks;
    for (int i = 0; i < count; i++) {
        cLegoCarBrick *b = bricks[i];
        if (b->m_state & 2) {
            float t = b->m_timer - dt;
            b->m_timer = t;
            if (t < 0.0f) {
                b->m_state = b->m_state & ~2u | 1;
                m_car->PlayAttatchBrickSound();
            }
        }
    }
    return 1;
}

// cCarBrickManager::DetatchAllBricks(float)  (OG 0x0043f4a0, 0x38 bytes; PS2 0x002930e0) -- detach every brick
// that is neither attaching (bit2) nor already detaching (bit3).
void cCarBrickManager::DetatchAllBricks(float dt)
{
    for (int i = 0; i < m_brickCount; i++) {
        cLegoCarBrick *b = m_bricks[i];
        if ((b->m_state & 4) == 0 && (b->m_state & 8) == 0)
            DetatchBrickFromCar(i, dt);
    }
}

// cCarBrickManager::DetatchNextBrick(float)  (OG 0x0043f4e0, 0x3d bytes; PS2 0x00293180) -- detach the first
// attached brick (bit0) and stop; returns 1 if one was found, 0 otherwise.
int cCarBrickManager::DetatchNextBrick(float dt)
{
    int i = 0;
    if (m_brickCount > 0) {
        cLegoCarBrick **pb = m_bricks;
        do {
            if ((*pb)->m_state & 1) {
                DetatchBrickFromCar(i, dt);
                return 1;
            }
            ++i;
            ++pb;
        } while (i < m_brickCount);
    }
    return 0;
}

// cCarBrickManager::AttatchNextBrick(float)  (OG 0x0043f520, 0x3d bytes; PS2 0x002931e0) -- scanning from the
// end, attach the last brick flagged bit2 and stop; returns 1 if one was found, 0 otherwise.
//
// PS2 twin shape: a down-counting `for` over the 1-based count, indexing m_bricks[i - 1]. (The old do/while
// pointer walk was a 95.8% "scheduling floor"; the plain loop is byte-identical on sp5.)
int cCarBrickManager::AttatchNextBrick(float dt)
{
    for (int i = m_brickCount; i > 0; i--) {
        if (m_bricks[i - 1]->m_state & 4) {
            AttatchBrickToCar(i - 1, dt);
            return 1;
        }
    }
    return 0;
}

#include "GenMobile.h"   // cGeneralMobile::UpdatePhysics (0x004bcf10) -- the base leg

// cLegoCarBrick::UpdatePhysics()  (OG 0x004401e0, 0xcb; PS2 UpdatePhysics__13cLegoCarBrickFv
// 0x294170) -- body-confirmed. Does nothing unless the brick is physically active (bit 2 of the byte
// at +0x1b0). When a pending-update mask is set at +0x1ac, bit 0 latches the queued position
// (+0x194..+0x19c -> +0x154..+0x15c) and bit 1 latches the queued velocity (+0x1a0..+0x1a8 ->
// +0x118..+0x120) while ALSO storing it scaled by the mass at +0x178 into +0x100..+0x108; the mask
// is then cleared. Finally the cGeneralMobile base physics runs.
// Written in the PS2 twin's shape. The two references are what makes VC6 re-read m_pendingMask [unevidenced lever].
int cLegoCarBrick::UpdatePhysics()
{
    if (!(m_state & 4))
        return 0;
    if (m_pendingMask) {
        if (m_pendingMask & 1) {
            Vector &position = m_accumFC;   // +0x154 = cMobilePhysics +0xfc
            position = m_queuedPos;
        }
        if (m_pendingMask & 2) {
            Vector v = m_queuedVel;
            Vector &velocity = m_vel;
            velocity = v;
            v *= m_mass;
            m_linMomentum = v;
        }
        m_pendingMask = 0;
    }
    return cGeneralMobile::UpdatePhysics();
}


#include "Random.h"          // cRandomWrapper -- the LCG is INLINED here, not called
#include "CollisionSystem.h" // cCollisionSystem::EnableCollisions

// cCarBrickManager::DetatchBrickFromCar(int, float)  (OG 0x0043f560, 0x1af; PS2 0x00293240) -- knock brick `idx` off the
// car: it takes the car's velocity and a random push of up to 4000 sideways and 0..8000 upwards, leaves the shell and
// joins the ring of detached bricks. `dt` is not used.
void cCarBrickManager::DetatchBrickFromCar(int idx, float dt)
{
    m_car->PlayDetatchBrickSound();

    cLegoCarBrick *b = m_bricks[idx];
    b->m_state = (b->m_state & ~1) | 4;
    b->m_looseTime = 0.0f;
    cCollisionSystem::EnableCollisions(b->GetCollisionObject());
    cLegoRacer *racer = (cLegoRacer *)m_car->racer;   // [inferred, known only from the bytes (owner OK 24.12.2026)]
    int group = racer->m_i60 + 2;                     // [inferred, known only from the bytes (owner OK 24.12.2026)]
    b->SetPhysicsGroup(group);

    Vector push;
    push.x = cRandomWrapper::GetRandomWrapper()->GetCriticalRandFloat();
    push.x -= 0.5f;   // [inferred, known only from the bytes (owner OK 24.12.2026)]
    push.y = cRandomWrapper::GetRandomWrapper()->GetCriticalRandFloat();
    push.z = cRandomWrapper::GetRandomWrapper()->GetCriticalRandFloat();
    push.z -= 0.5f;   // [inferred, known only from the bytes (owner OK 24.12.2026)]

    b->m_queuedVel = m_car->m_vel;
    b->m_pendingMask |= 2;
    push *= 8000.0f;
    b->m_queuedPos = push;
    b->m_pendingMask |= 1;

    m_car->shellManager->DetachBrick(idx);
    gDetachedBricksManager.AddBrick(b);
    m_attachedCount--;
}

// cCarBrickManager::AttatchBrickToCar(int, float)  (OG 0x0043f710, 0x15a; PS2
// AttatchBrickToCar__16cCarBrickManagerFif @0x00293500, 0x20c) -- the exact inverse of
// DetatchBrickFromCar above: pull the brick back out of the detached ring, kill its independent collision,
// put its render layer back level with the car's, clear the three "I am loose" flag bits, and either snap
// it home immediately (dt == 0) or queue an animated re-attach over dt seconds.
//
// THE HEADER HAD ALREADY ANCHORED IT: include/LegoCarBricks.h carried
// `void AttatchBrickToCar(int idx, float dt); // 0x0043f710 (PS2 0x00293500; declared-only)`, and its only
// caller AttatchNextBrick was already written against that prototype. No header change needed.
//
// SIZE 0x15a RE-DERIVED: `ret 8` at 0x0043f867, then 6 bytes of 90 to the next function at 0x0043f870.
// `ret 8` = TWO stack args, matching `Fif`. NOTE the 513-byte hole holds THREE functions, not one --
// 0x0043f870 (`ret 4`, a ctor installing vtables 0x53150c/0x5314bc) and 0x0043f8d0
// (cGeneralMobileFadable::cGeneralMobileFadable, already declared-only in GenMobile.h) follow it.
//
// FIELD MEANINGS ARE THE MIRROR'S, not guesses: +0x194 queued position, +0x1a0 queued velocity, +0x1ac the
// pending-update mask (bit0 latch position, bit1 latch velocity), +0x1b0 the state flags, +0x1b8 the
// countdown timer -- all four already documented by DetatchBrickFromCar and cLegoCarBrick::UpdatePhysics
// in this file. **The manager's own +0x60 = count / +0x64 = array is independently confirmed here**, which
// is the same pair 17x had to re-derive for SetBricks.
//
// `sub esp,0xc` IS ONE Vector, reused for both queued triples -- the 17x lever, so both are written as
// constructed temporaries rather than six scalar stores.
//
// THE REDUNDANT RE-TEST IS THE OG's, NOT A TRANSCRIPTION SLIP: after `and al,0xf7` clears bit 3, the OG
// tests bit 3 AGAIN (`test al,8`) before ORing in 0x2000000 -- a test that can never be true. Written
// literally so the dead branch survives; "simplifying" it would drop an instruction the OG has.
//
// The tail is the PS2 twin's: plain `m_state &= ~4` then `|= 1` / `|= 2`, compared against a LITERAL 0.0f
// (the old cached `fl` local + g_zero52f2f0 extern cost the whole tail block). The physics group goes through an
// inline setter: the OG finishes that store before it starts the m_state &= ~8 read-modify-write.
void cCarBrickManager::AttatchBrickToCar(int idx, float dt)
{
    cLegoCarBrick *brick = m_bricks[idx];

    gDetachedBricksManager.RemoveBrick(brick);
    cCollisionSystem::DisableCollisions(brick->m_collObj);

    // Physics group back to the racer's own -- DetatchBrickFromCar sets it to the racer's + 2.
    brick->SetPhysicsGroup(((cLegoRacer *)m_car->racer)->m_i60);

    brick->m_state &= ~8;

    brick->m_State.SetFlag1(0);
    brick->m_State.SetSleepingRender(0);
    brick->m_State.SetSleepingUpdate(0);

    brick->ClearOverrides();

    brick->m_state &= 0xfffffffb;
    if (dt == 0.0f) {
        // Snap home now: just mark it attached.
        brick->m_state |= 1;
    } else {
        // Queue an animated re-attach: zero the queued position/velocity, arm both latch bits, start the timer.
        brick->m_queuedPos = Vector(0.0f, 0.0f, 0.0f);
        brick->m_queuedVel = Vector(0.0f, 0.0f, 0.0f);
        brick->m_pendingMask = brick->m_pendingMask | 3;
        brick->m_state |= 2;
        brick->m_timer = dt;
    }

    m_car->shellManager->AttachBrick(idx, brick);
    m_attachedCount = m_attachedCount + 1;
}

#include "EffectsManager.h"
#include "Sparkles.h"
#include <math.h>
// How long a knocked-off brick lies about before it fades, and when it is gone. Retail keeps the two
// side by side at 0x00531458 and works out their difference at run time.
const float cDetachedBricksManager::m_FadeTime = 5.0f;    // 0x00531458
const float cDetachedBricksManager::m_SleepTime = 7.0f;   // 0x0053145c

// cLegoCarBrick::UpdateObject(float)  (OG 0x0043f9b0, 0x5b2; PS2 0x002938d0, slot 6) -- a loose brick fades out after five
// seconds and goes to sleep after seven; any other brick follows its place on the car, with the racer's fade, shield and
// stealth, and circles down on to it with sparkles while it is being attached.
// OPEN: one multiply (degrees to radians) and one zero for the spin axis are scheduled a few instructions away from retail.
int cLegoCarBrick::UpdateObject(float dt)
{
    if (m_state & 4) {
        m_looseTime += dt;
        int hurry = (m_state >> 4) & 1; if (m_looseTime >= cDetachedBricksManager::m_FadeTime) hurry = 1;
        if (hurry) {
            if (m_looseTime < cDetachedBricksManager::m_FadeTime)
                m_looseTime = cDetachedBricksManager::m_FadeTime;
            cCollisionSystem::DisableCollisions(m_collObj);
            float fade = (m_looseTime - cDetachedBricksManager::m_FadeTime) / (cDetachedBricksManager::m_SleepTime - cDetachedBricksManager::m_FadeTime);
            SetFading(0);
            SetFadeAmount(fade);
            this->cObject::m_State.SetFlag1(1);
        }
        int finished = (m_state >> 3) & 1; if (m_looseTime >= cDetachedBricksManager::m_SleepTime) finished = 1;
        if (finished) {
            m_state |= 8;
            m_state &= ~0x10;
            this->cObject::m_State.SetFlag1(1);
            this->cObject::m_State.SetSleepingRender(1);
            this->cObject::m_State.SetSleepingUpdate(1);
            SetFading(1);
            ((cMobilePhysics *)this->cObject::m_physics)->m_a0 = 0;
            cCollisionSystem::DisableCollisions(m_collObj);
        }
        return 1;
    }
    if (m_state & 8)
        return 1;

    static sBrickQuat BrickRots[4] = {
        sBrickQuat(Vector(0.0f, 0.0f, 0.0f), 1.0f),
        sBrickQuat(Vector(0.0f, 0.70711f, 0.0f), 0.70711f),
        sBrickQuat(Vector(0.0f, 1.0f, 0.0f), 0.0f),
        sBrickQuat(Vector(0.0f, 0.70711f, 0.0f), -0.70711f)
    };

    cLegoCar *car = m_manager->m_car;
    cLegoRacer *carRacer = car->racer;
    cMobilePhysics *physics = car->MobilePhysics();
    Vector carPosition = *physics->GetPosition();
    carPosition += carRacer->m_seatOffset;
    Quaternion orientation = *physics->GetQuaternion();
    orientation *= carRacer->m_seatOrient;

    cLegoRacer *racer = m_manager->m_car->racer;
    if (m_state & 1) {
        if (racer != 0) {
            m_fadeAmount = racer->GetFadeAmount();
            if (racer->CanHaveShield() == 1) {
                cRenderObject *render = this->cObject::m_renderObject;
                render->m_forcedMaterial = (short)racer->m_forcedMaterial;
                render->UpdateForcedMaterialFlag();
                this->cObject::m_renderObject->SetForcedTexture((cTextureBlend &)racer->m_forcedTexture);
                this->cObject::m_renderObject->m_flag5 = 1;
                if (racer->m_shieldDuration > 0.0f)
                    gTheGameManager.SetShieldAnimator(this->cObject::m_renderObject, racer->GetShieldStrength());
            }
        }
    } else {
        m_fadeAmount = 0.0f;
        this->cObject::m_renderObject->SetForcedMaterial(-1);
        this->cObject::m_renderObject->m_forcedTexture.m_mapType = -1;
    }
    if (racer != 0) {
        int stealth = racer->m_i80;
        cCamera *fadeCamera = racer->m_fadeCamera;
        if (stealth != 0) {
            m_stealth = 1;
        } else {
            m_fadeCamera = fadeCamera;
            m_stealth = 0;
        }
    }

    Vector position = m_placement->pos;
    Matrix rotation;
    rotation = orientation;
    position *= rotation;
    position += carPosition;
    if (m_placement->rotation != 0)
        orientation *= (const Quaternion &)BrickRots[m_placement->rotation];

    if (m_state & 1) {
        MobilePhysics()->SetPosition(position);
        MobilePhysics()->SetOrientation(orientation);
    } else {
        float time = m_timer;
        Vector offset;
        // The brackets rest on the schedule only; PS2 confirms those of x and z beside it.
        offset.y = (time * 1.5f);
        float degrees = time * 360.0f;
        float angle = degrees * (PI * (1.0f / 180.0f));
        offset.x = time * ((float)Cos(angle) * 1.3f);
        offset.z = time * ((float)Sin(angle) * 1.3f);
        float half = angle * time * 0.5f;
        Quaternion spin(Vector(0.0f, (float)Sin(half), 0.0f), (float)Cos(half));
        position += offset;
        spin *= orientation;
        orientation = spin;
        MobilePhysics()->SetPosition(position);
        MobilePhysics()->SetOrientation(orientation);
        gTheGameManager.m_effectsMgr->sparkles->StartSparkle(position);
    }
    return 1;
}

// ---------------------------------------------------------------------------------------------------
// cLegoCarBrick::PreparePhysics()  (OG 0x0043ffc0, 0x11 bytes; PS2 PreparePhysics__13cLegoCarBrickFv
// 0x00294030) -- DISCOVERED 2026-08-07 by auditing this TU's rows BY ADDRESS: it occupies slot 9 of
// cLegoCarBrick's primary vtable 0x0053150c (anchored by slot 20 = GetObjectSize 0x0043f910, verified to
// occur exactly ONCE in .rdata) and it is the jmp target of the already-banked `@88@` thunk 0x00440600 --
// yet it had NO status.json row at all, and the header declared it without ever defining it.
//
// The whole body: unless the brick is physically active (bit 2 of the BYTE at +0x1b0 -- same test the
// sibling UpdatePhysics uses), return 0; otherwise hand off to the base. The OG's handoff is a TAIL JUMP
// (`jmp 0x004bcf20`), so the base call must be QUALIFIED: cGeneralMobile::PreparePhysics is an implicit
// override of cObject's slot-9 virtual, so an unqualified call through a cGeneralMobile* would dispatch
// VIRTUALLY (`call [eax+24h]`) where the OG jumps direct.
int cLegoCarBrick::PreparePhysics()
{
    if ((m_state & 4) != 0)
        return this->cGeneralMobile::PreparePhysics();
    return 0;
}

// cLegoCarBrick::ManageTextureAnimation(int, cLegoCar*)  (OG 0x004405d0, 0x15; PS2 0x002945b0, 16)
//
// A pure forwarder: hand this brick's render object (+0x48, the same field InitialiseObject and
// ShutDownObject hook into the shield animator) to the CAR's ManageTextureAnimation, which is already
// rowed at 0x00445a80 and declared in LegoCar.h. The argument types come off that callee's declaration,
// not from this call site.
//
// NON-VIRTUAL, EVIDENCED: `references_to` on 0x004405d0 gives TWO sites and BOTH are UNCONDITIONAL_CALL,
// with no DATA reference anywhere -- so the address appears in no vtable. A `virtual` here would have
// invented a slot.
//
// NOTE THE LOAD ORDER: the OG reads `[ecx+0x48]` FIRST, before ecx is reloaded with the callee's `this`
// (the 18i lever -- read the field before the arithmetic that kills its base). Writing the call as one
// expression lets VC6 choose that order for itself.
void cLegoCarBrick::ManageTextureAnimation(int on, cLegoCar *car)
{
    car->ManageTextureAnimation(on, this->cObject::m_renderObject);
}


// Vector::GetLength() const  (OG 0x004403a0, 0x21; PS2 0x00291fc0, 48)
//
// NOT a cLegoCarBrick method -- a Vector method that the PC emits INTO this TU. LR2.MAP line 5151 marks
// it `GetLength__6VectorCFv (func,multidef) found in Minifigs.cpp`: `multidef` is exactly why a second
// copy lands here, and the `C` before the `F` is the const qualifier, so `() const` is ATTESTED rather
// than chosen. The return type is not attested by the map (it demangles parameters only) but is
// evidenced by the body: one value left on the x87 stack after `fsqrt`.
//
// THE OG PRELOADS ALL THREE COMPONENTS BEFORE ANY ARITHMETIC -- `fld [ecx+8]; fld [ecx+4]; fld [ecx]`,
// i.e. z, y, x, the REVERSE of source order -- and then squares them register-to-register (`fld st0;
// fmul st1`, `fld st2; fmul st3; faddp`, `fld st3; fmul st4; faddp`). That hoist is what squaring does:
// each component is read twice, so VC6 keeps it in a register rather than re-loading it.
// (now the header inline in include/Maths.h; this TU emits its COMDAT copy for 0x004402b0's call)

// ---------------------------------------------------------------------------------------------------
// ---------------------------------------------------------------------------------------------------
#include "LegoCollisionEffects.h"   // MakeCollisionDust 0x004403f0 and cBGRA(const cRGBA &) 0x004403d0 come out here

// (sBrickContactParty / sBrickEffectParams were views of cAtomPhysics and sPhysicalSurfaceProps; replaced
// 30.11.2026 by the real types -- MobilePhysics.h.)

// cLegoCarBrick::CollisionEffectCallBack(cCollisionInfo *)  (OG 0x004402b0, 0xea, `ret 4`)
// -- spawn this brick's collision effect at the contact point, then hand it to the shared spawner.
//
// **NOT A MIRROR OF THE SKELETON TWIN (0x00451640), WHICH IS ITSELF ONLY REIMPLEMENTED.** Two real
// differences, both read off the listing rather than assumed:
//   (1) **GetPos is called on bodyA UNCONDITIONALLY.** `mov ecx,[esi+0x28]` at 0x004402be is taken BEFORE
//       the swap test and is what `call [edx+0x14]` at 0x004402d8 consumes. The skeleton twin calls it on
//       whichever party is "mine". Here the swap chooses only the OTHER party, for the slot-0xc call.
//   (2) There is no scripted-event guard at the head.
// Override of cMobilePhysics slot 4, so `this` is the +0x58 subobject: `[ebx-4]` is m_physics. The other
// body fills an sPhysicalSurfaceProps through GetSurfacePropsAtPos (slot 3), whose magnitude and colour
// drive the shared effect spawner.
void cLegoCarBrick::CollisionEffectCallBack(cCollisionInfo *info)
{
    Vector a;

    cAtomPhysics *first = info->bodyA;
    cAtomPhysics *other = info->bodyB;

    a = info->hitPoint;
    Vector *pos = first->GetPosition();
    a.x = a.x + pos->x;
    a.y = a.y + pos->y;
    a.z = a.z + pos->z;

    // **RE-READ, DO NOT REUSE `first`.** The OG fetches bodyA a second time here (`mov edi,[esi+28]`).
    if (info->bodyB == m_physics)
        other = info->bodyA;

    sPhysicalSurfaceProps p;   // inline ctor seeds {1.0f, 0, 0, colour 0, id 0, bits 0/1/0}
    other->GetSurfacePropsAtPos(p, a, 1.0f);

    gpLegoCollisionEffects->MakeCollisionDust(a, info->impulse.GetLength(), p.m_colour, p.m_magnitude);
}

// PC 0x0043ff70. The car body calls this after storing its material override.
void cRenderObject::UpdateForcedMaterialFlag()
{
    if (m_forcedMaterial == -1 && m_forcedTexture.m_mapType == -1)
        m_flags &= ~0x10;
    else
        m_flags |= 0x10;
}


