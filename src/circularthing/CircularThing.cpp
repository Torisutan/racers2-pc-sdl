// Circular Thing.cpp — cCircularThing (radial icon selector for the front-end menus). PS2 twin
// Circular Thing.cpp / cCircularThing. Backend base. See include/CircularThing.h for the layout.

#include "FloatBits.h"
#include "CircularThing.h"
#include "PortableMaths.h"
#include <string.h>
#include <math.h>
#include "OverlayTextures.h"   // cOverlayTextureManager::m_tex -- the icon texture records
#include "Overlay.h"   // cOverlay::Free (0x4b2e00) — the elements of the four overlay arrays
#include "MenuCtor.h"   // cMenuManager -- m_nextMenu / m_depth / m_stack[].item
#include "GameControl.h"   // gTheGameManager -- owns the sub-manager pointers (split-variable fix)
#include "MathsConstants.h"
#include "FloatToInt.h"

// Named constants of this file: retail keeps each at an address of its own, plain numbers are shared. Names [inferred].
static const float g_pt5_52fa2c = 0.5f;   // 0x0052fa2c
static const float g_pt30000001_52fa48 = 0.3f;   // 0x0052fa48
static const float g_1pt10000002_52fa4c = 1.1f;   // 0x0052fa4c

// [inferred names] Named in the source: retail loads them from memory where a plain number is folded or stored directly.
const float IconCircleRadius = 0.35f;   // 0x0052fa38
const float IconCircleSquash = 0.6896551f;   // 0x0052fa3c
const float FrontIconScale = 1.5f;   // 0x0052fa40
const float BackIconScale = 0.5f;   // 0x0052fa44

// The overlay/text-string manager singleton (gOverlayManager @0x00655228; see Overlay.h). Declared locally
// so this TU does not force a spine edit to Overlay.h. GrabOverlays claims its icon overlays through it.

// The cMENU manager singleton POINTER at 0x005544a8 (NOT the secondary manager @0x00554470). Update reads
// the currently-selected menu (+0x1a0) and the selection index (+0x198) from it. Same name/type as
// DemoMode.h / MenuBox.h / NameEntry.cpp use. Declared TU-locally to avoid a spine edit.
// g_menuManager: storage is a cGameManager member -- reached as gTheGameManager.<member> (split-variable fix 2026-12-04)

// File-scope FP pool constants Update loads by name (declared TU-locally; the OG folds none of these, so
// each must be its own memory operand rather than a compile-time literal). Addresses in the comment.
// Where the ring sits and how big its parts are, as fractions of the screen. The two floats scale and move the
// whole ring; their names are [inferred].
static const float CircularThingScale = 1.0f;   // 0x0052fa30
static const float CircularThingTop = 0.0f;     // 0x0052fa34
static const sPoint CircularThingPos(0.425f, CircularThingTop + 0.554f);                                   // 0x0055e610
static const sPoint CircularThingSize(CircularThingScale * 0.684f, CircularThingScale * 0.703f);           // 0x0055e618
static const sPoint CircularThingIconSize(CircularThingScale * 0.125f, CircularThingScale * 0.167f);       // 0x0055e648
static const sPoint CircularThingCentreOffset(0.0205f, -0.0169f);                                          // 0x0055e630
// The ring's two axes: it is tilted 40 degrees.
static const sPoint CircularThingXAxis(CircularThingScale * 0.6428f, CircularThingScale * 0.766f);         // 0x0055e628
static const sPoint CircularThingYAxis(CircularThingScale * 0.766f, CircularThingScale * -0.6428f);        // 0x0055e640

// Phase offset of the ring, and its spin speed in radians per second. Names [inferred].
float g_ctPhase55e63c = PI * 0.5f;      // 0x0055e63c
float g_ctSpinSpeed55e650 = PI * 1.5f;  // 0x0055e650
static const sPoint CircularThingShadowOffsetMult(0.015f, 0.04f);  // 0x0055e620


// The absolute value by clearing the sign bit, as in Menu.cpp and MenuItems.cpp. [inferred]
static inline float FloatAbs(float value)
{
    int magnitude = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(magnitude);
}

