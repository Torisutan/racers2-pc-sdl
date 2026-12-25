// Car Display.cpp -- the cCarDisplay translation unit (PC reconstruction).
// PS2 oracle compiland: Car Display.cpp. Split out of BuilderCommon.cpp at t249: that file held 46
// rows of *Builder Common.cpp* (ending at 0x00463af0) and these 2 of *Car Display.cpp*
// (0x0046a4a0, 0x0046a880) -- a clean tail in ADDRESS space, though the bodies sat mid-file.
// A third row of this compiland, cCarDisplay::Initialise 0x0046a2e0, is IDENTIFIED with no source
// yet; it belongs HERE when implemented, not in BuilderCommon.cpp.
// cCarDisplay comes from the shared include/BuilderCommon.h. Backend base /O2.

#include "BuilderCommon.h"
#include "LegoBricks.h"    // cGeneralStatic (m_wheels) + cLegoBrickObject::Deactivate (0x00403d50)
#include "MemorySystem.h"  // cMemorySystem::GetMemorySys()->FreeMemory (ShutDown stage 3)
#include "MathsConstants.h"
#include "MiniFigConstants.h"


#include "LegoBrickUtils.h"   // cLegoBrickUtils::CreateALegoBrick 0x00403fd0 / DestroyALegoBrick 0x004042a0
#include "InitGeneralStatic.h"   // sInitGeneralStatic (the wheel objects' spawn descriptor)
#include "CarBuilderManager.h"
#include "LegoCar.h"   // gLegoWheelModelFileNames (0x0056d998, Lego Car.cpp)
#include "UniqueBlocks.h"   // cLegoUniqueBlocks (the brick models and the chassis' seat offset)
#include "WheelData.h"      // WheelData (0x00570e08, Car Builder.cpp)
#include "RaceData.h"       // sBrickCreationWrapper

// cCarDisplay::Initialise()  (OG 0x0046a2e0, 0x1b1 bytes; PS2 Initialise__11cCarDisplayFv 0x003213b0) -- take the
// 36-slot brick block from the high heap and fill it with fresh bricks, then build the 9 x 4 wheel grid: one
// row per wheel model (gLegoWheelModelFileNames[row]), four cGeneralStatic objects per row, each initialised
// and flagged (control bit 22) before the next is made.
// The descriptor is the cScrollingMenu::InitIconObjects one (0x004624c0): control 0xe (PS2 builds it with
// cObjectControl(1,1,1,0,0,0,0), which VC6 folds to the immediate), default names, a zero/identity
// sInitAtomPhysics; only the model changes per row (PS2 re-copies the 0x80-byte name at the row head).
void cCarDisplay::Initialise()
{
    m_bricks = (cLegoBrickObject **)cMemorySystem::GetMemorySys()->GetMemoryHigh(36 * sizeof(cLegoBrickObject *),
                                                         "lego brick array in Car Display in car builder");
    for (int i = 0; i < 36; i++)
        m_bricks[i] = cLegoBrickUtils::CreateALegoBrick();

    sInitGeneralStatic init(sInitCObject(0xe),
                            sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f),
                                             0.0f, 0.0f, 0),
                            gLegoWheelModelFileNames[0]);
    for (int row = 0; row < 9; row++) {
        init.modelFile = gLegoWheelModelFileNames[row];
        for (int j = 0; j < 4; j++) {
            m_wheels[row][j] = new cGeneralStatic(9, &init);
            m_wheels[row][j]->InitialiseObject();
            m_wheels[row][j]->m_State.SetFlag22(1);
        }
    }
}

// cCarDisplay::ShutDown()  (OG 0x0046a4a0, 0x5e bytes) -- tear the display down in three stages.
//
// (1) The 36 child objects at +0x10..+0x9c are walked BACKWARDS as a 9x4 nest, not a flat 36 -- the OG
// really does keep two counters (EBP=9 outer, EDI=4 inner) with the pointer decrementing by 4 through
// both. Each child is ShutDownObject()'d (slot 7) and then, if still non-null, deleted via slot 0 with
// the deleting flag set.
// (2) The 36 brick pointers in the block at +0x00 are freed backwards BY BYTE OFFSET (0x8c down to 0,
// `jns` on the sign), and the block base is RE-READ each iteration because DestroyALegoBrick is a call.
// (3) The block itself goes back to the memory system.
void cCarDisplay::ShutDown()
{
    for (int i = 8; i >= 0; i--)
        for (int j = 3; j >= 0; j--) {
            m_wheels[i][j]->ShutDownObject();          // ShutDownObject (slot 7)
            if (m_wheels[i][j] != 0)
                delete m_wheels[i][j];
        }

    for (int k = 35; k >= 0; k--)
        cLegoBrickUtils::DestroyALegoBrick(m_bricks[k]);
    cMemorySystem *mem = cMemorySystem::GetMemorySys();
    mem->FreeMemory(m_bricks);
}


