// Select Car.cpp — cCarSelect (front-end car-select menu item). PS2 twin Select Car.cpp / cCarSelect.
// Backend base (twin of Select Racer.cpp). See include/SelectCar.h for the anchor + layout.

#include "SelectCar.h"
#include "Maths.h"         // Vector / Quaternion value types
#include "BuilderCommon.h" // cCarDisplay cross-TU view (ShutDown/SetNewCar/DestroyCar)
#include "Secondaries.h"   // cSecondaryManager spine (the Return*/light-return teardown callees)
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)

// The default car-display position SetCurrCar hands to cCarDisplay::SetNewCar (a file-scope const Vector).
#include "MathsConstants.h"
#include "Point.h"
#include "Lighting.h"      // sColour, cRGBA
#include "Camera.h"
#include "FloatToInt.h"

// The car of the car-select menu: its picture on the screen, where it stands, the camera and the three lights.
static const sPoint CarSelectViewPortSize(0.4f, 0.5f);               // 0x0056b990
static const float CarSelectCameraFov = 25.0f;                       // 0x0053063c [name inferred]
static const Vector CarSelectPos(100.0f, 0.0f, 0.0f);                // 0x0056b9d0
static const Vector CarSelectCameraPos(116.0f, 8.4f, 10.0f);         // 0x0056b9c0
static const Vector CarSelectCameraDir(-16.2f, -6.0f, -10.0f);       // 0x0056ba10
static const cRGBA CarSelectAmbLightCol(150, 150, 150, 255);         // 0x0056b968
static const sColour CarSelectDirLightColAmb(0.5f, 0.5f, 0.5f, 1.0f);   // 0x0056b998
static const sColour CarSelectDirLightColDiff(1.0f, 1.0f, 1.0f, 1.0f);   // 0x0056b980
static const sColour CarSelectDirLightColSpec(0.5f, 0.5f, 0.5f, 1.0f);   // 0x0056b970
static const Vector CarSelectDirLightDir(0.0f, -0.707f, -0.707f);    // 0x0056b9e0
static const sColour CarSelectDirLight2ColAmb(0.5f, 0.5f, 0.5f, 1.0f);   // 0x0056b958
static const sColour CarSelectDirLight2ColDiff(1.0f, 1.0f, 1.0f, 1.0f);   // 0x0056b9f0
static const sColour CarSelectDirLight2ColSpec(0.5f, 0.5f, 0.5f, 1.0f);   // 0x0056b9a8
static const Vector CarSelectDirLight2Dir(-0.707f, 0.0f, -0.707f);   // 0x0056ba00

// The cSecondaryManager singleton this TU borrows the camera + lights from. Loaded as `mov ecx,[0x554470]`
// (same distinct global slot as Select Racer.cpp — NOT g_menuManager@0x5544a8; the Return* callees pin it).
// g_secondaryManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

void operator delete(void *p);            // 0x004a41b0  (the raw deallocator; display is deleted in ShutDown)

// cCarSelect::Initialise(cFont *font)  (OG 0x0042b710, 0x53 bytes, ends 0x0042b762 then thirteen `90`;
// PS2 0x0031dda0, 0x54) — store the menu font at the cMenuItem slot +0x18, then allocate the single
// cCarDisplay (0xa0) this selector owns, seed it from the secondary-manager singleton (+4 <- its +0x74,
// +8/+0xc zeroed) and Initialise it through display@+0x19c.
//
// SAME ALLOCATION SHAPE AS cScrollingMenu::InitIconCarDisplays (src/builder/BuilderCommon.cpp, already
// matched): `operator new` then an INLINE constructor guarded by the compiler's own null test, with the
// explicit `else d = 0;` arm. VC6 DUPLICATES the common tail into both arms -- codegen, not two paths.
//
// TWO SOURCE-SHAPE LEVERS, BOTH FOUND THE HARD WAY (73.1% -> 96.2% -> 100%):
//  1. The singleton read MUST be INLINE in the +4 store. Hoisting it to a named local `int v = ...` made
//     VC6 pick the OTHER register for the shared zero (edx instead of ecx) and cost 7 instructions of
//     diff. A named local for a loaded value is not free -- it can move the whole allocation.
//  2. WRITE THE VALUE-PRODUCING STORE FIRST, not in the OG's emitted order. Source order here is
//     +4 (the loaded value), then the two zero stores; VC6 SINKS the +4 store below the zeros, emitting
//     `load v / +8=0 / +0xc=0 / +4=v`. Writing them in the emitted order instead scores 88.5%.
void cCarSelect::Initialise(cFont *font)
{
    this->font = font;
    m_display = new cCarDisplay(gTheGameManager.GetSecondaryManager()->m_uniqueBlocks);
    m_display->Initialise();
}