// cCircularThing::ReturnOverlays(int,int,int)  (OG 0x004126e0, 0x8b bytes; PS2 0x00317af0) — hand the
// icon overlays back to the overlay manager. The first flag releases the two 7th elements (b[6]@+0x34,
// a[6]@+0x18); then indices 5..0 are walked DOWN, releasing d[i]/c[i] under the third flag and
// b[i]/a[i] under the second. Each slot is null-guarded and cleared after Free().
// Body-confirmed vs PS2 0x317af0 (identical flag/array pairing and walk direction).
void cCircularThing::ReturnOverlays(int first, int second, int third)
{
    if (first != 0) {
        if (this->b[6] != 0) {
            this->b[6]->Free();
            this->b[6] = 0;
        }
        if (this->a[6] != 0) {
            this->a[6]->Free();
            this->a[6] = 0;
        }
    }
    // Indices 5..0 walked DOWN. MSVC strength-reduces the four indexed arrays to ONE moving pointer
    // (d/c/b/a = p[6]/p[0]/p[-7]/p[-14] off &c[i]) -- the OG shape; no hand-written pointer walk needed.
    int i = 5;
    do {
        if (third != 0) {
            if (this->d[i] != 0) {
                this->d[i]->Free();
                this->d[i] = 0;
            }
            if (this->c[i] != 0) {
                this->c[i]->Free();
                this->c[i] = 0;
            }
        }
        if (second != 0) {
            if (this->b[i] != 0) {
                this->b[i]->Free();
                this->b[i] = 0;
            }
            if (this->a[i] != 0) {
                this->a[i]->Free();
                this->a[i] = 0;
            }
        }
        i = i - 1;
    } while (i >= 0);
}

// cCircularThing::cCircularThing()  (OG 0x004122d0, 0x2e bytes; PS2 0x00317550) — zero the four index
// arrays in two paired loops: a[7] with b[7] (@+0/+0x1c), then c[6] with d[6] (@+0x38/+0x50).
// Body-confirmed vs PS2 0x317550 (identical loop pairing and counts).
cCircularThing::cCircularThing()
{
    int i;
    for (i = 0; i < 7; i++) {
        a[i] = 0;
        b[i] = 0;
    }
    for (i = 0; i < 6; i++) {
        c[i] = 0;
        d[i] = 0;
    }
}

// cCircularThing::Initialise()  (OG 0x00412300, 0x53 bytes; PS2 0x003175a0) — reset the state block
// (@+0x80..+0x94 = 0, the two selection indices @+0x98/+0x9c = -1, @+0xa0/+0xa4 = 0) and set every
// element of the float array @+0x68 to -1.0f. Body-confirmed vs PS2 0x3175a0.
void cCircularThing::Initialise()
{
    m_texturesLoaded = 0;
    m_on = 0;
    m_iconCount = 0;
    m_prevIconCount = 0;
    m_angle = 0.0f;
    m_targetAngle = 0.0f;
    m_menu = -1;
    m_highlight = -1;
    m_pulseTimer = 0.0f;
    m_fading = 0;
    for (int i = 0; i < 6; i++)
        e[i] = -1.0f;
}

// cCircularThing::SwitchOnOff(int)  (OG 0x00412f20, 0x48 bytes; PS2 0x003185e0) — store the on/off flag
// @+0x84; when switching OFF, hand every overlay back (ReturnOverlays(1,1,1)) and clear the selection
// state (@+0xa4 = 0, @+0x98 = -1, @+0x88/+0x8c = 0). Body-confirmed vs PS2 0x3185e0.
void cCircularThing::SwitchOnOff(int on)
{
    m_on = on;
    if (on == 0) {
        ReturnOverlays(1, 1, 1);
        m_fading = 0;
        m_menu = -1;
        m_iconCount = 0;
        m_prevIconCount = 0;
    }
}

// cCircularThing::ShutDown()  (OG 0x00412360, 0x2f bytes; PS2 0x00317600) — return all overlays, then, if this
// widget still owns its secondary textures (@+0x80), ask the overlay-texture manager to drop them and clear the
// flag.
void cCircularThing::ShutDown()
{
    ReturnOverlays(1, 1, 1);
    if (m_texturesLoaded != 0) {
        gTheGameManager.m_overlayTextureMgr->RemoveSecondaryCircularThingTextures();
        m_texturesLoaded = 0;
    }
}

// cCircularThing::Begin()  (OG 0x00412390, 0x20 bytes; PS2 0x00317650) — first activation only (guarded by the
// @+0x80 flag): set the flag and tail-call the overlay-texture manager to load this widget's secondary textures.
void cCircularThing::Begin()
{
    if (m_texturesLoaded == 0) {
        m_texturesLoaded = 1;
        gTheGameManager.m_overlayTextureMgr->LoadSecondaryCircularThingTextures();
    }
}

