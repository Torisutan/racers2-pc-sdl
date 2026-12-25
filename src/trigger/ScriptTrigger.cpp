// Script Trigger.cpp — cScriptTrigger object-registry factory. PS2 twin Script Trigger.cpp. Backend base.

#include "ScriptTrigger.h"
#include "EventList.h"             // cEventList::Activate + the on-enter list's +0xad8 continuation-script id
#include "ScriptTriggerManager.h"  // cTriggerManager::Instance() + the current racer @manager+0x5c
#include "ControlInterface.h"      // g_controlInterface->ReadController
#include "ControlData.h"
#include "GenMobile.h"             // cGeneralMobile
#include "LegoRacer.h"
#include "Secondaries.h"           // cSecondaryManager::m_state
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "RaceStartConstants.h"

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new

// The story-manager singleton @0x554484 (same object g_storyMgr points at, viewed here for its continuation-
// script query). Local declared-only view — masked reloc.
#include "StoryControl.h"  // cStoryManager
#include "RaceControl.h"   // g_storyMgr @0x00554484
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)

// cEventList::Create(sFileName&)  (OG 0x0047f820) -- STATIC on PS2 (the twin passes no `this`), so declared
// as a free function here exactly as src/foyer/Foyer.cpp does; that is what emits the OG's bare `call` with
// one pushed argument and an `add esp,4`.
struct sFileName;


// cScriptTrigger::cScriptTrigger(sInitScriptTrigger*)  (OG 0x0047e8d0, 0xf9 bytes; PS2 0x002d5e60) -- copy the
// trigger sphere and the two event-list names from the spawn data, then the same control-word updates
// InitialiseObject makes; a trigger whose radius is under 0.1 starts disabled.
cScriptTrigger::cScriptTrigger(sInitScriptTrigger *init)
    : cObject(0xb, init, 0),
      m_pos(init->pos),
      m_radiusSq(init->radius * init->radius),
      m_onEnterName(init->onEnterName),
      m_fallbackName(init->fallbackName),
      m_activeList(0),
      m_fired(0),
      m_enabled(init->enabled),
      m_showMarker(0)
{
    m_State.SetSleepingRender(0);
    m_State.SetFlag1(1);
    if (m_radiusSq < 0.1f)
        m_enabled = 0;
    m_State.SetSleepingUpdate(m_enabled == 0);
}

// cScriptTrigger::InitialiseObject()  (OG 0x0047e9d0, 0xa1 bytes; PS2 0x2d6070, vtable slot 4) -- unless the
// object is flagged out (+0x8 bit 23), create the on-enter event list from the name at +0x68 (handle to
// +0xe8) and the fallback list from the name at +0xec (handle to +0x16c), clearing +0x178 when the on-enter
// list has no valid trigger object. Then the cObject base init, then three bitfield updates on +0x8.
//
// SIZE 0xa1 RE-DERIVED AND CONFIRMED CORRECT: `ret` at 0x0047ea70, fifteen `90` bytes, next function
// ShutDownObject at the 16-byte-aligned 0x0047ea80.
//
// THE FLAGS WORD IS RE-READ THREE TIMES, once per bitfield statement (`mov eax,[esi+8]` appears three
// times, plus the opening `test dword [esi+8],0x800000` straight from memory). It is deliberately NOT
// cached in a local -- each statement reads it fresh, exactly as the OG does.
//
// PS2/PC OFFSET MAP for the bitfields: the twin works on BYTES +4..+7, which are the PC's DWORD at +8.
// So PS2 byte+4 bit1/bit2/bit3 are 0x2 / 0x4 / 0x8 here, and PS2 byte+7 bit1 is bit 25 = 0x2000000.
// That last one is worth stating because a byte-offset reading would have put it in the wrong place.
//
// THE SECOND TEST IN THE bit-3 BLOCK IS REDUNDANT AND THAT IS FAITHFUL: after clearing bit 3 the OG tests
// it again (`and al,0xf7` / `test al,8` / `jnz`), a branch that can never be taken. The twin has the same
// re-test, so it is in the source, not an artefact -- writing the obvious `if (f & 8) { f &= ~8; f |= ...; }`
// would drop an instruction.
void cScriptTrigger::InitialiseObject()
{
    if (!m_State.flag23) {
        cEventList *lst = cEventList::Create(m_onEnterName);
        m_onEnter = lst;
        if (lst->HasValidTriggerObject() == 0)
            m_enabled = 0;
        m_fallback = cEventList::Create(m_fallbackName);
    }
    cObject::InitialiseObject();          // cObject::InitialiseObject 0x004a2f10
    m_State.SetFlag1(1);
    m_State.SetSleepingRender(0);
    m_State.SetSleepingUpdate(m_enabled == 0);
}

// cScriptTrigger::Activate()  (OG 0x0047ec70, 0xaf bytes; PS2 0x2d6420) — fire the trigger. Read the on-enter
// event list's continuation-script id (@list+0xad8): if there is none (0), OR the story manager confirms the
// continuation should play, activate the on-enter list (@+0xe8); otherwise activate the fallback list (@+0x16c)
// when present. Record the activated list @+0x170 and set the fired flag @+0x174. Body-confirmed == PS2.
void cScriptTrigger::Activate()
{
    cStoryManager *sm = gTheGameManager.m_storyMgr;
    int cond = m_onEnter->m_continuationScript;
    cLegoRacer *racer = cTriggerManager::Instance()->m_racer;
    if (cond != 0) {
        if (sm->PlayStoryContinuationScript(cond) != 0) {
            m_onEnter->Activate(racer, 1);
            m_fired = 1;
            m_activeList = m_onEnter;
            return;
        }
        if (m_fallback != 0) {
            m_fallback->Activate(racer, 1);
            m_fired = 1;
            m_activeList = m_fallback;
            return;
        }
    } else {
        m_onEnter->Activate(racer, 1);
        m_fired = 1;
        m_activeList = m_onEnter;
    }
}

