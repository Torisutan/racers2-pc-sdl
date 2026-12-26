// Weapon ThunderBall.cpp — cWeaponThunderBall. PS2 twin Weapon ThunderBall.cpp / cWeaponThunderBall. Backend base.

#include "WeaponThunderBall.h"
#include "SubFrame.h"
#include "PortableMaths.h"
#include "LegoRacer.h"   // cLegoRacer::m_mobile (+0x1e8)
#include "MathsConstants.h"
#include "Random.h"
#include "VertexBuffer.h"
#include <math.h>
#include "Camera.h"
#include "ControlGeneric.h"
#include "EffectsManager.h"
#include "Explosion.h"
#include "GameControl.h"
#include "InitSoundEffect.h"
#include "MemorySystem.h"
#include "PrimitiveBuffer.h"
#include "FileName.h"

const float cWeaponThunderBall::m_ThunderBuildTime = 4.5f;   // 0x00533e64
const float cWeaponThunderBall::m_ThunderFireTime = 0.0f;    // 0x00533e68

// The sphere: cells around and down, and what follows from them; the texture step of a cell; the angle of a cell around (a
// sixteenth of a full turn) and down (a sixteenth of a half turn).
const int cWeaponThunderBall::m_XComplexity = 16;                                             // 0x00533e6c
const int cWeaponThunderBall::m_YComplexity = 16;                                             // 0x00533e70
const int cWeaponThunderBall::m_NumIndices = m_XComplexity * m_YComplexity * 6;               // 0x00533e74
const int cWeaponThunderBall::m_NumTriangles = m_NumIndices / 3;                              // 0x00533e78
const int cWeaponThunderBall::m_NumVectors = (m_XComplexity + 1) * (m_YComplexity + 1);       // 0x00533e7c
const float cWeaponThunderBall::m_GV_UDelta = 1.0f / (m_XComplexity + 1);                     // 0x00533e80
const float cWeaponThunderBall::m_GV_VDelta = 1.0f / (m_YComplexity + 1);                     // 0x00533e84
float cWeaponThunderBall::m_GV_Delta = (PI + PI) * 0.0625f;                                   // 0x00576f20
float cWeaponThunderBall::m_GV_DeltaY = PI * 0.0625f;                                         // 0x00576a48

// cWeaponThunderBall::cWeaponThunderBall(sInitLegoWeapon*)  (OG 0x0048e4f0, 0x20 bytes) -- unlike the other
// weapons it leaves m_kind alone.
cWeaponThunderBall::cWeaponThunderBall(sInitLegoWeapon *init) : cLegoWeapon(init)
{
}

// cWeaponThunderBall::~cWeaponThunderBall()  (OG 0x0048e550, 0x12 bytes) — restore both vtables (primary
// 0x00533ed8 @+0, secondary 0x00533e88 @+0x58) then tail-call (jmp) the cGeneralMobile base dtor 0x004bcea0.
// The body is EMPTY on purpose: all 0x12 bytes are compiler-generated from the class shape, and MSVC
// derives ??_G (0x0048e530) and the adjustor{88} thunk (0x0048fd20) from this one definition.
// VC6 keeps it out-of-line so ??_G emits a real masked-reloc CALL.
cWeaponThunderBall::~cWeaponThunderBall()
{
}

