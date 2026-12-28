// Select Racer.cpp — cMiniFigSelect (front-end character-select menu item). PS2 twin Select Racer.cpp /
// cMiniFigSelect. Backend base (TBD sweep). See include/SelectRacer.h for the anchor + layout.

#include "SelectRacer.h"
#include "Secondaries.h"   // cSecondaryManager spine (the Return*/light-return teardown callees)
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include "Maths.h"
#include "Point.h"
#include "Lighting.h"
#include "Camera.h"
#include "FloatToInt.h"

// The character of the character-select menu: its picture on the screen, where it stands, the camera and the
// three lights. Names from LR2.MAP.
static const sPoint MiniFigViewPortSize(0.3f, 0.5f);                 // 0x0056ba58
static const float MiniFigCameraFov = 50.0f;                         // 0x0053066c [name inferred]
static const Vector MiniFigPos(-100.0f, 0.0f, 0.0f);                 // 0x0056ba60
static const Vector MiniFigCameraPos(-99.6f, 1.5f, 3.0f);            // 0x0056ba48
static const Vector MiniFigCameraDir(-0.4f, -0.9f, -3.0f);           // 0x0056ba70
static const cRGBA MiniFigAmbLightCol(150, 150, 150, 255);           // 0x0056ba7c
static const sColour MiniFigDirLightColAmb(0.5f, 0.5f, 0.5f, 1.0f);     // 0x0056bab0
static const sColour MiniFigDirLightColDiff(1.0f, 1.0f, 1.0f, 1.0f);    // 0x0056bac0
static const sColour MiniFigDirLightColSpec(0.5f, 0.5f, 0.5f, 1.0f);    // 0x0056bae0
static const Vector MiniFigDirLightDir(0.0f, -0.707f, -0.707f);      // 0x0056baf0
static const sColour MiniFigDirLight2ColAmb(0.5f, 0.5f, 0.5f, 1.0f);    // 0x0056baa0
static const sColour MiniFigDirLight2ColDiff(1.0f, 1.0f, 1.0f, 1.0f);   // 0x0056ba38
static const sColour MiniFigDirLight2ColSpec(0.5f, 0.5f, 0.5f, 1.0f);   // 0x0056ba28
static const Vector MiniFigDirLight2Dir(-0.707f, 0.0f, -0.707f);     // 0x0056bad0

// The cSecondaryManager singleton pointer this TU borrows lights/camera/minifig from. Loaded as
// `mov ecx,[0x554470]` in ShutDown/RemoveLights. (A distinct global slot from g_menuManager@0x5544a8;
// the Return* callees confirm it is a cSecondaryManager. TODO reconcile the two slots.)
// g_secondaryManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

#include "Minifigs.h"
#include "GameControl.h"

// cMiniFigSelect::Initialise(cFont *) (folded onto 0x00416b80; PS2 0x0031eb30)
void cMiniFigSelect::Initialise(cFont *f)
{
    font = f;
}

// cMiniFigSelect::Begin(int,const sPoint&,float,int,int,int)  (OG 0x0042c510, 0x15f; PS2 0x0031ebc0) -- borrow a figure and a
// camera, set the picture up below `position`, and put the arrows around it unless this is part of another item.
void cMiniFigSelect::Begin(int item, const sPoint &position, float scale, int isSubItem, int lit, int wrap)
{
    cMenuItem::Begin();
    selection = item;
    f14 = wrap;
    m_isSubItem = isSubItem;
    m_numMiniFigs = 0;
    m_curr = 0;
    m_miniFigSlot = gTheGameManager.GetSecondaryManager()->GetMiniFig(m_miniFig);
    m_cameraSlot = gTheGameManager.GetSecondaryManager()->GetCamera3D(m_camera);
    m_viewPortSize = MiniFigViewPortSize;
    m_viewPortSize *= scale;
    float halfHeight = m_viewPortSize.y * 0.5f;
    m_viewPortPos = position;
    m_viewPortPos.y += halfHeight;
    if (lit)
        SetUpLights();
    SetUpViewPort(m_viewPortPos, m_viewPortSize);
    m_miniFig->ChangeMiniFigMode(6);
    m_miniFig->skeleton->SetPosition(MiniFigPos);
    if (!m_isSubItem) {
        FindMenuItemBounds();
        sPoint centre = boundsMin;
        centre += boundsMax;
        centre *= 0.5f;
        SetUpArrowOverlays(centre, centre.x - boundsMin.x, -1, 1.0f);
    }
    FindMenuItemBounds();
}

