// Rain.cpp — cWorldRain (per-camera rain effect). PS2 twin Rain.cpp / cWorldRain.
// One instance per player camera, created by cWorldRainManager. Base cEffectRenderer (abstract).

#include "ObjectAt.h"
#include "FloatToInt.h"   // FloatToInt (attested header inline)
#include "Rain.h"
#include "SubFrame.h"
#include "Overlay.h"          // cOverlay::Free (0x4b2e00)
#include "SoundInterface.h"   // cSoundInterface::GetSoundSystem + SfxRemoveAllFromObj (slot 16, vtable +0x40)
#include "MemorySystem.h"     // cMemorySystem::GetMemorySys / FreeMemory
#include "Renderer.h"         // cRenderer::UnloadTexture (0x4c0ee0) / UnloadMaterial (0x4c1050)
#include "MathsConstants.h"
#include "InitSoundEffect.h"    // sInitSoundEffect
#include "PrimitiveBuffer.h"


#include "RenderGroup.h"   // cRenderGroup spine -- ~cRenderGroup() 0x004a7cc0 (shared prim teardown)
#include "Camera.h"
#include "Random.h"
#include "TerrainOcclusion.h"   // cOcclusionDeterminer
#include "ReverbArea.h"         // cReverbAreaManager::IsOutsideAllAreas
#include "MobilePhysics.h"      // cAtomPhysics
#include "SoundEffect.h"        // cSoundEffect::StartSound
#include "ActiveLights.h"
#include "Lighting.h"           // sColour
#include "Textures.h"           // cMaterial
#include "VertexBuffer.h"
#include "LegoCheats.h"         // cLegoCheatDetector
#include "Secondaries.h"        // cSecondaryManager
#include "GameControl.h"        // gTheGameManager

// cWorldRain::RenderDirectly(void*)  (OG 0x0046cba0, 0x72e; PS2 0x002f32c0) -- keep the rain 10 units tip of the camera,
// write one centre (and, with full detail, a small cross at its tip) for every drop that is not too close to the eye, and
// draw both groups as bright as the rain is heavy.
void cWorldRain::RenderDirectly(void * /*pView*/)
{
    Vector ahead;
    camera->MobilePhysics()->GetRotationMat()->GetColumn(2, ahead);
    ahead *= 10.0f;
    const Vector &position = *camera->MobilePhysics()->GetPosition();
    Vector eye = position;
    Vector centre = position;
    centre += ahead;
    Vector move = origin;
    move -= centre;
    origin = centre;
    if (move.GetLength() > 5.0f)
        SetupRainDrops();

    if (intensity > 0.0f) {
        int count = 0;
        cActiveLights lights;
        cMaterial *mat = gpRenderer->GetMaterial(material);
        sColour colour(0.75f, 0.75f, 1.0f, 1.0f);
        Quaternion identity(Vector(0.0f, 0.0f, 0.0f), 1.0f);
        Vector zero(0.0f, 0.0f, 0.0f);
        gpRenderer->SetWorldMatrix(&identity, &zero);
        lights.mask = 0;
        gpRenderer->SetupLights(&zero, 0.0f, 0, lights);

        Vector streak = eye;
        streak -= origin;
        streak.y = 0.0f;
        if (streak.x * streak.x + streak.z * streak.z == 0.0f)
            streak = Vector(1.0f, 0.0f, 1.0f);
        if (gTheGameManager.m_secondaryMgr->m_cheatDetector->IsCheatActive(eCheatTopDown))
            streak = Vector(0.0f, -1.0f, 0.0f);
        streak.Normalise();
        streak *= cameraSpeed < 0.5f ? cameraSpeed : 0.5f;
        move.y = 0.0f;
        Vector drift = wind;
        drift *= 1.5f;
        streak += drift;
        Vector tip = streak;
        tip *= 0.8f;

        // port: the drops fall by `wind` with each step; between two of them they have not got that far
        Vector back = wind;
        back *= gSubFrame;

        cVertexBuffer *buffer = rainGroup->fc;
        buffer->SetDirectAccess(1);
        if (buffer->Open(0, 0, 1, 1) == 1) {
            char *vertex = buffer->GetVertexOffset(0) + buffer->GetVectorOffset();
            int stride = buffer->GetVertexSize();
            const Vector *dropNow = dropPositions;
            for (int i = 0; i < dropCount; i++, dropNow++) {
                Vector place = *dropNow;
                place -= back;
                const Vector *drop = &place;
                move.x = drop->x - eye.x;
                move.z = drop->z - eye.z;
                if (move.GetLengthSquared() >= 2.25f) {
                    *ObjectAt<Vector>(vertex) = *drop;
                    vertex += stride;
                    ObjectAt<Vector>(vertex)->x = drop->x + streak.x;
                    ObjectAt<Vector>(vertex)->y = drop->y + streak.y;
                    ObjectAt<Vector>(vertex)->z = drop->z + streak.z;
                    vertex += stride;
                    if (drawTips) {
                        Vector along;
                        Vector across;
                        along.y = across.y = drop->y + tip.y;
                        float x;
                        along.x = x = drop->x + tip.x;
                        float z = drop->z + tip.z;
                        along.z = z - 0.015f;
                        across.x = x - 0.015f;
                        across.z = z;
                        *ObjectAt<Vector>(vertex) = along;
                        vertex += stride;
                        *ObjectAt<Vector>(vertex) = across;
                        vertex += stride;
                        along.z += 0.03f;
                        across.x += 0.03f;
                        *ObjectAt<Vector>(vertex) = along;
                        vertex += stride;
                        *ObjectAt<Vector>(vertex) = across;
                        vertex += stride;
                    } else {
                        vertex += stride * 4;
                    }
                    count++;
                }
            }
            buffer->Close(1);
        }
        buffer->SetDirectAccess(0);
        rainGroup->SetNumPrimitives(count);
        rainGroup->SetNumVertices(count * 6);

        if (count > 0) {
            if (drawStreaks) {
                float fade = drawTips ? intensity / 8.0f : intensity / 4.0f;
                sColour shade = colour;
                shade *= fade;
                mat->SetLightColour(shade);
                gpRenderer->ProcessAndRenderGeometry(*rainGroup);
            }
            if (drawTips) {
                secondaryGroup->SetNumPrimitives(count * 4);
                secondaryGroup->SetNumVertices(count * 6);
                float fade = drawStreaks ? intensity / 8.0f : intensity / 4.0f;
                sColour shade = colour;
                shade *= fade;
                mat->SetLightColour(shade);
                gpRenderer->ProcessAndRenderGeometry(*secondaryGroup);
            }
        }
    }
}

