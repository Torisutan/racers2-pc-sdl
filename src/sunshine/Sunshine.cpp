#include "FloatBits.h"
#include "Sunshine.h"
#include "Overlay.h"   // gOverlayManager (0x00655228, declared in its compiland header)
#include "ArrayConstruct.h"
#include "MobilePhysics.h"
#include "ObjectList.h"
#include "Renderer.h"
#include "MathsConstants.h"
#include "Camera.h"
#include "CollisionSystem.h"
#include "TerrainOcclusion.h"

// 0x0046ebc0. The PAL factory inlines this constructor.
cSunFlare::cSunFlare(sInitSun *init)
    : cObject(13, init, 0)
{
    m_orientation = init->m_orientation;
}

// 0x0046f6f0
void *cRegisterSunFlare::MakeGameObj(int /*version*/, void *initData)
{
    return new cSunFlare((sInitSun *)initData);
}

// UpdateObject, 0x0046f0a0. The clock comes from the physics system.
int cSunFlare::UpdateObject(float /*dt*/)
{
    float step = 1.0f / (150.0f / cAtomPhysics::PhysicsDeltaMS) * m_maxAlpha;
    if (!m_visible) {
        if (m_alpha > 0.0f)
            m_alpha -= step;
        if (m_alpha < 0.0f)
            m_alpha = 0.0f;
    } else {
        if (m_alpha < m_maxAlpha)
            m_alpha += step;
        if (m_alpha > m_maxAlpha)
            m_alpha = m_maxAlpha;
    }
    return 0;
}

// ShutDownObject, 0x0046f670
void cSunFlare::ShutDownObject()
{
    for (int i = 0; i < OverlayCount; ++i)
        m_overlays[i]->Free();
    for (int t = TextureCount - 1; t >= 0; --t)
        gpRenderer->UnloadTexture(m_textures[t], 1);
    cObject::ShutDownObject();
}

inline cRegisterSunFlare::cRegisterSunFlare()
    : cClassRegistration("cSunFlare")
{
}

cRegisterSunFlare gRegisterSunFlare; // 0x00571c20
cClassRegistration *pRegisterSunFlare = &gRegisterSunFlare;   // 0x00547248

// The PAL map names all three tables in cSunFlare::InitialiseObject.
static float FlareSizes[cSunFlare::FlareCount] = { // 0x005471a0
    0.33333334f, 0.06666667f, 0.055555556f, 0.0f, 0.013333334f, 0.05f, 0.06666667f,
    0.06666667f, 0.05f, 0.013333334f, 0.0f, 0.055555556f, 0.06666667f, 0.04f,
    0.0f, 0.05f, 0.013333334f, 0.04f, 0.025f, 0.0f, 0.013333334f
};
static int FlareTextures[cSunFlare::FlareCount] = { // 0x005471f4
    0, 1, 2, 1, 3, 2, 1, 1, 2, 3, 1, 2, 1, 1, 1, 1, 3, 1, 1, 1, 1
};


// InitialiseObject, 0x0046ec10
void cSunFlare::InitialiseObject()
{
    sOverlayProps props;
    cObjectList *objList = cObjectList::GetpObjList();

    static cBGRA FlareColours[FlareCount] = { // 0x00571bc4
        0xffffff80, 0xffd08040, 0xffa08040, 0, 0xffffffb0, 0xffc08040, 0xff808020,
        0xff808020, 0xffc08040, 0xffffffb0, 0, 0xffa08040, 0xffd08040, 0xff808040,
        0, 0xff808040, 0xffffffb0, 0xff808040, 0xff808020, 0, 0xff808040
    };

    cObject::InitialiseObject();

    m_textures[0] = gpRenderer->LoadTexture(
        "game data\\common\\effects\\common\\textures\\flares\\big_flare.tga", 0, -1, 1, 1);
    m_textures[1] = gpRenderer->LoadTexture(
        "game data\\common\\effects\\common\\textures\\flares\\sml_flare.tga", 0, -1, 1, 1);
    m_textures[2] = gpRenderer->LoadTexture(
        "game data\\common\\effects\\common\\textures\\flares\\sml_flare2.tga", 0, -1, 1, 1);
    m_textures[3] = gpRenderer->LoadTexture(
        "game data\\common\\effects\\common\\textures\\flares\\sml_flare3.tga", 0, -1, 1, 1);

    int i;
    for (i = 0; i < FlareCount; ++i) {
        m_sizes[i] = sPoint(FlareSizes[i], FlareSizes[i]);
        m_colours[i] = FlareColours[i];

        props.corner[0] = sPoint(0.0f, 0.0f);
        props.corner[1] = sPoint(0.0f, 0.0f);
        props.colour = cBGRA(0);
        props.angle = 0.0f;
        props.flags = 1;
        props.i44 = 4;
        props.texture.m_handle = m_textures[FlareTextures[i]];
        props.texture.m_uv[0] = cTextureUV(0.0f, 0.0f);
        props.texture.m_uv[1] = cTextureUV(1.0f, 1.0f);
        m_overlays[i] = gOverlayManager.GetOverlay(props);
        m_overlays[i]->SetScreenHold(SCREEN_HOLD_NONE);
        m_overlays[i]->SetVisibility(0);
    }

    // The last one covers the whole screen, without a picture.
    props.corner[0] = sPoint(0.0f, 0.0f);
    props.corner[1] = sPoint(1.0f, 1.0f);
    props.colour = cBGRA(0);
    props.angle = 0.0f;
    props.flags = 0;
    props.i44 = 2;
    props.texture.m_handle = -1;
    props.texture.m_uv[0] = cTextureUV(0.0f, 0.0f);
    props.texture.m_uv[1] = cTextureUV(1.0f, 1.0f);
    m_overlays[i] = gOverlayManager.GetOverlay(props);
    m_overlays[i]->SetScreenHold(SCREEN_HOLD_NONE);
    m_overlays[i]->SetVisibility(0);

    m_maxAlpha = 1.0f;
    m_alpha = 0.0f;
    m_visible = 0;
    m_numWorldCameras = objList->GetNumWorldCameras();
}