// cMiniFigSelect::AddMiniFig(const sCharacterInfo&)  (OG 0x0042c670, 0x39 bytes; PS2 0x0031edb0) — append
// the character-info record to the selection array (element = this + count*0x10 + 0x4c), copying the four
// dwords, then bump the count @+0xec. PC computes the slot from the current count, copies, then re-reads
// +0xec for the increment (two `mov eax,[ecx+0xec]`).
void cMiniFigSelect::AddMiniFig(const sCharacterInfo &info)
{
    if (m_numMiniFigs >= MOST_FIGURES)
        return;
    m_miniFigs[m_numMiniFigs] = info;
    m_numMiniFigs += 1;
}

// cMiniFigSelect::GetMiniFigInfo(sCharacterInfo&)  (OG 0x0042ca10, 0x32 bytes; PS2 0x0031f230) — copy the
// current selection's character record (element = this + curr*0x10 + 0x4c) out to `out` (4 dwords), and
// return the current index @+0xf0. Body-confirmed vs PS2 0x31f230.
int cMiniFigSelect::GetMiniFigInfo(sCharacterInfo &out)
{
    out = m_miniFigs[m_curr];
    return m_curr;
}

// The live minifig (@+0xfc) as PickMiniFigParts drives it: 5 non-virtual __thiscall part-setters, called by
// direct reloc. Named per the PS2 map's PickMiniFigParts (head->PickHead, face->PickFace, ...). The PC
// head/face setters are 0x0044f570 (PickHead) / 0x0044f690 (PickFace), matching this call order.
#include "Minifigs.h"   // cLegoMiniFig spine -- the real part-setters. The head/face naming conflict is
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
                        // RESOLVED there (0x0044f570 == PickHead, 0x0044f690 == PickFace); this TU no
                        // longer keeps a private, swapped view.

// cMiniFigSelect::PickMiniFigParts(int)  (OG 0x0042c810, 0x66 bytes; PS2 0x0031efe0) — apply the character
// record sCharacterInfo[index] (@this + index*0x10 + 0x4c) to the live cLegoMiniFig (@+0xfc): set its head,
// face, expression(0), torso, legs. PS2 inlines this into SetCurrMiniFig.
// Every call re-reads m_miniFig and indexes m_miniFigs[index] afresh; VC6 derives the OG's three bases
// (incl. the (index+5)*0x10 face address) from that by itself. The old "58.1 floor" was a cached record
// pointer + cached minifig local.
void cMiniFigSelect::PickMiniFigParts(int index)
{
    m_miniFig->PickHead(m_miniFigs[index].head);
    m_miniFig->PickFace(m_miniFigs[index].face);
    m_miniFig->PickExpression(0);
    m_miniFig->PickTorso(m_miniFigs[index].torso, 0);
    m_miniFig->PickLegs(m_miniFigs[index].legs);
}

// cMiniFigSelect::ShutDown()  (OG 0x0042c4b0, 0x5c bytes; PS2 0x0031eb40) — hand the borrowed 3D camera
// (@+0xf4, slot @+0xf8) and minifig (@+0xfc, slot @+0x100) back to the secondary manager, marking each
// slot free (-1), then release the lights.
void cMiniFigSelect::ShutDown()
{
    if (m_cameraSlot != -1) {
        gTheGameManager.GetSecondaryManager()->ReturnCamera3D(m_camera, m_cameraSlot);
        m_cameraSlot = -1;
    }
    if (m_miniFigSlot != -1) {
        gTheGameManager.GetSecondaryManager()->ReturnMiniFig(m_miniFig, m_miniFigSlot);
        m_miniFigSlot = -1;
    }
    RemoveLights();
}