// PC 0x0046d2d0, PAL 0x002f3990. The two draw groups share a vertex buffer.
void cWorldRain::Shutdown()
{
    cSoundInterface::GetSoundSystem(1)->SfxRemoveAllFromObj(this);
    flashOverlay->Free();
    for (int i = 0; i < ScreenDropCount; ++i) {
        drops[i].overlay1->Free();
        drops[i].overlay2->Free();
    }
    gpRenderer->UnloadTexture(dropTexture2, 1);
    gpRenderer->UnloadTexture(dropTexture1, 1);

    if (secondaryGroup) {
        secondaryGroup->fc = 0;
        delete secondaryGroup;
        secondaryGroup = 0;
    }
    if (rainGroup) {
        delete rainGroup;
        rainGroup = 0;
    }
    gpRenderer->UnloadTexture(rainTexture, 1);
    gpRenderer->UnloadMaterial(material);
    if (dropPositions) {
        cMemorySystem *memory = cMemorySystem::GetMemorySys();
        memory->FreeMemory(dropPositions);
    }
}

// [inferred] A random value from -range to range; Camera Shaker, Wind.cpp and Explosion Effects have helpers of this purpose. PS2 multiplies
// the centred draw by 10 and then by 2 at all three places (0x002f3b84 to 0x002f3bc8). The local `value` is known only from the bytes.
static inline float RandomSpread(cRandomWrapper *random, float range)
{
    float value = (random->GetNonCriticalRandFloat() - 0.5f) * range * 2.0f;
    return value;
}

// cWorldRain::SetupRainDrops()  (OG 0x0046d3c0, 0x174 bytes; PS2 0x002f3aa0) -- find out whether the camera is outside,
// which sets the intensity, and scatter the drops up to 10 units around the origin along each axis.
void cWorldRain::SetupRainDrops()
{
    if (cOcclusionDeterminer::pOcclusionDeter != 0)
        outside = cOcclusionDeterminer::pOcclusionDeter->m_underground != 1;
    if (outside == 1) {
        cReverbAreaManager *manager = gTheGameManager.m_reverbAreaMgr;
        outside = manager->IsOutsideAllAreas(camera);
    }
    intensity = outside == 0 ? 0.0f : 1.0f;
    Vector *drop = dropPositions;
    for (int i = 0; i < dropCount; i++, drop++) {
        // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
        float spreadZ = RandomSpread(gRandom(), 10.0f);
        float spreadY = RandomSpread(gRandom(), 10.0f);
        float spreadX = RandomSpread(gRandom(), 10.0f);
        Vector spread(spreadX, spreadY, spreadZ);
        *drop = origin;
        *drop += spread;
    }
}