// cCircularThing::End()  (OG 0x004123b0, 0x2f bytes; PS2 0x00317690) — return all overlays, then, if this widget
// owns its secondary textures (@+0x80), clear the flag and drop the textures. (Same as ShutDown but clears the
// flag BEFORE the drop.)
void cCircularThing::End()
{
    ReturnOverlays(1, 1, 1);
    if (m_texturesLoaded != 0) {
        m_texturesLoaded = 0;
        gTheGameManager.m_overlayTextureMgr->RemoveSecondaryCircularThingTextures();
    }
}

// ---------------------------------------------------------------------------------------------
// cCircularThing::SetUpIconsForMenu(eMenuType menu)  (OG 0x00412f70, 0x201 bytes; PS2
// SetUpIconsForMenu__14cCircularThingF9eMenuTypeF @0x318630) -- body-confirmed against the twin.
//
// Choose which icons the radial selector shows for a given menu, spread them evenly around the circle,
// then re-grab the overlays and stamp each icon's texture rectangle onto its overlay pair.
//
// Slots left at -1 are unused: they get angle -1.0f as a sentinel and are SKIPPED when spacing the rest,
// which is what `i - skipped` does -- the visible icons stay evenly spaced no matter which slots are holes.
//
// NB THE PC BUILD DIFFERS FROM THE PS2 TWIN for menu 1: the PC shows SIX icons (count 6, including 0x10b)
// where the twin shows five (count 5, no 0x10b). PC behaviour is final for the PC deliverable.
int cCircularThing::SetUpIconsForMenu(int menu)
{
    int count = 0;

    int ids[6];
    memset(ids, -1, 6 * sizeof(int));

    switch (menu) {
    case 1:
        ids[0] = 0xfa;
        ids[1] = 0xfb;
        ids[2] = 0xfc;
        ids[3] = 0xfd;
        ids[4] = 0xfe;
        ids[5] = 0x10b;
        count = 6;
        break;
    case 2:
        count = 6;
        ids[0] = 0xff;
        ids[1] = 0x100;
        ids[2] = 0x101;
        ids[3] = 0x102;
        ids[4] = 0x103;
        ids[5] = 0x10b;
        break;
    case 0x13:
    case 0x15:
        count = 4;
        ids[0] = 0x100;
        ids[1] = 0x105;
        ids[2] = 0x104;
        ids[5] = 0x10b;
        break;
    case 0x1b:
        count = 6;
        ids[0] = 0x106;
        ids[3] = 0x107;
        ids[1] = 0x108;
        ids[2] = 0x109;
        ids[4] = 0x10a;
        ids[5] = 0x10b;
        break;
    }

    int skipped = 0;
    for (int i = 0; i < 6; i++) {
        if (ids[i] == -1) {
            skipped++;
            e[i] = -1.0f;
        } else {
            e[i] = ((PI + PI) / (float)count) * (float)(i - skipped);
        }
    }

    ReturnOverlays(0, 1, 0);
    GrabOverlays(0);

    cOverlayTextureManager *tbl = gTheGameManager.m_overlayTextureMgr;
    for (int i = 0; i < 6; i++) {
        if (e[i] != -1.0f) {
            if (a[i] != 0)
                a[i]->props.texture = tbl->m_tex[ids[i]];
            if (b[i] != 0)
                b[i]->props.texture = tbl->m_tex[ids[i]];
            if (a[i] != 0) {
                sPoint pos;
                pos.x = 0.5f;
                pos.y = 0.5f;
                a[i]->SetPosition(pos);
                sPoint size;
                size.x = 0.2f;
                size.y = 0.2f;
                a[i]->SetSize(size);
            }
        }
    }
    return count;
}