// cCarDisplay::BuildCar(sBrickCreationWrapper *, const Vector &, const Quaternion &, int)  (OG 0x0046a500, 0x37d bytes;
// PS2 0x00321840) -- put the car together from the display's own bricks and wheels, turned by `rot`. `pos` is where the
// middle of the car's underside goes when `centred` is set, otherwise where the chassis' seat offset is measured from.
void cCarDisplay::BuildCar(sBrickCreationWrapper *car, const Vector &pos, const Quaternion &rot, int centred)
{
    Vector origin = pos;
    if (centred) {
        Vector centre = car->m_boundsMin;
        centre.x += car->m_boundsMax.x;
        centre.z += car->m_boundsMax.z;
        centre.x *= 0.5f;
        centre.z *= 0.5f;
        origin.x -= centre.x;
        origin.y -= car->m_boundsMin.y;
        origin.z -= centre.z;
    } else {
        sBrickCreationBrick *chassis = &car->m_bricks[car->m_lead - 1];
        Vector seat = m_blocks->m_blocks[chassis->uniqueId].rot[chassis->rotation].seatOffset;
        origin += seat;
    }

    m_numBricks = car->m_lead;
    sBrickCreationBrick *brick = car->m_bricks;
    for (int i = 0; i < m_numBricks; i++, brick++) {
        cLegoBrickObject *object = m_bricks[i];
        cLegoUniqueBlocks *blocks = m_blocks;
        object->ChangeBrickModel(brick->uniqueId, brick->rotation,
                                 blocks->GetUniqueModel(brick->uniqueId, brick->rotation));
        Vector position = brick->pos;
        Matrix matrix;
        matrix = rot;
        position *= matrix;
        position += origin;
        object->SetPosition(position);
        object->SetOrientation(rot);
        object->Activate();
    }

    int chassisIndex = car->m_f08;
    if (car->m_f04 < 3)
        chassisIndex = 0;
    sWheelData *wheels = &WheelData[chassisIndex];
    for (int row = 0; row < 9; row++)
        for (int j = 0; j < 4; j++)
            m_wheels[row][j]->m_State.SetSleepingRender(1);

    if (wheels->m_kind <= 8) {
        Quaternion flipped(Vector(0.0f, 1.0f, 0.0f), 0.0f);
        flipped *= rot;
        for (int k = 0; k < 4; k++) {
            Vector position;
            wheels->GetWheelOffset(k, position);
            Matrix matrix;
            matrix = rot;
            position *= matrix;
            position += origin;

            cGeneralStatic *wheel = m_wheels[wheels->m_kind][k];
            wheel->SetPosition(position);
            if (k & 1)
                wheel->SetOrientation(rot);
            else
                wheel->SetOrientation(flipped);
            wheel->m_State.SetSleepingRender(0);
        }
    }
}

// cCarDisplay::DestroyCar()  (OG 0x0046a880, 0x5d bytes; PS2 DestroyCar__11cCarDisplayFv 0x00321e00) --
// hide all 36 child display objects (+0x10..+0x9c) by setting their "inactive" flag bit, then deactivate
// every brick currently in the display block (backwards, count at +0x8) and zero the two counters at
// +0x8/+0xc. Called by cCarDisplay::SetNewCar 0x0046a8e0 before a rebuild.
//
// SIZE 0x5d RE-DERIVED AND CONFIRMED: `ret` at 0x0046a8dc, three `90` bytes, next function
// cCarDisplay::SetNewCar at the 16-byte-aligned 0x0046a8e0.
//
// *** THIS ROW WAS TRIAGED OUT ON 2026-08-07 AS A "KNOWN-UNSTEERABLE IDIOM" AND THAT WAS WRONG. ***
// The triage cited the precedent in src/minifigs/Minifigs.cpp (cLegoMiniFig::ChangeMiniFigMode), which
// documents `if ((f & 8) != 8) f |= 8;` collapsing to a plain or+store. But look at what that precedent
// actually wrote: `if ((*flags & 8) != 8) *flags |= 8;` -- and NOTHING ELSE. It omitted the second half of
// the construct. The OG emits `or al,8; test al,8; mov [ecx],eax; jnz; or eax,0x2000000; mov [ecx],eax`,
// i.e. the flag is written and then IMMEDIATELY RE-TESTED, with a second flag set on the branch that can
// never be taken. Writing that re-test literally -- the rule established at ticks 13l/13n/13t -- reproduces
// the whole sequence exactly. The idiom is steerable; the earlier source form was simply incomplete.
//
// THE INNER TEST KEEPS ITS REDUNDANT MASK: `(*f & 8) != 8` emits `mov ebx,eax; and ebx,8; cmp bl,8`, and
// the set `(*f & 0xfffffff7) | 8` folds to a bare `or al,8` because the mask is the exact complement.
//
// THE NEST IS REAL: two counters (9 outer, 4 inner) over ONE continuously-walking pointer -- the OG never
// re-bases it, so the 36 children are visited flat even though the loop is written 9x4. Same shape as
// cCarDisplay::ShutDown above, which walks the identical array backwards.
void cCarDisplay::DestroyCar()
{
    for (int i = 0; i < 9; i++)
        for (int j = 0; j < 4; j++) {
            m_wheels[i][j]->m_State.SetSleepingRender(1);
        }

    for (int k = m_numBricks - 1; k >= 0; k--)
        m_bricks[k]->Deactivate();
    m_numBricks = 0;
    m_car = 0;
}

// cCarDisplay::SetNewCar(sBrickCreationWrapper *, const Vector &, const Quaternion &, int)  (OG 0x0046a8e0, 0x33
// bytes; PS2 0x00321f00) -- replace the displayed car.
void cCarDisplay::SetNewCar(sBrickCreationWrapper *car, const Vector &pos, const Quaternion &rot, int flag)
{
    if (m_numBricks > 0)
        DestroyCar();
    BuildCar(car, pos, rot, flag);
    m_car = car;
}