// cWeaponThunderBall::InitialiseObject()  (OG 0x0048e570, 0x9e2; PS2 0x00300940, slot 4) -- the first time: the ball's
// render group (a sphere of 16 by 16 cells with a bubble texture and an environment map), its material and its three sounds.
void cWeaponThunderBall::InitialiseObject()
{
    if (!m_State.flag23) {
        cMaterialProps material;

        m_kind = 6;
        m_renderGroup = new cRenderGroup;
        m_centre = *GetPosition();
        m_orientation = Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f);
        m_rotation = Vector(0.0f, 0.0f, 0.0f);
        m_rotationStep = Vector(0.0f, 0.05f, 0.025f);
        m_texture2 = gpRenderer->LoadTexture("game data\\common\\weapons\\common\\textures\\bubble.tga", 0, -1, 1, 1);
        m_texture1 = gpRenderer->LoadTexture("game data\\common\\skybox\\default sky box.tga", 9, m_texture2, 1, 1);

        m_ambient = sColour(0.75f, 0.75f, 0.75f, 0.0f);
        m_diffuse = sColour(1.0f, 1.0f, 1.0f, 0.0f);
        material.props.m_colour0 = m_ambient;
        material.props.m_colour10 = m_diffuse;
        material.props.m_colour20 = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        material.props.m_lightColour = sColour(0.0f, 0.0f, 0.0f, 0.0f);
        material.props.m_unknown40 = 0.0f;
        material.props.m_blendMode = 2;
        m_material = gpRenderer->LoadMaterial(&material, 0);

        m_renderGroup->SetMaterial(m_material);
        m_renderGroup->SetNumPrimitives(m_NumTriangles);
        m_renderGroup->SetNumVertices(m_NumVectors);
        m_renderGroup->SetVertexBuffer((cVertexBuffer *)gpRenderer->CreateVertexBuffer(0xb, m_NumVectors, 1, 1));
        m_renderGroup->SetPrimitiveBuffer((cPrimitiveBuffer *)gpRenderer->CreatePrimitiveBuffer(PRIMITIVE_TYPE_0, m_NumIndices));
        m_renderGroup->m_textureBlends.Clear();
        m_renderGroup->m_textureBlends.AddBlend(0, m_texture2, 0, 3);
        m_renderGroup->m_textureBlends.AddBlend(9, m_texture1, 1, 0);
        m_renderGroup->SetFlag5(1);
        GenerateVertices(m_occlRadius, 0);

        cPrimitiveBuffer *buffer = m_renderGroup->GetPrimitiveBuffer();
        if (buffer->Open(0, m_NumIndices, 1) == 1) {
            unsigned short *indices = (unsigned short *)cMemorySystem::GetMemorySys()->GetMemory(m_NumIndices * sizeof(unsigned short), "Temp indices");
            int n = 0, y, x;
            for (y = 0; y < m_YComplexity; y++) {
                int top = y * (m_XComplexity + 1);              // first vertex of this row and of the next [inferred names]
                int bottom = (y + 1) * (m_XComplexity + 1);
                for (x = 0; x < m_XComplexity; x++) {
                    int right = x + 1;
                    indices[n++] = (unsigned short)(top + x);
                    indices[n++] = (unsigned short)(bottom + right);
                    indices[n++] = (unsigned short)(top + right);
                    indices[n++] = (unsigned short)(top + x);
                    indices[n++] = (unsigned short)(bottom + x);
                    indices[n++] = (unsigned short)(bottom + right);
                }
            }
            buffer->AddIndices(indices, m_NumIndices);
            cMemorySystem::GetMemorySys()->FreeMemory(indices);
            buffer->Close(1, 1);
        }
        gpRenderer->FinaliseRenderGroup(*m_renderGroup);

        cSoundInterface *sound = cSoundInterface::GetSoundSystem(1);
        String24 SFXName1("Fire");
        String24 SFXName2("Drop");
        String24 SFXName3("Charge");
        static sFileName SFXFile1("Game Data\\sounds\\weapons\\tbfire.vag");
        static sFileName SFXFile2("Game Data\\sounds\\weapons\\tbdrop.vag");
        static sFileName SFXFile3("Game Data\\sounds\\weapons\\loops\\tbcharge.vag");
        static sInitSoundEffect SFXFire(SFXName1, SFXFile1, m_objName, 1);
        static sInitSoundEffect SFXDrop(SFXName2, SFXFile2, m_objName, 1);
        static sInitSoundEffect SFXCrackle(SFXName3, SFXFile3, m_objName, 1);
        sound->SfxAddSound(&SFXFire, this, 0);
        sound->SfxAddSound(&SFXDrop, this, 0);
        sound->SfxAddSound(&SFXCrackle, this, 0);

        m_soundA = sound->SfxGetSound(this, &SFXName1);
        m_soundA->SetVol(1.0f, 1.0f);
        m_soundA->SetPitch(1.0f);
        m_soundA->SetFlags(0x1c0);
        m_soundA->StopSound();
        m_soundB = sound->SfxGetSound(this, &SFXName2);
        m_soundB->SetVol(1.0f, 1.0f);
        m_soundB->SetPitch(1.0f);
        m_soundB->SetFlags(0x1c0);
        m_soundB->StopSound();
        m_fireSink = sound->SfxGetSound(this, &SFXName3);
        m_fireSink->SetVol(1.0f, 1.0f);
        m_fireSink->SetPitch(1.0f);
        m_fireSink->SetFlags(0x5c0);
        m_fireSink->StopSound();
    }

    m_State.SetSleepingRender(1);
    m_State.SetSleepingUpdate(1);
    cLegoWeapon::InitialiseObject();
    m_State.SetFlags13_20(0);
}