// [inferred] A random lens coordinate, just off either screen edge at the extremes. The PS2 calls gRandom and the draw for these
// two values and expands them for size and life; the finished cScreenSnow::Regenerate 0x0046d880 has the same helper.
static inline float GetRandomPos()
{
    float position = (gRandom()->GetNonCriticalRandFloat() - 0.1f) * 1.2f;
    return position;
}

// cScreenRain::Regenerate(float)  (OG 0x0046b310, 0x15b; PS2 expands it in cWorldRain::Update 0x002f2400) -- start a new drop
// on the lens: random size and place, 100 to 200 updates to live. `aspect` stretches it for the shape of the screen.
// The life is drawn into the parameter (its slot [ebp+8] holds the value at 0x0046b44a), the sum as a statement of its own.
// The local in GetRandomPos and GetScaledRand for the size are known only from the bytes (owner OK 24.12.2026).
void cScreenRain::Regenerate(float aspect)
{
    float size = gRandom()->a1.GetScaledRand(0.01f);
    size += 0.015f;
    // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
    float positionY = GetRandomPos();
    float positionX = GetRandomPos();
    sPoint position(positionX, positionY);
    overlay1->SetPosition(position);
    overlay1->SetSize(sPoint(size, size * aspect));
    overlay2->SetPosition(position);
    overlay2->SetSize(sPoint(size, size * aspect));
    overlay1->Jump();       // port
    overlay2->Jump();
    aspect = gRandom()->GetNonCriticalRandFloat() * 100.0f;
    aspect += 100.0f;
    life = FloatToInt(aspect);
    speed = 0;
    age = 0;
    targetSpeed = 0;
}

// PC 0x0046b470, PAL 0x002f0e70. Each screen drop constructs its two overlays as null.
cWorldRain::cWorldRain(sInitRain *pInit, cCamera *cam)
    : dropPositions(0), flashOverlay(0), rainGroup(0), secondaryGroup(0)
{
    dropCount = pInit->dropCount;
    camera = cam;
}

// PC 0x0046d540, PAL cWorldRainManager::cWorldRainManager(sInitRain *). Keep a copy of the spawn block; the
// per-camera effects are built later by InitialiseObject.
cWorldRainManager::cWorldRainManager(sInitRain *pInit)
    : cObject(9, pInit, 0), count(0)
{
    init = *pInit;
}

// cWorldRainManager::UpdateObject(float)  (OG 0x0046d6f0, slot 6; PS2 cWorldRainManager::UpdateObject @0x2f3e30)
// -- tick every per-camera child rain effect (its virtual Update, slot 1); returns 0. `dt` is unused.
int cWorldRainManager::UpdateObject(float dt)
{
    (void)dt;
    for (int i = 0; i < count; i++)
        children[i]->Update();
    return 0;
}

// cWorldRainManager::ShutDownObject()  (OG 0x0046d730, slot 7; PS2 @0x2f3f10) -- shut down and delete every
// per-camera child (highest index first), then run the cObject base teardown.
void cWorldRainManager::ShutDownObject()
{
    for (int i = count - 1; i >= 0; i--) {
        children[i]->Shutdown();
        delete children[i];
    }
    cObject::ShutDownObject();
}

// PAL 0x002f3ea0. Both weather managers share the PC body at 0x0046ead0.
void cWorldRainManager::Render()
{
    for (int i = 0; i < count; ++i)
        children[i]->Render();
}

// cRegisterWorldRain::MakeGameObj(type, pInit)  (OG 0x0046d7a0; PS2 cRegisterWorldRain @0x2f4010) -- allocate
// and construct the rain manager from the spawn descriptor; the ctor self-registers it.
void *cRegisterWorldRain::MakeGameObj(int type, void *pInit)
{
    (void)type;
    return new cWorldRainManager((sInitRain *)pInit);
}