// cCarSelect::cCarSelect()  (OG 0x0042b690, 0x7d bytes; PS2 0x0031dd10) — construct the base menu item
// with mode -1, then zero/-1 the selector's own fields (count@+0x18c, curr@+0x190, display@+0x19c, the
// borrowed-camera slot @+0x194/+0x198, the borrowed-ambient slot @+0x1a0/+0x1a4, misc @+0x48/+0x1b8..+0x1c4)
// and free-mark the 2 directional-light slots (out ptrs @+0x1a8, slot ids @+0x1b0 = -1) via a walking ptr.
// The compiler stores this class's vtable (@0x530640) over the base's.
// 2026-12-04: scalars are MEMBER INITIALIZERS (before the compiler's vptr store, as in the OG).
cCarSelect::cCarSelect()
    : cMenuItem(-1), m_isSubItem(0), m_numCars(0), m_curr(0), m_camera(0), m_cameraSlot(-1),
      m_display(0), m_ambientLight(0), m_ambientSlot(-1), m_viewPortSize(0.0f, 0.0f), m_viewPortPos(0.0f, 0.0f)
{
    for (int i = 0; i < 2; i++) {
        m_dirLights[i] = 0;
        m_dirLightSlots[i] = -1;
    }
}

// cCarSelect::AddCar(sBrickCreationWrapper*)  (OG 0x0042b900, 0x1d bytes; PS2 0x0031e030) — append the
// car-build wrapper pointer to the array (element = this + count*4 + 0x4c), then bump the count @+0x18c.
// PC reads count once for the store, then re-reads +0x18c for the increment (two `mov eax,[ecx+0x18c]`).
void cCarSelect::AddCar(sBrickCreationWrapper *car)
{
    m_cars[m_numCars] = car;
    m_numCars += 1;
}

// cCarSelect::SetCurrCar(int)  (OG 0x0042b920, 0x67 bytes; PS2 0x0031e050) — store curr@+0x190 = index,
// then show that car on the display (@+0x19c) at the default position with the identity orientation.
// REIMPLEMENTED (behaviorally exact, NO golden), but the floor MOVED on 2026-08-29 — see the tick 21 entry
// in docs/ai/phaseb-class-recon-loop.md. The OG builds the identity quaternion by materializing a
// Vector(0,0,0) temp (28-byte frame) and copying its x/y/z back THROUGH MEMORY into the quaternion (a
// non-constant-folded reload: `mov [esp+k],0; mov edx,[esp+k]; mov [esp+0xc+k],edx`).
//
// SHAPES THAT FAIL — VC6 /O2 constant-folds all of them to a 16-byte frame with 4 direct stores:
//   direct field init; Vector v(0,0,0) + copy; a local Quaternion(const Vector&,float) view;
//   and (tried 2026-08-29) a helper taking the Vector BY VALUE — folding survives inlining. 11.5%.
// A `const volatile Vector *` read keeps the reload but forces a pointer register (+`push esi`). 35.3%.
//
// 07.12.2026: written with the LR2.MAP-attested inline Quaternion(const Vector&, float)
// (__ct__10QuaternionFRC6Vectorf), replacing the old `volatile float[3]` modelling device. FLOOR 55.0:
// the OG keeps the Vector temporary in its own 12-byte slot and reloads each component (28-byte frame);
// our VC6 folds the constants into the Quaternion (16-byte frame). An assignment-body ctor folds the same.
void cCarSelect::SetCurrCar(int index)
{
    m_curr = index;
    m_display->SetNewCar(m_cars[m_curr], CarSelectPos, Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 1);
}