// cWeaponThunderBall::ActivateWeapon(cLegoRacer*)  (OG 0x0048f060, 0x63 bytes, ends 0x0048f0c3 then
// THIRTEEN `90`; PS2 ActivateWeapon__18cWeaponThunderBallFP10cLegoRacer 0x003016c0) -- run the cLegoWeapon
// base activation, then seed the beam state: the 2.0f @+0x1a0, the two beam colours @+0x210/+0x214, and two
// zeroed counters @+0x1b0/+0x1b8.
//
// THE TWO COLOURS ARE BY-VALUE TEMPORARIES BUILT BYTE-BY-BYTE IN ONE REUSED STACK SLOT, then read back as
// dwords: `mov cl,0xff` / `mov al,0x80` and four `mov byte ptr [esp+N]` for the first, a partial rewrite
// (`mov cl,0x10`) for the second. BOTH are built before EITHER is stored -- that is MSVC scheduling, not
// source order. The second temporary re-writes [esp+8] with 0xff even though the slot already holds it,
// because it is a fresh object, not an edit of the first.
//
// The base call leaves ecx alone: `push esi` / `mov esi,ecx` / `push eax` / `call` -- the entry `this`
// flows into cLegoWeapon::ActivateWeapon (0x004814b0) unchanged, the same shape 32c read on cWeaponStealth.
// The spreading shell: how much its radius grows with the first step, and what is left of that with each further one [inferred names].
static const float SHELL_FIRST_GROWTH = 1.2f;
static const float SHELL_SLOWDOWN = 0.98f;

// cWeaponThunderBall::DeactivateWeapon()  (OG 0x0048f190, 0x34 bytes, ends 0x0048f1c3 then twelve `90`;
// next function cWeaponThunderBall::UpdateObject at the 16-byte-aligned 0x0048f1d0) -- raise the bit-3
// hide/sleep flag on the flags word @+8, run the cLegoWeapon base deactivate, then clear the counter @+0x1b0.
//
// THE FLAG BLOCK IS THE ESTABLISHED "DEAD `or eax,0x2000000`" IDIOM, not a floor: the never-taken re-test
// `if ((f & 8) == 0)` must be written LITERALLY or VC6 emits nothing for it (see the note on
// cLegoBrickObject::Deactivate in src/brick/BrickBuilder.cpp). The flags word is CACHED in a local across
// the block -- the OG loads `[esi+8]` once into EAX and stores it back twice.
//
// The base call leaves ecx alone (`mov ecx,esi` / `call 0x00481500`), the same shape ActivateWeapon uses.
void cWeaponThunderBall::DeactivateWeapon()
{
    m_State.SetSleepingRender(1);
    cLegoWeapon::DeactivateWeapon();   // cLegoWeapon::DeactivateWeapon 0x00481500
    m_stage = 0;
}

void cWeaponThunderBall::ActivateWeapon(cLegoRacer *racer)
{
    cLegoWeapon::ActivateWeapon(racer);   // cLegoWeapon::ActivateWeapon 0x004814b0
    m_radius = 2.0f;
    m_colourA = cBGRA(0xff, 0x80, 0x80, 0x80);
    m_colourB = cBGRA(0xff, 0x10, 0x10, 0x80);
    m_i1b8 = 0;
    m_stage = 0;
}

// cWeaponThunderBall::GetTotalWeaponEffectTime()  (OG 0x0048e520; PS2 cWeaponThunderBall::GetTotalWeaponEffectTime)
// -- build-up time + fire time. Names from SLES; addresses are relocs (masked).
float cWeaponThunderBall::GetTotalWeaponEffectTime()
{
    return m_ThunderBuildTime + m_ThunderFireTime;
}

// cWeaponThunderBall::ShutDownObject()  (OG 0x0048efc0, 0xa0 bytes; slot 7; PS2 0x00301600) — run the
// cLegoWeapon base teardown, stop the weapon's three looping sounds (@+0x24c/+0x250/+0x254) via the sound
// system, free its material (@+0x1e4) and two textures (@+0x1ec/+0x1e8) through the renderer, then tear down
// and free the effect render group (@+0x1dc).
void cWeaponThunderBall::ShutDownObject()
{
    cLegoWeapon::ShutDownObject();
    cSoundInterface *ss = cSoundInterface::GetSoundSystem(1);
    ss->SfxRemoveSound(m_soundA);
    ss->SfxRemoveSound(m_soundB);
    ss->SfxRemoveSound(m_fireSink);
    gpRenderer->UnloadMaterial(m_material);
    gpRenderer->UnloadTexture(m_texture1, 1);
    gpRenderer->UnloadTexture(m_texture2, 1);
    cRenderGroup *rg = m_renderGroup;
    if (rg != 0) {
        rg->~cRenderGroup();
        operator delete(rg);
        m_renderGroup = 0;
    }
}