// cMiniFigSelect::End()  (OG 0x0042c7a0, 0x6f bytes, ends 0x0042c80e then one `90`; PS2 0x0031ef50, 0x90)
// — the menu-item teardown: drop the arrow overlays when this is not a sub-item (+0x48 == 0), run the
// cMenuItem base End, then perform exactly the camera(+0xf4/+0xf8) and minifig(+0xfc/+0x100) release that
// ShutDown does, and finish with RemoveLights. It is the sibling of cCarSelect::End (0x0042bd80).
//
// The FIRST call needs no `mov ecx,esi`: ecx still holds the entry `this` at that point, so VC6 reuses it.
// The base End that follows clobbers ecx, which is why only that one reloads. The two Return* blocks differ
// in scheduling in the OG (the first loads the singleton BEFORE the lea, the second after) -- that is MSVC
// scheduling one identical source shape two ways, not two different sources.
void cMiniFigSelect::End()
{
    if (m_isSubItem == 0)
        RemoveArrowOverlays();
    cMenuItem::End();
    if (m_cameraSlot != -1) {
        gTheGameManager.GetSecondaryManager()->ReturnCamera3D(m_camera, m_cameraSlot);
        m_cameraSlot = -1;
    }
    if (m_miniFigSlot != -1) {
        gTheGameManager.GetSecondaryManager()->ReturnMiniFig(m_miniFig, m_miniFigSlot);
        m_miniFigSlot = -1;
    }
    RemoveLights();
}

// cMiniFigSelect::RemoveLights()  (OG 0x0042cc40, 0x5c bytes; PS2 in the ShutDown/End cluster) — return the
// borrowed ambient light (@+0x104, slot @+0x108) and the 2 directional lights (out array @+0x10c, slot array
// @+0x114) to the secondary manager, marking each slot free. The loop walks the slot pointer (base +0x114,
// stride 4) and reaches each out ptr at slot-8.
// BYTE-DONE 03.12.2026 as a plain indexed loop over m_dirLights/m_dirLightSlots. The older note here
// recorded a 72.7% "reg-alloc floor" for a slot-pointer walker spelling (`slot - 2` to reach the light);
// with real members the natural loop compiles to the OG's exact sequence, so that floor was the raw
// spelling's, not the compiler's.
void cMiniFigSelect::RemoveLights()
{
    if (m_ambientSlot != -1) {
        gTheGameManager.GetSecondaryManager()->ReturnAmbientLight(m_ambientLight, m_ambientSlot);
        m_ambientSlot = -1;
    }
    for (int i = 0; i < 2; i++) {
        if (m_dirLightSlots[i] != -1) {
            gTheGameManager.GetSecondaryManager()->ReturnDirectionalLight(m_dirLights[i], m_dirLightSlots[i]);
            m_dirLightSlots[i] = -1;
        }
    }
}

// cMiniFigSelect::SetCurrMiniFig(int)  (OG 0x0042c6b0, 0x13 bytes; PS2 0x0031edf0) — set the current
// selection index @+0xf0, then apply that record's minifig parts. PS2 inlines PickMiniFigParts into
// SetCurrMiniFig; PC keeps it out-of-line (0x42c810 = cMiniFigSelect::PickMiniFigParts, PS2 0x31efe0).
void cMiniFigSelect::SetCurrMiniFig(int index)
{
    m_curr = index;
    PickMiniFigParts(index);
}