// cCarSelect::Update(int&, const sEdgeControlData&)  (OG 0x0042b990, 0x101; PS2 0x0031e0b0) -- slot 4. Step
// the selection by the arrow direction, skipping empty car slots, wrapping (f14 != 0) or clamping at the
// ends, and stop if it comes back round to where it started. On a change, show the new car with the
// identity orientation and report result 3. Same identity-quaternion temporary as SetCurrCar above.
int cCarSelect::Update(int &result, const sEdgeControlData &ec)
{
    result = -1;
    if (m_isSubItem)
        return 0;
    int dir = UpdateArrows(ec, 1);
    if (!dir)
        return 0;
    int start = m_curr;
    do {
        m_curr += dir;
        if (m_curr < 0) {
            if (f14)
                m_curr = m_numCars - 1;
            else
                m_curr = 0;
        }
        else if (m_curr > m_numCars - 1)
            m_curr = f14 ? 0 : m_numCars - 1;
    } while (m_cars[m_curr]->m_lead == 0 && m_curr != start);
    if (m_curr == start)
        return 0;
    m_display->SetNewCar(m_cars[m_curr], CarSelectPos, Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 1);
    result = 3;
    return 0;
}

// cCarSelect::GetCCData(sBrickCreationWrapper*&)  (OG 0x0042bc90, 0x19 bytes; PS2 0x0031e450) — copy the
// current selection's wrapper pointer (element = this + curr*4 + 0x4c) out to `out`, and return the
// current index @+0x190. Body-confirmed vs PS2 0x31e450 (twin of GetMiniFigInfo).
int cCarSelect::GetCCData(sBrickCreationWrapper *&out)
{
    out = m_cars[m_curr];
    return m_curr;
}

// cCarSelect::ShutDown()  (OG 0x0042b770, 0x4e bytes; PS2 0x0031de00) — return the borrowed 3D camera
// (@+0x194, slot @+0x198) to the secondary manager, call RemoveLights, then shut down + delete the
// borrowed car-display (@+0x19c). Body-confirmed vs PS2 0x31de00 (twin of cMiniFigSelect::ShutDown).
void cCarSelect::ShutDown()
{
    if (m_cameraSlot != -1) {
        gTheGameManager.GetSecondaryManager()->ReturnCamera3D(m_camera, m_cameraSlot);
        m_cameraSlot = -1;
    }
    RemoveLights();
    m_display->ShutDown();
    operator delete(m_display);
}

// cCarSelect::End()  (OG 0x0042baa0, 0x52 bytes; PS2 0x0031e200) — menu-item teardown: drop the arrow
// overlays (if not a sub-item, +0x48==0), run the base cMenuItem::End, return the borrowed 3D camera
// (@+0x194/+0x198) to cSecondaryManager, RemoveLights, then destroy the current car on the display (@+0x19c)
// WITHOUT deleting the display itself (unlike ShutDown). Body-confirmed vs PS2 0x31e200.
void cCarSelect::End()
{
    if (m_isSubItem == 0)
        RemoveArrowOverlays();
    cMenuItem::End();
    if (m_cameraSlot != -1) {
        gTheGameManager.GetSecondaryManager()->ReturnCamera3D(m_camera, m_cameraSlot);
        m_cameraSlot = -1;
    }
    RemoveLights();
    m_display->DestroyCar();
}

// cCarSelect::RemoveLights()  (OG 0x0042bea0, 0x5d bytes; PS2 0x0031e700) — return the borrowed ambient
// light (@+0x1a0, slot @+0x1a4) and the 2 directional lights (out ptrs @+0x1a8/+0x1ac, slot ids @+0x1b0/
// +0x1b4) to the secondary manager, marking each slot -1. The loop walks a single ptr `p` from the slot
// array @+0x1b0, reading its out-ptr at p[-2] (@+0x1a8); down-counter i=2 (matches OG `dec edi; jnz`).
void cCarSelect::RemoveLights()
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