// ---------------------------------------------------------------------------------------------
// cCircularThing::CalcIconPos(float angle, sPoint &outPos, float &outScale)  (OG 0x00412ca0, 0x12b bytes;
// PS2 CalcIconPos__14cCircularThingFfR6sPointRf) -- body-confirmed against the twin.
//
// Map an angle around the ring to a screen position and a scale. The angle is first wrapped into
// [0, 2*PI) by repeated add/subtract (not fmod), then two sines of it drive a 2D basis:
//   pos = (XAxis * sin(a + phase - PI/2) + YAxis * -(sin(a + phase) * squash)) * radius
//       + CircularThingPos + CircularThingCentreOffset
// sin(a - PI/2) is -cos(a), so the first term is the horizontal sweep and the second the (squashed)
// vertical one -- the ring is drawn as a flattened ellipse seen at an angle.
//
// The scale keys off cos(a) = sin(a + PI/2): icons at the FRONT of the ring (cos > 0) grow by one gain,
// icons BEHIND it by another, so the near side reads as closer.
//
// The PC body never touches `this`.
void cCircularThing::CalcIconPos(float angle, sPoint &outPos, float &outScale)
{
    float twoPi = PI * 2.0f;
    while (angle < 0.0f)
        angle += twoPi;
    while (angle > twoPi)
        angle -= twoPi;

    float phase = angle;
    phase += g_ctPhase55e63c;
    float u = (float)Sin(phase - PI * 0.5f);
    float v = -((float)Sin(phase) * IconCircleSquash);

    outPos.x = (CircularThingYAxis.x * v + CircularThingXAxis.x * u) * IconCircleRadius;
    outPos.y = (CircularThingYAxis.y * v + CircularThingXAxis.y * u) * IconCircleRadius;
    outPos += CircularThingPos;
    outPos += CircularThingCentreOffset;

    float w = (float)Sin(angle + PI * 0.5f);
    outScale = (w > 0.0f ? FrontIconScale : BackIconScale) * w + 1.0f;
}

// ---------------------------------------------------------------------------------------------
// cCircularThing::SetUpFadeIcons(eMenuType menu)  (OG 0x00412dd0, 0x142 bytes; PS2
// SetUpFadeIcons__14cCircularThingF9eMenuType @0x00318440) -- body-confirmed against the twin.
//
// Build the fade-OUT icon set for the OLD menu when a menu change starts: grab a fresh overlay set
// (GrabOverlays(1) -> the c[]/d[] arrays), then for every still-visible slot (angle e[i] >= 0) copy the
// live a[i] icon's size/position/texture onto its c[i] fade twin, and place a half-size-offset shadow
// d[i] behind it (offset by CircularThingShadowOffsetMult * size). The two overlay pairs get the SAME
// five-dword texture rectangle (a[i]+0x30) as the on-screen icon so the cross-fade looks seamless.
void cCircularThing::SetUpFadeIcons(int menu)
{
    if (menu == -1)
        return;
    GrabOverlays(1);

    for (int i = 0; i < 6; i++) {
        if (e[i] >= 0.0f) {
            sPoint size;
            a[i]->GetSize(size);
            c[i]->SetSize(size);

            sPoint pos = a[i]->props.corner[0];
            sPoint half = size;
            half *= 0.5f;
            pos += half;
            c[i]->SetPosition(pos);
            c[i]->props.texture = a[i]->props.texture;

            d[i]->SetSize(size);
            sPoint shadow = size;
            shadow.x *= CircularThingShadowOffsetMult.x;
            shadow.y *= CircularThingShadowOffsetMult.y;
            pos += shadow;
            d[i]->SetPosition(pos);
            d[i]->props.texture = a[i]->props.texture;
        }
    }
}

// [inferred] Two small inlines of GrabOverlays: with them the sOverlayProps constructor calls
// cTextureRect::cTextureRect out of line, as retail does.
static inline const sOverlayTexture &TextureOf(const cOverlayTextureManager *m, int slot) { return m->m_tex[slot]; }
static inline void SetOverlayTexture(cOverlay *o, const sOverlayTexture &t) { o->props.texture = t; }