// cWeaponThunderBall::UseWeapon()  (OG 0x0048f0d0, 0xb9 bytes; PS2 cWeaponThunderBall::UseWeapon) — arm the
// thunderball: state@+0x184 = 5; if the collision-asleep bit (8) is set, clear it and re-arm bit 0x2000000;
// clear one per-racer scratch slot @+0x1bc for each active racer (count @ gpRaceData+0x18); reset the charge
// fields (+0x19c = 0, +0x1b0 = +0x1b4 = 2); notify the fire sink @+0x254 (slot 13); then snapshot the aim
// position from the owning racer's embedded aim source (this+0x190 -> +0x1e8 -> +0x58, slot 5) into +0x218
// and set the build timer +0x1a8 = 1.2f, +0x1ac = 0.
void cWeaponThunderBall::UseWeapon()
{
    state = 5;

    m_State.SetSleepingRender(0);

    for (int i = 0; i < gpRaceData->m_numRacers; i++)
        m_hit[i] = 0;

    m_timer = 0.0f;
    m_stage = 2;
    m_release = 2;
    m_fireSink->StartSound();

    // The owner racer's vehicle mobile; its cMobilePhysics base (+0x58) slot 5 = GetPosition.
    const Vector *aim = m_target->m_mobile->GetPosition();
    m_centre = *aim;
    m_growth = SHELL_FIRST_GROWTH;
    m_brightness = 0.0f;
}

#include "GameData.h"   // gpRaceData @0x0053e3c0 -- racer count at +0x18, racer array at +0x28


// cWeaponThunderBall::GenerateVertices(float, int)  (OG 0x0048f850, 0x39d; PS2 GenerateVertices__18cWeaponThunderBallFfi
// 0x00302210) -- fade the material with the brightness, then write the sphere: mode 0 builds it, with normals and texture
// coordinates; mode 1 moves the points in and out by up to a sixteenth of the radius, in a wave that jumps at random from
// row to row; mode 2 puts them all on the radius.
void cWeaponThunderBall::GenerateVertices(float radius, int mode)
{
    int stack;
    int slice;
    cVertexBuffer *vertices = m_renderGroup->fc;
    SetBrightness(m_brightness);
    if (vertices->Open(0, m_NumVectors, 1, 0) == 1) {
        vertices->SetVertex(0);
        if (mode == 0) {
            float v = 0.0f;
            for (stack = 0; stack <= m_YComplexity; stack++) {
                float ring = (float)Sin((float)stack * m_GV_DeltaY) * radius;
                float down = (float)stack;
                float u = 0.0f;
                for (slice = 0; slice <= m_XComplexity; slice++) {
                    float angle = (float)slice * m_GV_Delta;
                    Vector position;
                    position.x = (float)Sin(angle) * ring;
                    position.y = -(float)Cos(down * m_GV_DeltaY) * radius;
                    position.z = -((float)Cos(angle) * ring);
                    vertices->SetVector(position);
                    position.Normalise();
                    vertices->SetNormal(position);
                    vertices->SetTextureCoord(0, cTextureUV(u, v));
                    vertices->SetNextVertex();
                    u += m_GV_UDelta;
                }
                v += m_GV_VDelta;
            }
        } else {
            float depth = radius * 0.0625f;
            float depthStep = depth * 0.03125f;
            int wave = m_i1b8;
            for (stack = 0; stack <= m_YComplexity; stack++) {
                wave &= 15;
                int last = stack == 16 ? m_i1b8 : wave;
                int pole = stack == 0 || stack == 16;
                for (slice = 0; slice <= m_XComplexity; slice++) {
                    int step = slice == 16 || pole ? last : wave;
                    if (step >= 8)
                        step = 16 - step;
                    Vector position = *vertices->GetNormal();
                    float scale = mode == 2 ? radius : radius - depth + (float)step * depthStep;
                    position *= scale;
                    vertices->SetVector(position);
                    vertices->SetNextVertex();
                    wave = (wave + 1) & 15;
                }
                wave += (int)(cRandomWrapper::GetRandomWrapper()->GetNonCriticalRandInt() & 7);
            }
            m_i1b8++;
            if (m_i1b8 > 16)
                m_i1b8 = 0;
        }
        vertices->Close(1);
    }
}