// cWorldRain::Initialise()  (OG 0x0046b4d0, 0xe5c; PS2 0x002f0f00; slot 0) -- calm rain round the origin: the drops, one
// vertex buffer with six vertices for each of them, the streaks (lines) and, with detail above 6, the crosses at their
// tips (triangles), the two overlays of every drop on the lens, the lightning flash and the three thunder sounds.
// The PS2 names the first and the last table Strings and Thunder; Files is [inferred].
void cWorldRain::Initialise()
{
    sOverlayProps props;
    origin = Vector(0.0f, 0.0f, 0.0f);
    cameraPosition = Vector(0.0f, 0.0f, 0.0f);
    wind = Vector(0.0f, -0.3f, 0.0f);
    windTimer = -300;
    thunderTimer = cAtomPhysics::PhysicsFPS * 7;
    outside = 1;
    intensity = 1.0f;
    aspect = 1.3f * ((float)camera->m_viewRect.w / (float)camera->m_viewRect.h);
    drawTips = 1;
    drawStreaks = 1;
    drawTips = gpRenderer->m_detailLevel > 6;

    cMemorySystem *memory = cMemorySystem::GetMemorySys();
    dropPositions = (Vector *)memory->GetMemoryHigh((size_t)dropCount * sizeof(Vector), "Rain drops");
    SetupRainDrops();

    cPrimitiveBuffer *primitives;
    cShadeProps shade;
    shade.f04 = cRGBA(0, 0, 0, 0);
    shade.f08 = cRGBA(0, 0, 0, 0);
    shade.f0c = cRGBA(0, 0, 0, 0);
    shade.f10 = 0.0f;
    shade.f14 = 0.0f;
    shade.f18 = 0.0f;
    shade.f00 = 2;
    material = gpRenderer->LoadMaterial(shade, 0);
    rainTexture = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\rain scale.tga", 0, -1, 1, 1);

    rainGroup = new cRenderGroup;
    rainGroup->SetNumPrimitives(dropCount);
    rainGroup->SetNumVertices(dropCount * 2);
    rainGroup->SetVertexBuffer(gpRenderer->CreateVertexBuffer(9, dropCount * 6, 1, 1));
    rainGroup->SetMaterial(material);
    rainGroup->SetFlag5(1);
    rainGroup->m_textureBlends.Clear();
    rainGroup->m_textureBlends.AddBlend(0, rainTexture, 0, 0);

    cVertexBuffer *buffer = rainGroup->GetVertexBuffer();
    if (buffer->Open(0, 0, 1, 0) == 1) {
        buffer->SetVertex(0);
        for (int i = 0; i < dropCount; i++) {
            buffer->SetVector(Vector(0.0f, 0.0f, 0.0f));
            buffer->SetTextureCoord(0, cTextureUV(0.5f, 1.0f));
            buffer->SetNextVertex();
            buffer->SetVector(Vector(0.0f, 0.0f, 0.0f));
            buffer->SetTextureCoord(0, cTextureUV(0.5f, 0.0f));
            buffer->SetNextVertex();
            buffer->SetVector(Vector(0.0f, 0.0f, 0.0f));
            buffer->SetTextureCoord(0, cTextureUV(1.0f, 0.2f));
            buffer->SetNextVertex();
            buffer->SetVector(Vector(0.0f, 0.0f, 0.0f));
            buffer->SetTextureCoord(0, cTextureUV(1.0f, 0.2f));
            buffer->SetNextVertex();
            buffer->SetVector(Vector(0.0f, 0.0f, 0.0f));
            buffer->SetTextureCoord(0, cTextureUV(1.0f, 0.2f));
            buffer->SetNextVertex();
            buffer->SetVector(Vector(0.0f, 0.0f, 0.0f));
            buffer->SetTextureCoord(0, cTextureUV(1.0f, 0.2f));
            buffer->SetNextVertex();
        }
        buffer->Close(1);
    }

    if (drawStreaks == 1) {
        rainGroup->SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_3, dropCount * 2));
        primitives = rainGroup->GetPrimitiveBuffer();
        if (primitives->Open(0, 0, 1) == 1) {
            unsigned short *index = primitives->indexBase;
            for (int i = 0; i < dropCount; i++) {
                int vertex = i * 6;
                *index++ = (unsigned short)vertex;
                *index++ = (unsigned short)(vertex + 1);
            }
            primitives->Close(1, 1);
        }
    }
    gpRenderer->FinaliseRenderGroup(*rainGroup);

    if (drawTips) {
        secondaryGroup = new cRenderGroup;
        secondaryGroup->SetNumPrimitives(dropCount * 4);
        secondaryGroup->SetNumVertices(dropCount * 6);
        secondaryGroup->SetVertexBuffer(buffer);
        secondaryGroup->SetPrimitiveBuffer(gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, dropCount * 12));
        secondaryGroup->SetMaterial(material);
        secondaryGroup->SetFlag5(1);
        secondaryGroup->m_textureBlends.Clear();
        secondaryGroup->m_textureBlends.AddBlend(0, rainTexture, 0, 0);

        primitives = secondaryGroup->GetPrimitiveBuffer();
        if (primitives->Open(0, 0, 1) == 1) {
            unsigned short *index = primitives->indexBase;
            for (int i = 0; i < dropCount; i++) {
                int vertex = i * 6;
                *index++ = (unsigned short)vertex;
                *index++ = (unsigned short)(vertex + 1);
                *index++ = (unsigned short)(vertex + 2);
                *index++ = (unsigned short)vertex;
                *index++ = (unsigned short)(vertex + 1);
                *index++ = (unsigned short)(vertex + 3);
                *index++ = (unsigned short)vertex;
                *index++ = (unsigned short)(vertex + 1);
                *index++ = (unsigned short)(vertex + 4);
                *index++ = (unsigned short)vertex;
                *index++ = (unsigned short)(vertex + 1);
                *index++ = (unsigned short)(vertex + 5);
            }
            primitives->Close(1, 1);
        }
        gpRenderer->FinaliseRenderGroup(*secondaryGroup);
    }

    dropTexture1 = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\raindrop1.tga", 0, -1, 1, 1);
    dropTexture2 = gpRenderer->LoadTexture("game data\\common\\effects\\common\\textures\\raindrop2.tga", 0, -1, 1, 1);

    props.colour = 0xffffffff;
    props.flags = 0;
    props.cameraType = 3;
    props.texture = cTextureRect(dropTexture1, cTextureUV(0.0f, 1.0f), cTextureUV(1.0f, 0.0f));
    props.angle = 0.0f;
    int i;
    for (i = 0; i < ScreenDropCount; i++) {
        props.corner[0] = sPoint(0.0f, 0.0f);
        props.corner[1] = props.corner[0];
        props.corner[1] += sPoint(0.05f, 0.05f);
        props.texture.m_handle = dropTexture2;
        props.i44 = 2;
        drops[i].overlay1 = gOverlayManager.GetOverlay(props);
        drops[i].overlay1->SetScreenHold(SCREEN_HOLD_NONE);
        drops[i].overlay1->SetVisibility(0);
        props.texture.m_handle = dropTexture1;
        props.i44 = 6;
        drops[i].overlay2 = gOverlayManager.GetOverlay(props);
        drops[i].overlay2->SetScreenHold(SCREEN_HOLD_NONE);
        drops[i].overlay2->SetVisibility(0);
        drops[i].visible = 0;
    }

    props.texture.m_handle = -1;
    props.colour = cBGRA(0xff, 0xc0, 0xc0, 0);
    props.cameraType = 3;
    props.corner[0] = sPoint(0.0f, 0.0f);
    props.corner[1] = sPoint(1.0f, 1.0f);
    props.i44 = 3;
    flashOverlay = gOverlayManager.GetOverlay(props);
    flashOverlay->SetVisibility(0);

    static String24 Strings[3] = { "Thunder1", "Thunder2", "Thunder3" };
    static sFileName Files[3] = {
        "Game Data\\sounds\\common\\weather\\thund_02.vag",
        "Game Data\\sounds\\common\\weather\\thund_03.vag",
        "Game Data\\sounds\\common\\weather\\thund_04.vag"
    };
    static sInitSoundEffect Thunder[3] = {
        sInitSoundEffect(Strings[0], Files[0], "NON C OBJECT", 1),
        sInitSoundEffect(Strings[1], Files[1], "NON C OBJECT", 1),
        sInitSoundEffect(Strings[2], Files[2], "NON C OBJECT", 1)
    };
    cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);
    for (i = 0; i < 3; i++) {
        sound->SfxAddSound(&Thunder[i], this, 0);
        thunder[i] = sound->SfxGetSound(this, &Strings[i]);
        thunder[i]->SetFlags(0x100);
    }
}