// cCarSelect::Begin(int, const sPoint &, float, int, int, int)  (OG 0x0042b7c0, 0x13f bytes; PS2 0x0031de60) -- borrow the camera, size the
// picture, and light it when `lit` is set. The arrows go at both sides of it.
void cCarSelect::Begin(int item, const sPoint &position, float scale, int isSubItem, int lit, int wrap)
{
    cMenuItem::Begin();
    selection = item;
    f14 = wrap;
    m_isSubItem = isSubItem;
    m_numCars = 0;
    m_curr = 0;
    m_cameraSlot = gTheGameManager.GetSecondaryManager()->GetCamera3D(m_camera);

    m_viewPortSize = CarSelectViewPortSize;
    m_viewPortSize *= scale;
    float halfHeight = m_viewPortSize.y * 0.5f;
    m_viewPortPos = position;
    m_viewPortPos.y += halfHeight;
    if (lit)
        SetUpLights();
    m_display->m_blocks = gTheGameManager.GetSecondaryManager()->m_uniqueBlocks;
    SetUpViewPort(m_viewPortPos, m_viewPortSize);
    if (m_isSubItem == 0) {
        FindMenuItemBounds();
        sPoint centre = boundsMin;
        centre += boundsMax;
        centre *= 0.5f;
        SetUpArrowOverlays(centre, centre.x - boundsMin.x, -1, 1.0f);
    }
    FindMenuItemBounds();
}

// cCarSelect::SetClipWindow(const sPoint &, const sPoint &)  (OG 0x0042bb00, 0x87 bytes; PS2 0x0031e280) -- the picture gets no larger than
// the clip window.
void cCarSelect::SetClipWindow(const sPoint &mn, const sPoint &mx)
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

// cCarSelect::FindMenuItemBounds()  (OG 0x0042bb90, 0xf8 bytes; PS2 0x0031e340) -- the arrows and the camera's rectangle on the screen.
void cCarSelect::FindMenuItemBounds()
{
    cMenuItem::FindMenuItemBounds();
    float width = (float)g_screenSize->w;
    float height = (float)g_screenSize->h;
    if (width >= 0.001f && height >= 0.001f) {
        float xScale = 1.0f / width;
        float yScale = 1.0f / height;
        sPoint mn, mx;
        mn.x = m_camera->m_viewRect.x * xScale;
        mn.y = m_camera->m_viewRect.y * yScale;
        mx.x = m_camera->m_viewRect.w * xScale;
        mx.y = m_camera->m_viewRect.h * yScale;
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

// cCarSelect::SetUpLights()  (OG 0x0042bcb0, 0x1e9 bytes; PS2 0x0031e470)
void cCarSelect::SetUpLights()
{
    if (m_ambientSlot == -1)
        m_ambientSlot = gTheGameManager.GetSecondaryManager()->GetAmbientLight(m_ambientLight);
    for (int i = 0; i < 2; i++) {
        if (m_dirLightSlots[i] == -1)
            m_dirLightSlots[i] = gTheGameManager.GetSecondaryManager()->GetDirectionalLight(m_dirLights[i]);
    }

    m_ambientLight->m_init.m_colour = CarSelectAmbLightCol;
    m_ambientLight->SetLightInfo();

    m_dirLights[0]->m_ambient = CarSelectDirLightColAmb;
    m_dirLights[0]->m_diffuse = CarSelectDirLightColDiff;
    m_dirLights[0]->m_specular = CarSelectDirLightColSpec;
    m_dirLights[0]->m_direction = CarSelectDirLightDir;
    m_dirLights[0]->SwitchLight(1);
    m_dirLights[0]->SetLightInfo();

    m_dirLights[1]->m_ambient = CarSelectDirLight2ColAmb;
    m_dirLights[1]->m_diffuse = CarSelectDirLight2ColDiff;
    m_dirLights[1]->m_specular = CarSelectDirLight2ColSpec;
    m_dirLights[1]->m_direction = CarSelectDirLight2Dir;
    m_dirLights[1]->SwitchLight(1);
    m_dirLights[1]->SetLightInfo();
}

// cCarSelect::SetUpViewPort(const sPoint &, const sPoint &)  (OG 0x0042bf00, 0x192 bytes; PS2 0x0031e790) -- centre the camera's rectangle on
// `position`, and switch the camera off when there is nothing to see.
void cCarSelect::SetUpViewPort(const sPoint &position, const sPoint &size)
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
            m_camera->SetFov(CarSelectCameraFov);
            m_camera->SetCameraActive();
            Vector at = CarSelectCameraPos;
            at += CarSelectCameraDir;
            m_camera->PointAtThereFromHere(Vector(CarSelectCameraPos), at, Vector(0.0f, 1.0f, 0.0f));
        } else {
            m_camera->m_active = 0;
        }
    }
}