void cWeaponThunderBall::SetBrightness(float brightness)
{
    m_materialData = gpRenderer->GetMaterial(m_material);
    sColour colour = m_ambient;
    colour *= brightness;
    m_materialData->props.m_colour0 = colour;
    colour = m_diffuse;
    colour *= brightness;
    m_materialData->props.m_colour10 = colour;
}

// port: after the blast the shell spreads by more than a unit with each step. UpdateObject has written it with the radius before
// m_growth was added, and m_growth has shrunk since. Not GenerateVertices, which also moves the wave and draws random numbers.
void cWeaponThunderBall::SpreadShellToSubFrame()
{
    const float lastGrowth = m_growth / SHELL_SLOWDOWN;
    if (lastGrowth > SHELL_FIRST_GROWTH * 0.99f)
        return;                     // the first step: the ball had about this size before
    const float radius = InSubFrame(m_radius - lastGrowth, lastGrowth / SHELL_SLOWDOWN);
    SetBrightness(1.0f - radius / 50.0f);
    cVertexBuffer *vertices = m_renderGroup->fc;
    if (vertices->Open(0, m_NumVectors, 1, 0) == 1) {
        vertices->SetVertex(0);
        for (int i = 0; i < m_NumVectors; i++) {
            Vector position = *vertices->GetNormal();
            position *= radius;
            vertices->SetVector(position);
            vertices->SetNextVertex();
        }
        vertices->Close(1);
    }
}

// cWeaponThunderBall::RadiusCollisionCheck(int, int)  (OG 0x0048f710, 0x134; PS2
// RadiusCollisionCheck__18cWeaponThunderBallFii 0x302050) -- body-confirmed.
// Sweep every racer (count gpRaceData+0x18, array gpRaceData+0x28) except the firing racer (+400).
// A racer inside the current blast radius (+0x1a0 of the distance from the ball centre at
// +0x218..+0x220) that has not already been hit this discharge (per-racer flag array at +0x1bc) is
// flagged and takes the shock, at DOUBLE damage during the early stages (stage < 3).
// Returns 1 if anyone was hit.
// Shape from PS2 0x302050: counted for-loop indexing m_racers[i] / m_hit[i], a single ret, the centre
// copied into a local Vector. The hoisted `amount` local is UNEVIDENCED (PS2 converts in each arm).
int cWeaponThunderBall::RadiusCollisionCheck(int stage, int damage)
{
    int ret = 0;
    int n = gpRaceData->m_numRacers;
    for (int i = 0; i < n; i++) {
        cLegoRacer *racer = gpRaceData->m_racers[i];
        if (racer != 0 && racer != m_target) {
            Vector gap = m_centre;
            gap -= *racer->m_mobile->GetPosition();
            float distance = gap.GetLengthSquared();
            if ((float)sqrt(distance) <= m_radius && m_hit[i] == 0) {
                float amount = (float)damage;
                m_hit[i] = 1;
                if (stage < 3)
                    racer->HitRacerWithWeapon(6, amount + amount, 0);
                else
                    racer->HitRacerWithWeapon(6, amount, 0);
                ret = 1;
            }
        }
    }
    return ret;
}


// `IsSphereInside` was TU-local here through 15u; PROMOTED to the spine in 15v once cSteamPoint::Render
// 0x004d0890 turned out to inline the identical loop. All the load-bearing source shapes and the
// measured-inert cursor bias are documented in the header.
#include "CullingPlanes.h"


// cWeaponThunderBall::Render()  (OG 0x0048fbf0, 0x8a; PS2 Render__18cWeaponThunderBallFv 0x302670) --
// cull the ball against the current camera's planes using its radius @+0x1a0 and position @+0x218; if it
// survives, key it into the renderer's draw list by depth, biased 10 nearer and clamped at zero.
void cWeaponThunderBall::Render()
{
    if (IsSphereInside(gCurrentCamera->m_cullingPlanes, &m_centre, m_radius)) {
        int z = gpRenderer->GetZOrder(&m_centre);
        z = z - 10;
        if (z < 0)
            z = 0;
        // gpRenderer is RE-READ here -- the OG loads 0x00549dfc a SECOND time (Rule 6).
        gpRenderer->AddSorted(RENDER_TYPE_5, 0, this, z);
    }
}