// cMiniFigSelect::cMiniFigSelect()  (OG 0x0042c410, 0xa0 bytes; PS2 0x0031ea70) — base cMenuItem(-1), then
// zero the 10-entry sCharacterInfo array @+0x4c (stride 0x10) and the selector's own fields: count@+0xec,
// curr@+0xf0, camera@+0xf4, +0xf8=-1, live minifig@+0xfc, +0x100=-1, ambient light@+0x104, +0x108=-1, and
// +0x11c..+0x128; store this class's vtable (@0x530670) over the base's; finally clear the two paired
// 2-entry directional-light arrays (objects @+0x10c = 0, ids @+0x114 = -1). 2026-12-04: no hand vptr store --
// the m_miniFigs loop is sCharacterInfo's inline ctor and the scalars are member initializers, both of which
// MSVC emits BEFORE the compiler's vptr store, exactly the OG order. The dirLight loop is the plain indexed
// `for` the PS2 twin 0x0031ea70 shows (MSVC strength-reduces it to the OG's slot walker; still 38/38).
cMiniFigSelect::cMiniFigSelect()
    : cMenuItem(-1), m_isSubItem(0), m_numMiniFigs(0), m_curr(0), m_camera(0), m_cameraSlot(-1),
      m_miniFig(0), m_miniFigSlot(-1), m_ambientLight(0), m_ambientSlot(-1),
      m_viewPortSize(0.0f, 0.0f), m_viewPortPos(0.0f, 0.0f)
{
    for (int i = 0; i < 2; i++) {
        m_dirLights[i] = 0;
        m_dirLightSlots[i] = -1;
    }
}

// cMiniFigSelect::Update(int&, const sEdgeControlData&)  (OG 0x0042c6d0, 0xc8 bytes; PS2 0x0031ee00) —
// step the highlighted character by the arrow delta, skipping any slot whose 4 part indices are not all
// valid (>= 0), and stop early if the walk returns to where it started. Wrap behaviour is governed by the
// flag @+0x14: underflow goes to the last slot when wrapping (else clamps to 0), overflow goes to 0 when
// wrapping (else clamps to the last slot) — the OG compiles the overflow case BRANCHLESSLY
// (neg/sbb/not/and). Reports 3 through `out` when the selection actually moved. Body-confirmed vs PS2.
// PS2 0x31ee00 statement shape: the member itself is stepped (m_curr += delta) and the underflow case is a
// plain if/else (immediate 0 store), not a ternary.
int cMiniFigSelect::Update(int &out, const sEdgeControlData &ec)
{
    out = -1;
    if (m_isSubItem != 0)
        return 0;

    int delta = UpdateArrows(ec, 1);
    if (delta == 0)
        return 0;

    int start = m_curr;
    int idx;
    do {
        m_curr += delta;
        if (m_curr < 0) {
            if (f14 != 0)
                m_curr = m_numMiniFigs - 1;
            else
                m_curr = 0;
        } else {
            int last = m_numMiniFigs - 1;
            if (m_curr > last)
                m_curr = f14 ? 0 : last;
        }
        idx = m_curr;
        const sCharacterInfo *rec = &m_miniFigs[idx];
        if (rec->head >= 0 && rec->face >= 0 && rec->torso >= 0 && rec->legs >= 0)
            break;
    } while (idx != start);

    if (m_curr != start) {
        PickMiniFigParts(m_curr);
        out = 3;
    }
    return 0;
}

// cMiniFigSelect::SetClipWindow(const sPoint &, const sPoint &)  (OG 0x0042c880, 0x87 bytes) -- the picture gets no larger than
// the clip window.
void cMiniFigSelect::SetClipWindow(const sPoint &mn, const sPoint &mx)
{
    cMenuItem::SetClipWindow(mn, mx);
    sPoint size = mx;
    size.x -= mn.x;
    size.y -= mn.y;
    if (size.x > m_viewPortSize.x)
        size.x = m_viewPortSize.x;
    if (size.y > m_viewPortSize.y)
        size.y = m_viewPortSize.y;
    SetUpViewPort(m_viewPortPos, size);
}