// ---------------------------------------------------------------------------------------------
// cCircularThing::GrabOverlays(int which)  (OG 0x004123e0, 0x2f1 bytes; PS2 GrabOverlays__14cCircularThingFi
// @0x003176e0) -- body-confirmed against the twin, call for call.
//
// Claim the radial selector's overlays from the overlay manager. A local sOverlayProps is built once
// (size 1x1, layer/flag fields 7/1, a -1 sentinel at f[10]) and handed to GetOverlay for every slot.
// For each of the 6 slots whose angle e[i] (@+0x68) is >= 0, grab TWO overlays at CircularThingIconSize and
// give the second (the drop shadow) colour (0,0,0,0x80): which==0 fills a[i] (@+0x00, layer 4) and b[i]
// (@+0x1c, layer 3); otherwise c[i] (@+0x38, layer 4) and d[i] (@+0x50, layer 3). The shadow SetColour is
// tail-merged across both arms (ecx = whichever shadow overlay the arm last touched).
// Then, only when which==0 and at least one slot filled, the CENTRE pair is grabbed into the SEVENTH
// elements a[6] (@+0x18, layer 2) and b[6] (@+0x34, layer 1): a[6] sits at CircularThingPos / CircularThingSize,
// b[6] the shadow at CircularThingPos + CircularThingSize*CircularThingShadowOffsetMult (component-wise), also
// (0,0,0,0x80). Both copy five dwords of texture rectangle from g_overlayTexMgr+0x1378.
//
// The OG walks a single base pointer at &d[0] (this+0x50): e[i]=p[6], a[i]=p[-0x14], b[i]=p[-0xd], c[i]=p[-6],
// d[i]=p[0], down-counting from 6.
void cCircularThing::GrabOverlays(int which)
{
    cOverlayTextureManager *texmgr = gTheGameManager.m_overlayTextureMgr;   // m_tex[0xf9] = the centre icon

    sOverlayProps props;
    props.i44 = 7;
    props.flags = 1;
    int filled = 0;
    for (int i = 0; i < 6; i++) {
        if (e[i] >= 0.0f) {
            if (which != 0) {
                c[i] = gOverlayManager.GetOverlay(props);
                c[i]->SetLayer(4);
                c[i]->SetSize(CircularThingIconSize);
                d[i] = gOverlayManager.GetOverlay(props);
                d[i]->SetLayer(3);
                d[i]->SetSize(CircularThingIconSize);
                d[i]->SetColour(cBGRA(0, 0, 0, 0x80));
            } else {
                a[i] = gOverlayManager.GetOverlay(props);
                a[i]->SetLayer(4);
                a[i]->SetSize(CircularThingIconSize);
                b[i] = gOverlayManager.GetOverlay(props);
                b[i]->SetLayer(3);
                b[i]->SetSize(CircularThingIconSize);
                b[i]->SetColour(cBGRA(0, 0, 0, 0x80));
            }
            filled++;
        }
    }

    if (which == 0 && filled > 0) {
        props.i44 = 1;   // centre pair uses flag 1, not 7
        if (a[6] == 0) {
            a[6] = gOverlayManager.GetOverlay(props);
            a[6]->SetLayer(2);
            a[6]->SetPosition(CircularThingPos);
            a[6]->SetSize(CircularThingSize);
            SetOverlayTexture(a[6], TextureOf(texmgr, 0xf9));
        }
        if (b[6] == 0) {
            b[6] = gOverlayManager.GetOverlay(props);
            b[6]->SetLayer(1);
            sPoint pos = CircularThingPos;
            sPoint shadow = CircularThingSize;
            shadow.x *= CircularThingShadowOffsetMult.x;
            shadow.y *= CircularThingShadowOffsetMult.y;
            pos += shadow;
            b[6]->SetPosition(pos);
            b[6]->SetSize(CircularThingSize);
            b[6]->SetColour(cBGRA(0, 0, 0, 0x80));
            SetOverlayTexture(b[6], TextureOf(texmgr, 0xf9));
        }
    }
}