// cWeaponThunderBall::RenderDirectly(void*)  (OG 0x0048fc80, 0x9e; PS2 0x003026f0) -- draw the spinning ball:
// on the firing racer while it builds up, at the launch point afterwards.
void cWeaponThunderBall::RenderDirectly(void *)
{
    Matrix rotation;
    rotation.RotAnglesToMatrix(InSubFrame(m_rotation, m_rotationStep));     // port: between two steps

    Vector position;
    if (m_release != 1 && m_stage < 3)
        position = m_target->m_mobile->m_renderObject->m_position;
    else
        position = m_centre;

    if (m_stage == 4)
        SpreadShellToSubFrame();                // port
    gpRenderer->SetWorldMatrix(&rotation, &position);
    gpRenderer->ProcessAndRenderGeometry(*m_renderGroup);
}

// cWeaponThunderBall::UpdateObject(float)  (OG 0x0048f1d0, 0x53a bytes; PS2 0x00301890) -- stage 2: the ball grows over
// its racer while the button is held, and stays behind once it is let go. Stage 3: the blast. Stage 4: the shell
// spreads and fades, hitting whoever it passes, until it is fifty units wide.
int cWeaponThunderBall::UpdateObject(float dt)
{
    int updated = cLegoWeapon::UpdateObject(dt);
    int hit = 0;
    unsigned int buttons = m_target->GetControlData(0)->GetButtons();
    cInputDevice *device = m_target->GetForceFeedbackDevice();

    if (m_release == 2 && (buttons & 8) == 0) {
        if (m_timer >= 1.0f) {
            m_soundB->StartSound();
            m_release = 1;
        } else {
            m_release = 0;
        }
    }
    m_timer += dt;
    m_rotation += m_rotationStep;

    switch (m_stage) {
    case 3:
        gTheGameManager.GetEffectsManager()->explosion->InitiateBlastRing(m_centre, 1.0f, 15.0f, 2.65f, 0.0f, m_colourA,
                                                                   m_colourB, 0);
        if (device)
            device->ApplyJolt(1.0f);
        m_soundA->StartSound();
        m_fireSink->StopSound();
        if (m_release == 2)
            m_target->HitRacerWithWeapon(6, 255.0f, 0);
        state = 4;
        m_stage = 4;

        [[fallthrough]];
    case 4:
        GenerateVertices(m_radius, 2);
        m_radius += m_growth;
        m_growth *= SHELL_SLOWDOWN;
        if (m_radius > 50.0f)
            DeactivateWeapon();
        m_brightness = 1.0f - m_radius / 50.0f;
        RadiusCollisionCheck(m_stage, FloatToInt(255.0f * m_brightness));
        break;

    case 2:
        if (m_release != 1) {
            cGeneralMobile *vehicle = m_target->m_mobile;
            Vector vel = vehicle->GetVel();
            m_centre = *vehicle->GetPosition();
            SetPosition(m_centre);
            SetVel(vel);
            float power = m_timer / 2.0f / m_ThunderBuildTime;
            if (device)
                device->ApplyConstantForce(0, power < 0.2f ? 0.2f : power);
        } else {
            if (device)
                device->RemoveConstantForce();
            SetPosition(m_centre);
            SetVel(Vector(0.0f, 0.0f, 0.0f));
            int damage = FloatToInt(255.0f * m_brightness);
            hit = RadiusCollisionCheck(m_stage, damage);
        }

        if (m_timer < 2.0f) {
            m_fireSink->SetVol(0.5f + (0.25f * m_timer), 0.5f + (0.25f * m_timer));
        } else {
            m_fireSink->SetVol(1.0f, 1.0f);
        }
        if (m_timer < 4.0f) {
            m_fireSink->SetPitch(0.5f + (0.125f * m_timer));
            m_soundA->SetPitch(0.5f + (0.125f * m_timer));
        } else {
            m_fireSink->SetPitch(1.0f);
            m_soundA->SetPitch(1.0f);
        }
        GenerateVertices(m_radius, 1);
        if (m_brightness < 1.0f)
            m_brightness += 1.0f / (2.0f * (float)PhysicsFPS);
        if (m_brightness > 1.0f)
            m_brightness = 1.0f;
        m_radius += 0.005f;
        if (m_timer >= m_ThunderBuildTime || hit) {
            if (device)
                device->RemoveConstantForce();
            m_stage = 3;
            m_timer = m_ThunderBuildTime;
        }
        break;
    }
    return updated;
}