// cMiniFigSelect::FindMenuItemBounds()  (OG 0x0042c910, 0xf8 bytes) -- the arrows and the camera's rectangle on the screen.
void cMiniFigSelect::FindMenuItemBounds()
{
    cMenuItem::FindMenuItemBounds();
    float width = (float)g_screenSize->w;
    float height = (float)g_screenSize->h;
    if (width >= 0.001f && height >= 0.001f) {
        float xScale = 1.0f / width;
        float yScale = 1.0f / height;
        sPoint mn, mx;
        mn.x = (float)m_camera->m_viewRect.x * xScale;
        mn.y = (float)m_camera->m_viewRect.y * yScale;
        mx.x = (float)m_camera->m_viewRect.w * xScale;
        mx.y = (float)m_camera->m_viewRect.h * yScale;
        mx += mn;
        if (mn.x < boundsMin.x)
            boundsMin.x = mn.x;
        if (mn.y < boundsMin.y)
            boundsMin.y = mn.y;
        if (mx.x > boundsMax.x)
            boundsMax.x = mx.x;
        if (mx.y > boundsMax.y)
            boundsMax.y = mx.y;
    }
}

// cMiniFigSelect::SetUpLights()  (OG 0x0042ca50, 0x1e9 bytes)
void cMiniFigSelect::SetUpLights()
{
    if (m_ambientSlot == -1)
        m_ambientSlot = gTheGameManager.GetSecondaryManager()->GetAmbientLight(m_ambientLight);
    for (int i = 0; i < 2; i++) {
        if (m_dirLightSlots[i] == -1)
            m_dirLightSlots[i] = gTheGameManager.GetSecondaryManager()->GetDirectionalLight(m_dirLights[i]);
    }

    m_ambientLight->m_init.m_colour = MiniFigAmbLightCol;
    m_ambientLight->SetLightInfo();

    m_dirLights[0]->m_ambient = MiniFigDirLightColAmb;
    m_dirLights[0]->m_diffuse = MiniFigDirLightColDiff;
    m_dirLights[0]->m_specular = MiniFigDirLightColSpec;
    m_dirLights[0]->m_direction = MiniFigDirLightDir;
    m_dirLights[0]->SwitchLight(1);
    m_dirLights[0]->SetLightInfo();

    m_dirLights[1]->m_ambient = MiniFigDirLight2ColAmb;
    m_dirLights[1]->m_diffuse = MiniFigDirLight2ColDiff;
    m_dirLights[1]->m_specular = MiniFigDirLight2ColSpec;
    m_dirLights[1]->m_direction = MiniFigDirLight2Dir;
    m_dirLights[1]->SwitchLight(1);
    m_dirLights[1]->SetLightInfo();
}

// cMiniFigSelect::SetUpViewPort(const sPoint &, const sPoint &)  (OG 0x0042cca0, 0x192 bytes) -- centre the camera's rectangle on
// `position`, and switch the camera off when there is nothing to see.
void cMiniFigSelect::SetUpViewPort(const sPoint &position, const sPoint &size)
{
    if (m_camera != 0) {
        if (size.x >= 0.01f && size.y >= 0.01f) {
            sPoint corner = size;
            corner *= -0.5f;
            corner += position;
            float width = (float)g_screenSize->w;
            float height = (float)g_screenSize->h;
            m_camera->SetDimensions(cRect(FloatToInt(corner.x * width), FloatToInt(corner.y * height),
                                          FloatToInt(width * size.x), FloatToInt(height * size.y)));
            m_camera->SetFov(MiniFigCameraFov);
            m_camera->SetCameraActive();
            Vector at = MiniFigCameraPos;
            at += MiniFigCameraDir;
            m_camera->PointAtThereFromHere(Vector(MiniFigCameraPos), at, Vector(0.0f, 1.0f, 0.0f));
        } else {
            m_camera->m_active = 0;
        }
    }
}