// cWorldRain::Update()  (OG 0x0046c360, 0x765; PS2 0x002f2400) -- fade the rain in or out as the camera leaves or enters a
// shelter, change the wind now and then, move the drops and keep them within 10 units of the origin, and run the drops on
// the lens and the thunder.
// The camera direction is read value by value, as in cWorldSnow::Update 0x0046dcd0 (byte-identical).
// manager is a local as in SetupRainDrops below.
// NEAR-OK: the sum for drop->z (0x0046c6aa) has its operands the other way round.
int cWorldRain::Update()
{
    Vector move;
    int splash = 0;
    Vector high;
    Vector low;
    high = origin;
    low = origin;

    if (cOcclusionDeterminer::pOcclusionDeter != 0)
        outside = cOcclusionDeterminer::pOcclusionDeter->m_underground != 1;
    if (outside == 1) {
        cReverbAreaManager *manager = gTheGameManager.m_reverbAreaMgr;
        outside = manager->IsOutsideAllAreas(camera);
    }
    if (outside == 1) {
        if (intensity < 1.0f)
            intensity += cAtomPhysics::Physics30FPSRatio * (1.0f / 120.0f);
        if (intensity > 1.0f)
            intensity = 1.0f;
    } else {
        if (intensity > 0.0f)
            intensity -= cAtomPhysics::Physics30FPSRatio * (1.0f / 15.0f);
        if (intensity < 0.0f)
            intensity = 0.0f;
    }

    high.x += 10.0f;
    high.y += 10.0f;
    high.z += 10.0f;
    low.x -= 10.0f;
    low.y -= 10.0f;
    low.z -= 10.0f;

    if (windTimer == -300) {
        if (gRandom()->GetNonCriticalRandFloat() > 0.995f) {
            // The last number is drawn first, as in the original; the order of arguments depends on the compiler.
            float windZ = (gRandom()->GetNonCriticalRandFloat() - 0.5f) * 0.15f;
            float windX = (gRandom()->GetNonCriticalRandFloat() - 0.5f) * 0.15f;
            windStep = Vector(windX, -0.3f, windZ);
            windStep -= wind;
            windTimer = 400;
            windStep *= 0.0025f;
        }
    } else {
        windTimer--;
        if (windTimer > 0)
            wind += windStep;
    }

    Vector *drop = dropPositions;
    for (int i = 0; i < dropCount; i++, drop++) {
        if (drop->x > high.x)
            drop->x -= 20.0f;
        else if (drop->x < low.x)
            drop->x += 20.0f;
        if (drop->y > high.y)
            drop->y -= 20.0f;
        else if (drop->y < low.y)
            drop->y += 20.0f;
        if (drop->z > high.z)
            drop->z -= 20.0f;
        else if (drop->z < low.z)
            drop->z += 20.0f;
        *drop += wind;
    }

    if (camera != 0) {
        move = *camera->MobilePhysics()->GetPosition();
        move -= cameraPosition;
        cameraPosition = *camera->MobilePhysics()->GetPosition();
        cameraSpeed = move.GetLength();
        Matrix rotation = *camera->MobilePhysics()->GetRotationMat();
        Vector forward;
        forward.x = rotation.Get(0, 2);
        forward.y = rotation.Get(1, 2);
        forward.z = rotation.Get(2, 2);
        if (cameraSpeed > 0.005f) {
            if (forward.DotProduct(move) > 0.0f) {
                float chance = gRandom()->GetNonCriticalRandFloat();
                if (chance > 1.0f - (cameraSpeed < 1.0f ? cameraSpeed : 1.0f) * 0.5f)
                    splash = 1;
            }
        } else if (forward.DotProduct(wind) < 0.0f) {
            if (gRandom()->GetNonCriticalRandFloat() > 0.95f)
                splash = 1;
        }
    }

    for (int j = 0; j < ScreenDropCount; j++) {
        if (drops[j].visible == 1) {
            if (drops[j].age++ >= 30) {
                drops[j].targetSpeed = FloatToInt(gRandom()->GetNonCriticalRandFloat(8.0f)) + 2;
                drops[j].age = 0;
            }
            if (drops[j].speed < drops[j].targetSpeed)
                drops[j].speed++;
            else if (drops[j].speed > drops[j].targetSpeed)
                drops[j].speed--;
            sPoint position = drops[j].overlay1->props.corner[0];
            sPoint slide(0.0f, (float)drops[j].speed / 8000.0f);
            slide.x = (position.x - 0.5f) * (cameraSpeed * 0.012f);
            slide.y += (position.y + 1.0f) * (cameraSpeed * 0.005f);
            drops[j].overlay1->MovePosition(slide);
            drops[j].overlay2->MovePosition(slide);
            if (--drops[j].life <= 0)
                drops[j].visible = 0;
        } else if (splash == 1) {
            splash = 0;
            if (outside == 1) {
                drops[j].Regenerate(aspect);
                drops[j].visible = 1;
            }
        }
        cBGRA colour;
        colour.a = (unsigned char)drops[j].life;
        colour.b = (unsigned char)drops[j].life;
        colour.g = (unsigned char)drops[j].life;
        colour.r = (unsigned char)drops[j].life;
        drops[j].overlay1->SetColour(colour);
        drops[j].overlay2->SetColour(colour);
    }

    thunderTimer--;
    if (thunderTimer < -120 && outside == 1)
        thunderTimer = FloatToInt((float)cAtomPhysics::PhysicsFPS * gRandom()->GetNonCriticalRandFloat(30.0f));
    if (thunderTimer == 0) {
        flashEnabled = FloatToInt(gRandom()->GetNonCriticalRandFloat());
        thunder[flashEnabled]->StartSound();
        if (flashEnabled == 1) {
            if (gRandom()->GetNonCriticalRandFloat(4.0f) <= 2.5f)
                flashEnabled = 0;
        }
    }
    if (thunderTimer == -120)
        thunder[2]->StartSound();
    return 1;
}