const float TriggerRestTime = 3.0f;   // 0x00533258 [inferred] a trigger that has played waits this long

// cScriptTrigger::UpdateObject(float)  (OG 0x0047eab0, 0x1bc bytes; PS2 0x002d61e0) -- while the player walks about in the
// story: show the marker when he is near the trigger's object and play the event when he presses the action button. 1 when
// something changed.
int cScriptTrigger::UpdateObject(float dt)
{
    int result = 0;
    cTriggerManager *manager = cTriggerManager::Instance();
    if (manager->m_storyMode != 0 && cEventList::m_bAnyScriptActive == 0 && gTheGameManager.m_secondaryMgr->m_state == 9) {
        cLegoRacer *racer = manager->m_racer;
        if (racer->m_racerControl != 1)
            return 0;
        if (racer->m_i64 != 1)
            return 0;

        cGeneralMobile *mobile = racer->m_mobile;
        Vector offset = m_pos;
        offset -= *mobile->GetPosition();
        int inside = offset.GetLengthSquared() < m_radiusSq;

        switch (m_fired) {
        case 2:
            m_restTime += dt;
            if (m_restTime > TriggerRestTime)
                m_fired = 0;
            result = 1;
            break;
        case 1:
            if (m_activeList->IsRunning() == 0) {
                m_fired = 2;
                m_restTime = 0.0f;
                result = 1;
            }
            break;
        case 0: {
            m_showMarker = 0;
            cObject *object = (cObject *)m_onEnter->GetTriggerObject();
            if (inside != 0 && object->IsVisible() != 0) {
                cControlData data;
                g_controlInterface->ReadController(racer, &data, 0, 1);
                if (data.m_buttons[1] & 0x20) {
                    Activate();
                    result = 1;
                } else {
                    m_showMarker = 1;
                }
            }
            break;
        }
        }
    }
    return result;
}

// The registration object; its inline ctor is the load-time initializer 0x0047ede0.
cRegisterScriptTrigger gRegisterScriptTrigger;
cClassRegistration *pRegisterScriptTrigger = &gRegisterScriptTrigger;   // 0x0054868c

// cRegisterScriptTrigger::MakeGameObj(int, void*)  (OG 0x47ee00, 0x25 bytes) — allocate a cScriptTrigger (0x188) and construct it from
// the init data; null on allocation failure. Correlated to PS2 cRegisterScriptTrigger::MakeGameObj by unique object size 0x188.
void *cRegisterScriptTrigger::MakeGameObj(int version, void *initData)
{
    return new cScriptTrigger((sInitScriptTrigger *)initData);
}
// cScriptTrigger::ShutDownObject()  (OG 0x0047ea80, 0x22 bytes; slot 7; PS2 0x002d61a0) — run the cObject
// base teardown, then destroy the trigger's two named event-lists (sFileName buffers @+0xec and @+0x68) by
// unregistering each from the global event-list registry via the static cEventList::Destroy.
void cScriptTrigger::ShutDownObject()
{
    cObject::ShutDownObject();            // cObject::ShutDownObject 0x004a2fe0 (real base teardown)
    cEventList::Destroy(m_fallbackName);
    cEventList::Destroy(m_onEnterName);
}

#include "Renderer.h"   // cRenderer spine + gpRenderer (0x00549dfc) + GetZOrder(const Vector*) 0x004bdf00
#include "Maths.h"      // Vector

// [inferred names] Named in the source: retail loads them from memory where a plain number is folded or stored directly.
const float g_three_53325c = 3.0f;   // 0x0053325c


// cScriptTrigger::Render()  (OG 0x0047ed20, 0xae bytes; PS2 Render__14cScriptTriggerFv 0x2d64f0) -- draw the
// trigger's debug marker: bail unless the marker object exists (+0x17c) and the manager's flag bits 3 and 4
// are both clear; otherwise take the trigger object's world position, raise y by 3.0f, copy it into the
// manager's marker object (+0x7c) at +0x10, and submit that object to the renderer's draw list keyed by
// cRenderer::GetZOrder.
//
// *** SIZE CORRECTED: THE ROW SAID 0xda; IT IS 0xae. *** `ret` at 0x0047edcd, two `90` bytes, then an
// incremental-link thunk `jmp 0x0047ede0` at 0x0047edd0. The recorded 0xda ran past that thunk AND over the
// whole next function (0x0047ede0..0x0047edf9). Size = 0x0047edce - 0x0047ed20.
//
// NOT an IsSphereInside reject: there is no biased-pointer loop over gCurrentCamera+0x270 -- no loop at all.
// The `sub esp,0xc` frame is exactly the one Vector local.
//
// gpRenderer is RE-READ for the second call (the OG loads [0x00549dfc] twice) and the manager singleton is
// RE-FETCHED via Instance() rather than cached across the vcall -- neither is hoisted.
void cScriptTrigger::Render()
{
    if (m_showMarker == 0)
        return;

    // The OG MATERIALISES the +8 flag address (`add eax,8; mov eax,[eax]`) rather than folding it.
    cObjectControl &state = cTriggerManager::Instance()->m_State;
    if (state.sleepRender | state.editorSleepAll)
        return;

    cObject *trig = (cObject *)m_onEnter->GetTriggerObject();
    Vector v = *trig->m_physics->GetPosition();
    v.y += g_three_53325c;

    cParticle *marker = cTriggerManager::Instance()->m_marker;
    marker->m_pos = v;

    int z = gpRenderer->GetZOrder(&v);
    gpRenderer->groupedCache->Add(RENDER_TYPE_2, 0, marker, z);
}