// The absolute value by clearing the sign bit, as in Wheel.cpp. [inferred]
static inline float FloatAbs(float value)
{
    int magnitude = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(magnitude);
}
#define MAX(a, b) ((a) > (b) ? (a) : (b))   // [inferred] both values are worked out again after the compare

// [inferred] Channel by channel, in the order of cBGRA::operator*=(float).
static inline unsigned char ToChannel(float value)
{
    return (unsigned char)FloatToInt(value * 255.0f);
}
static inline cBGRA Grey(float value)
{
    cBGRA colour;
    colour.r = colour.g = colour.b = colour.a = ToChannel(value);
    return colour;
}
static inline void Modulate(cBGRA &colour, cBGRA by)
{
    colour.r = (unsigned char)((colour.r * (unsigned)by.r) >> 8);
    colour.g = (unsigned char)((colour.g * (unsigned)by.g) >> 8);
    colour.b = (unsigned char)((colour.b * (unsigned)by.b) >> 8);
    colour.a = (unsigned char)((colour.a * (unsigned)by.a) >> 8);
}

// [inferred] The matrix lies below every other local of Render (0x0046f1d4), where VC6 puts the locals of an inline.
static inline void Rotate(Vector &v, const Quaternion &q)
{
    Matrix m;
    m = q;
    v *= m;
}

// Render, 0x0046f130 (PS2 0x002f4840). Line the flares up from the sun through the middle of the screen. They fade with the
// sun's distance from the middle and go out behind terrain or below ground.
void cSunFlare::Render()
{
    if (gpRenderer->m_detailLevel < 5 || gpRenderer->field_4d4 < 4 || m_numWorldCameras != 1)
        return;

    float aspect = (float)gCurrentCamera->m_viewRect.h / (float)gCurrentCamera->m_viewRect.w;
    Vector sun(0.0f, 0.0f, 8192.0f);
    cOcclusionDeterminer *occlusion = cOcclusionDeterminer::pOcclusionDeter;
    int i;
    for (i = 0; i < OverlayCount; ++i)
        m_overlays[i]->SetVisibility(0);

    gpRenderer->SetNoWorldMatrix();
    gpRenderer->CalculateMatrices();
    Rotate(sun, m_orientation);
    m_visible = 0;
    Vector screen;
    cCollisionInfo hit;
    if (gpRenderer->TransformAndProject(sun, screen) <= 0.0f)
        return;
    float brightness = 1.0f - MAX(FloatAbs(screen.x), FloatAbs(screen.y)) * 0.5f;
    if (brightness <= 0.0f)
        return;

    if (!gpRenderer->SunIsVisibleAt(screen.x, screen.y, m_visible)) {
        const Vector &eye = *gCurrentCamera->GetPosition();
        m_visible = pCollisionSystem->RayIntersect(eye, sun, hit) != 1;
    }
    if (occlusion != 0 && occlusion->m_underground == 1)
        m_visible = 0;
    if (m_alpha <= 0.0f)
        return;

    brightness *= m_alpha;
    float edge = MAX((1.0f - MAX(FloatAbs(screen.x), FloatAbs(screen.y))) * m_alpha, 0.0f);
    cBGRA tint = Grey(brightness);
    cBGRA rest = Grey(edge);

    screen.x *= 0.5f;
    screen.y *= -0.5f;
    sPoint step;
    step.x = screen.x / 16.0f;
    step.x *= 2.0f;
    step.y = screen.y / 16.0f;
    step.y *= 2.0f;
    screen += Vector(0.5f, 0.5f, 0.0f);
    sPoint positions[FlareCount];
    positions[0] = sPoint(screen.x, screen.y);
    for (i = 1; i < FlareCount; ++i) {
        positions[i] = positions[i - 1];
        positions[i] -= step;
    }

    for (i = 0; i < FlareCount; ++i) {
        float width = m_sizes[i].x * 2.0f;
        sPoint size(width * aspect, m_sizes[i].y * 2.0f);
        cBGRA colour = tint;
        Modulate(colour, m_colours[i]);
        m_overlays[i]->Jump();      // port: this is the place in this picture already
        m_overlays[i]->SetPosition(positions[i]);
        m_overlays[i]->SetSize(size);
        m_overlays[i]->SetColour(colour);
        m_overlays[i]->SetVisibility(1);
        tint = rest;
    }

    if (brightness > 0.75f) {
        unsigned glare = ToChannel((brightness - 0.75f) * 4.0f);
        cBGRA colour = m_colours[0];
        cBGRA whole;
        whole.r = (unsigned char)((colour.r * glare) >> 8);
        whole.g = (unsigned char)((colour.g * glare) >> 8);
        whole.b = (unsigned char)((colour.b * glare) >> 8);
        whole.a = (unsigned char)((colour.a * glare) >> 8);
        m_overlays[FlareCount]->Jump();         // port
        m_overlays[FlareCount]->SetColour(whole);
        m_overlays[FlareCount]->SetVisibility(1);
    }
}