// PC 0x0046cad0, PAL 0x002f3190.
void cWorldRain::Render()
{
    if (camera != gCurrentCamera) {
        for (int i = 0; i < ScreenDropCount; ++i) {
            drops[i].overlay1->SetVisibility(0);
            drops[i].overlay2->SetVisibility(0);
        }
    } else {
        for (int i = 0; i < ScreenDropCount; ++i) {
            drops[i].overlay1->SetVisibility(drops[i].visible);
            drops[i].overlay2->SetVisibility(drops[i].visible);
        }
        cRenderer *renderer = gpRenderer;
        renderer->AddSorted(RENDER_TYPE_4, 0, this, 1);
    }

    if (thunderTimer <= 0 && thunderTimer > -50 && flashEnabled == 1) {
        int alpha = (thunderTimer + 50) * 4;
        if (alpha >= 255)
            alpha = 255;
        flashOverlay->SetAlpha((unsigned char)alpha);
        flashOverlay->SetVisibility(1);
    } else {
        flashOverlay->SetVisibility(0);
    }
}

#include "ObjectList.h"   // cObjectList::GetpObjList (0x004a2dd0) / GetNumWorldCameras (0x004ab1c0)
                          // / GetWorldCamera (0x004ab220)

// PC 0x0046d5d0, PAL 0x002f3c10. Split the drop count across up to four cameras,
// scale for render detail and initialise one effect for each camera. The existing
// x87 conversion is the dev inline FloatToInt (include/FloatToInt.h, fld/fistp).
void cWorldRainManager::InitialiseObject()
{
    int   detail = gpRenderer->m_detailLevel;
    float f = 1.0f;

    cObjectList *list = cObjectList::GetpObjList();
    cObject::InitialiseObject();

    count = list->GetNumWorldCameras();
    if (count > 4)
        count = 4;
    if (count == 0)
        return;

    int n = init.dropCount / count;
    init.dropCount = n;

    if (detail <= 6)
        f = 1.0f - (float)(6 - detail) * 0.15f;
    else if (detail >= 8)
        f = (float)(detail - 8) * 0.2f + 1.0f;

    init.dropCount = FloatToInt(f * (float)n);

    for (int i = 0; i < count; ++i) {
        children[i] = new cWorldRain(&init, (cCamera *)list->GetWorldCamera(i));
        children[i]->Initialise();
    }
}

// PC 0x0046d780. PAL __sinit_Rain.cpp registers the name cWorldRain.
inline cRegisterWorldRain::cRegisterWorldRain() : cClassRegistration("cWorldRain")
{
}

cRegisterWorldRain gRegisterWorldRain;    // 0x005719f0
cClassRegistration *pRegisterWorldRain = &gRegisterWorldRain;   // 0x00546fc4