// ---------------------------------------------------------------------------------------------
// cCircularThing::Update(float dt)  (OG 0x00412770, 0x528 bytes; PS2 Update__14cCircularThingFf @0x00317bf0)
// -- body-confirmed against the twin.
//
// Drive the radial selector each frame: detect a menu change, run the cross-fade of the old icon set,
// spin the ring toward the selected icon by the shorter way round, then place/scale/fade every icon and
// its shadow. Gated on the on/off flag (+0x84) and the active flag (+0x80).
//
// State fields (all dword @this+off): +0x88 count, +0x8c old count, +0x90 current angle, +0x94 target
// angle, +0x98 current menu, +0x9c pulsing-icon index, +0xa0 pulse timer, +0xa4 fade-active flag,
// +0xa8 fade timer; e[i] = +0x68 + i*4. Overlays: a[i]=+0x00, b[i]=+0x1c, c[i]=+0x38, d[i]=+0x50,
// centre a[6]=+0x18, b[6]=+0x34. Menu + selection come from the cMENU manager singleton (g_menuManager).
void cCircularThing::Update(float dt)
{
    if (m_on == 0 || m_texturesLoaded == 0)
        return;

    cMenuManager *menus = gTheGameManager.m_menuMgr;
    int menu = menus->m_nextMenu;
    int icon;
    if (menus->m_depth == 0)
        icon = -1;
    else
        icon = menus->m_stack[menus->m_depth - 1].item;

    if (menu != m_menu) {
        m_fading = 1;
        m_fadeTimer = g_pt5_52fa2c;
        SetUpFadeIcons(m_menu);
        m_prevIconCount = m_iconCount;
        m_iconCount = SetUpIconsForMenu(menu);
        m_angle = icon >= 0 && icon < 6 ? e[icon] : 0.0f;     // port: retail also reads e[-1], a pointer, when no menu is open
        m_pulseTimer = 0.0f;
        m_menu = menu;
    }

    unsigned char fadeAlpha = 0;
    if (m_fading != 0) {
        m_fadeTimer -= dt;
        if (m_fadeTimer <= 0.0f) {
            m_fading = 0;
            int centre = 0;
            if (m_iconCount == 0)
                centre = 1;
            ReturnOverlays(centre, 0, 1);
        }
        fadeAlpha = (unsigned char)FloatToInt(1.0f / g_pt5_52fa2c * m_fadeTimer * 255.0f);
        for (int i = 0; i < 6; i++) {
            if (c[i] != 0)
                c[i]->SetAlpha(fadeAlpha);
            if (d[i] != 0)
                d[i]->SetAlpha((unsigned char)(fadeAlpha >> 1));
        }
        if (m_prevIconCount > 0 && m_iconCount == 0) {
            if (a[6] != 0)
                a[6]->SetAlpha(fadeAlpha);
            if (b[6] != 0)
                b[6]->SetAlpha((unsigned char)(fadeAlpha >> 1));
        }
    }

    if (m_iconCount == 0)
        return;

    if (icon >= 0 && icon <= 5) {
        int next = icon;
        while (e[next] < 0.0f) {
            if (++next > 5)
                next = 0;
            if (next == icon)
                break;
        }
        icon = next;
        if (e[icon] >= 0.0f)
            m_targetAngle = e[icon];
    }

    float distance = FloatAbs(m_targetAngle - m_angle);
    if (distance > PI)
        distance = PI + PI - distance;
    int spinning = distance > 0.01f ? 1 : 0;
    if (spinning) {
        float step = g_ctSpinSpeed55e650 * dt;
        if (distance < FloatAbs(step)) {
            m_angle = m_targetAngle;
        } else {
            float target = m_targetAngle;
            while (target < m_angle)
                target += PI + PI;
            m_angle += (target - m_angle < PI ? 1.0f : -1.0f) * step;
            if (m_angle < 0.0f)
                m_angle += PI + PI;
            if (m_angle > PI + PI)
                m_angle -= PI + PI;
        }
    }

    m_pulseTimer -= dt;
    if (m_pulseTimer <= 0.0f) {
        if (spinning) {
            m_highlight = -1;
            m_pulseTimer = 0.0f;
        } else {
            m_highlight = icon;
            m_pulseTimer = g_pt30000001_52fa48 + g_pt30000001_52fa48;
        }
    }

    for (int i = 0; i < 6; i++) {
        if (e[i] >= 0.0f) {
            sPoint pos;
            float scale;
            CalcIconPos(m_angle - e[i], pos, scale);
            a[i]->SetPosition(pos);
            if (i == m_highlight) {
                float pulse = m_pulseTimer > g_pt30000001_52fa48 ? g_pt30000001_52fa48 + g_pt30000001_52fa48 - m_pulseTimer
                                                                 : m_pulseTimer;
                scale *= (g_1pt10000002_52fa4c - 1.0f) / g_pt30000001_52fa48 * pulse + 1.0f;
            }
            sPoint size = CircularThingIconSize;
            size *= scale;
            a[i]->SetSize(size);
            unsigned char alpha;
            if (m_fading != 0)
                alpha = (unsigned char)(0xff - fadeAlpha);
            else
                alpha = 0xff;
            a[i]->SetAlpha(alpha);
            sPoint offset = size;
            offset.x *= CircularThingShadowOffsetMult.x;
            offset.y *= CircularThingShadowOffsetMult.y;
            pos += offset;
            b[i]->SetPosition(pos);
            b[i]->SetSize(size);
            b[i]->SetAlpha((unsigned char)(alpha >> 1));
        }
    }

    if (m_fading != 0 && m_prevIconCount == 0) {
        unsigned char alpha = (unsigned char)(0xff - fadeAlpha);
        a[6]->SetAlpha(alpha);
        b[6]->SetAlpha((unsigned char)(alpha >> 1));
    } else {
        a[6]->SetAlpha(0xff);
        b[6]->SetAlpha(0x80);
    }
}
