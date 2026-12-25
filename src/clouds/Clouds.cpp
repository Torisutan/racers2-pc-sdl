// Clouds.cpp — cClouds object-registry factory. PS2 twin Clouds.cpp. Backend base.

#include "Clouds.h"
#include "PortableMaths.h"
#include "MathsConstants.h"
#include "Renderer.h"
#include "Camera.h"       // gCurrentCamera
#include "Random.h"
#include <math.h>

extern void *operator new(unsigned int size);                  // engine op-new wrapper (OG 0x004a4190)
inline void *operator new(unsigned int, void *p) { return p; } // placement new
extern void  operator delete(void *p);                         // 0x004a41b0

// cClouds::cClouds(sInitClouds&)  (OG 0x0046a940, 0x134; PS2 0x2f5010) -- keep the descriptor and count the clouds.
// Below detail level 8 every level takes a tenth of them away.
cClouds::cClouds(sInitClouds &init) : cObject(9, &init, 0), m_clouds(0), tex1e0(-1), tex1e4(-1)
{
    float density = 1.0f;
    m_init = init;
    if (gpRenderer->field_4d4 < 8)
        density = 1.0f - (8 - gpRenderer->field_4d4) * 0.1f;

    m_numClouds = 0;
    for (int i = 0; i < 3; i++) {
        m_init.m_layerClouds[i] = FloatToInt(m_init.m_layerClouds[i] * density);
        m_numClouds += m_init.m_layerClouds[i];
    }
}

// [inferred] A draw between two limits. The PS2 evaluates both limits first and calls GetScaledRand(high - low). The two locals:
// [inferred, known only from the bytes (owner OK 24.12.2026)].
static inline float RandomBetween(cRandomWrapper *random, float low, float high)
{
    float drawn = random->a1.GetScaledRand(high - low);
    float value = low + drawn;
    return value;
}

// [inferred] 0 up to `scale` through cRandqfloat::rand, as in cSteamPoint::UpdateObject: retail stores the scale between
// GetRandomWrapper and rand at the first two draws below. The result goes through a local there too.
static inline float NonCriticalRand(cRandomWrapper *random, float scale)
{
    float value = scale * random->a1.rand();
    return value;
}

// cClouds::InitialiseObject()  (OG 0x0046aab0, 0x3aa; PS2 0x2f5470) -- load the two textures and scatter the clouds. All
// layers drift roughly the same way: one direction for the world, plus up to 0.35 * PI for each layer.
// change, position and texture are [inferred, known only from the bytes (owner OK 24.12.2026)].
// Retail calls cRandqfloat::rand 0x0043bcb0 for the two directions and expands it for every cloud, so rand is a header inline
// there (LR2.MAP: multidef) and the inline budget decides; Random.h only declares it.
void cClouds::InitialiseObject()
{
    float windAngle = NonCriticalRand(gRandom(), PI + PI);
    float maxWidth = m_init.m_maxWidth;
    float minWidth = m_init.m_maxWidth - m_init.m_maxWidth * 0.125f;
    float maxHeight = m_init.m_maxHeight;
    float minHeight = m_init.m_maxHeight - m_init.m_maxHeight * 0.125f;

    cObject::InitialiseObject();
    if (m_init.m_textures[0].name[0] != 0)
        tex1e0 = gpRenderer->LoadTexture(m_init.m_textures[0].name, 0, -1, 1, 1);
    if (m_init.m_textures[1].name[0] != 0)
        tex1e4 = gpRenderer->LoadTexture(m_init.m_textures[1].name, 0, -1, 1, 1);

    m_clouds = new cCloud[m_numClouds];
    cCloud *cloud = m_clouds;
    for (int i = 0; i < 3; i++) {
        float angle = windAngle + NonCriticalRand(gRandom(), PI * 0.35f);
        float sine = (float)Sin(angle);
        float cosine = (float)Cos(angle);
        for (int j = 0; j < m_init.m_layerClouds[i]; j++, cloud++) {
            float change = gRandom()->GetNonCriticalRandFloat(m_init.m_layerSpeed[i] * 0.25f) - 0.125f;
            float speed = m_init.m_layerSpeed[i] + change;
            Vector velocity(sine * speed, 0.0f, cosine * speed);
            cloud->m_width = RandomBetween(gRandom(), minWidth, maxWidth);
            cloud->m_height = RandomBetween(gRandom(), minHeight, maxHeight);
            Vector position(RandomBetween(gRandom(), -m_init.m_halfWidth, m_init.m_halfWidth), m_init.m_layerHeight[i],
                            RandomBetween(gRandom(), -m_init.m_halfWidth, m_init.m_halfWidth));
            cloud->m_pos = position;
            cloud->m_vel = velocity;
            cloud->m_layer = m_init.m_layerOpacity[i];
            cloud->m_quad.m_mode = m_init.m_additive ? 6 : 2;
            cloud->m_quad.SetColour(cBGRA(0xffffffff));
            int texture = j & 1 ? tex1e0 : tex1e4;
            cloud->m_quad.SetTexture(cTextureRect(texture, cTextureUV(0.0f, 0.0f), cTextureUV(1.0f, 1.0f)));
        }
    }
}

// OG 0x0046ae60; the quad member constructor inlined into PAL cCloud
// 0x002f5930. PC 0x0046aba2 passes cloud+0x24, not the cloud itself.
// Real cPolygonVertex/UV members produce the nested construction loop.
sCloudQuad::sCloudQuad() : m_kind(2), m_flags(0)
{
}

// cClouds::ShutDownObject()  (OG 0x0046aea0, 0x51; PS2 ShutDownObject__7cCloudsFv 0x2f5980, vtable slot 7) —
// free the cloud vertex buffer (+0x1d8), unload the two cloud textures (+0x1e4 then +0x1e0), then run the
// cObject base teardown.
void cClouds::ShutDownObject()
{
    if (m_clouds != 0)
        operator delete(m_clouds);
    m_clouds = 0;
    gpRenderer->UnloadTexture(tex1e4, 1);
    gpRenderer->UnloadTexture(tex1e0, 1);
    cObject::ShutDownObject();   // 0x004a2fe0 (real base teardown)
}

// cClouds::~cClouds()  (OG 0x0046aaa0, 0xb bytes; PS2 0x2f6010) — restore the vtable and tail-chain the cObject
// base destructor. Single inheritance, one vtable, so the whole body is `mov [ecx],&vt` + `jmp cObject::~cObject`.
// The OG bytes are `c7 01 ac 29 53 00 / e9 25 84 03 00`, and that rel32 decodes to 0x004a2ed0 = cObject::~cObject.
// VC6 keeps the body out-of-line so the ??_G thunk at 0x0046aa80 emits a real masked-reloc CALL.
// The body is EMPTY: the vtable restore and the tail-jump to cObject::~cObject are compiler-generated from
// the class shape, and MSVC derives the ??_G scalar deleting dtor (0x0046aa80) from this one definition.
cClouds::~cClouds()
{
}

// cRegisterClouds::MakeGameObj(int, void*)  (OG 0x46b2c0, 0x25 bytes) — allocate a cClouds (0x1e8) and construct it from
// the init data; null on allocation failure. Correlated to PS2 cRegisterClouds::MakeGameObj by unique object size 0x1e8.
void *cRegisterClouds::MakeGameObj(int version, void *initData)
{
    return new cClouds(*(sInitClouds *)initData);
}
// cClouds::UpdateObject(float)  (OG 0x0046af00, 0xc1 bytes; PS2 UpdateObject__7cCloudsFf 0x2f59f0, slot 6) --
// drift every cloud by its velocity, then wrap x and z (NOT y) back inside [-halfWidth, +halfWidth] by one
// full width. Records at +0x1d8, count at +0x1dc, stride 0x94; position at record+0xc..+0x14 and velocity at
// record+0x18..+0x20, which is why the OG pre-biases the walking pointer by 0xc and then indexes [0..5].
//
// SIZE 0xc1 RE-DERIVED AND CONFIRMED: `ret 4` at 0x0046afbe, fifteen `90` bytes, next function at the
// 16-byte-aligned 0x0046afd0.
//
// x87 BUT NOT A REJECT: every sequence is a clean fld / fadd|fsub|fcomp / fstp with no FXCH, no FLD STn and
// no value left on the stack across a branch. The only frame slot is the one float the OG makes with
// `push ecx`.
//
// The half-width at +0xb8 is RE-READ for all four comparisons (the OG reloads `[ecx+0xb8]` every time) and
// the loop bound at +0x1dc is RE-READ at the bottom -- neither is cached.
int cClouds::UpdateObject(float dt)
{
    float span = m_init.m_halfWidth + m_init.m_halfWidth;
    cCloud *c = m_clouds;

    for (int i = 0; i < m_numClouds; i++, c++) {
        c->m_pos += c->m_vel;

        if (c->m_pos.x < -m_init.m_halfWidth)
            c->m_pos.x += span;
        else if (c->m_pos.x > m_init.m_halfWidth)
            c->m_pos.x -= span;

        if (c->m_pos.z < -m_init.m_halfWidth)
            c->m_pos.z += span;
        else if (c->m_pos.z > m_init.m_halfWidth)
            c->m_pos.z -= span;
    }

    return 0;
}
// cRegisterClouds::cRegisterClouds()  (OG 0x0046b2a0, 0x1a bytes; `ret` at 0x0046b2b9, then SIX `90`
// before cRegisterClouds::MakeGameObj at 0x0046b2c0 -- the +0x20 spacing this vein always shows).
// ORACLE: LR2.MAP 8426/8429 place gRegisterClouds and pRegisterClouds in `Clouds.cpp`, this TU.
//
// The tenth instance of the 0x1a registration idiom. **NOTE THE ENCODING DIFFERS FROM THE cFlare/cSkyBox
// FAMILY WITHOUT THE SHAPE DIFFERING: because the registry global is NOT already in a register, the
// receiver load is `b9 <imm32>` (`mov ecx,0x00571640`, 5 bytes) and the vtable store is the absolute
// form `c7 05 <abs32> <imm32>` (10 bytes) rather than `c7 06 <imm32>`. 5 + 5 + 5 + 10 + 1 == 0x1a, the
// same total as every other initialiser in the vein.**
//
// The pushed literal is at 0x00546fbc and READS "cClouds".
// **The match cannot confirm the string: the push operand is a masked reloc.**
//
// Corroboration independent of the codegen: MakeGameObj at +0x20 opens `push 0x1e8`, the cClouds object
// size this header already recorded from the ALREADY-BYTE-MATCHED factory (0x0046b2c0, DONE).
#include "ClassRegistration.h"   // (via Clouds.h) cClassRegistration ctor 0x004bd200, declared-only


inline cRegisterClouds::cRegisterClouds()
    : cClassRegistration((char *)"cClouds")
{
}

cRegisterClouds gRegisterClouds;     // 0x00571640
cClassRegistration *pRegisterClouds = &gRegisterClouds;   // 0x00546fb8

// [inferred] The largest cloud size: retail loads both values for the compare and reads the larger one again.
static inline float Width(const sInitClouds &init) { return init.m_maxWidth; }
static inline float Height(const sInitClouds &init) { return init.m_maxHeight; }
// cClouds::Render()  (OG 0x0046afd0, 0x2bd; PS2 0x002f5ae0) -- queue every cloud near enough to the camera. Clouds fade out
// towards the edge of the area and just above the camera, and their corners bend down with the distance. PS2 adds the zero of
// gap.y to the squared length (0x002f5ae0) and hands the colour on by value.
// NEAR: retail has the camera vtable in the other of eax and edx in three of the six calls (0x0046b09e, 0x0046b0eb, 0x0046b206), and
// its pointer over the corners stands on z where ours stands on y (0x0046b1c2). `left`, `right`, `back`, `front` and `corner` are
// [inferred, known only from the bytes (owner OK 24.12.2026)]; the order of the corner statements is that of the PS2 twin.
void cClouds::Render()
{
    float radius = m_init.m_halfWidth - (Width(m_init) > Height(m_init) ? Width(m_init) : Height(m_init));
    float radiusSquared = radius * radius;
    float curve = -(1.0f / (radius * 15.0f));

    Quaternion rotation(Vector(0.0f, 0.0f, 0.0f), 1.0f);
    Vector position(0.0f, 0.0f, 0.0f);
    gpRenderer->SetWorldMatrix(&rotation, &position);

    cCloud *cloud;
    int i;
    for (i = 0, cloud = m_clouds; i < m_numClouds; i++, cloud++) {
        Vector gap;
        gap.x = cloud->m_pos.x - gCurrentCamera->GetPosition()->x;
        gap.y = 0.0f;
        gap.z = cloud->m_pos.z - gCurrentCamera->GetPosition()->z;
        float distanceSquared = gap.GetLengthSquared();
        if (distanceSquared < radiusSquared) {
            float opacity = (1.0f - distanceSquared * (1.0f / radiusSquared)) * 350.0f;
            float above = cloud->m_pos.y - gCurrentCamera->GetPosition()->y > 0.0f ? cloud->m_pos.y - gCurrentCamera->GetPosition()->y : 0.0f;
            if (above < 100.0f) {
                above *= 0.02f;
                above *= 175.0f;
                if (opacity > above)
                    opacity = above;
            }
            if (opacity > 255.0f)
                opacity = 255.0f;
            opacity *= cloud->m_layer;
            if (opacity > 0.0f) {
                unsigned int level = FloatToInt(opacity);
                cBGRA colour((((level << 8) | level) << 8) | level);
                cPolygonVertex *vertex = cloud->m_quad.m_vertices;
                cloud->m_quad.SetColour(colour);
                float left = cloud->m_pos.x - cloud->m_width;
                vertex[0].m_position.x = left;
                float right = cloud->m_pos.x + cloud->m_width;
                vertex[1].m_position.x = right;
                vertex[2].m_position.x = left;
                vertex[3].m_position.x = right;
                float back = cloud->m_pos.z - cloud->m_height;
                vertex[0].m_position.z = back;
                vertex[1].m_position.z = back;
                float front = cloud->m_pos.z + cloud->m_height;
                vertex[2].m_position.z = front;
                vertex[3].m_position.z = front;
                for (int j = 0; j < 4; j++) {
                    Vector &corner = vertex[j].m_position;
                    float x = corner.x - gCurrentCamera->GetPosition()->x;
                    float z = corner.z - gCurrentCamera->GetPosition()->z;
                    corner.y = cloud->m_pos.y + x * x * curve + z * z * curve;
                }
                int z = gpRenderer->GetZOrder(&cloud->m_pos);
                gpRenderer->AddSorted(3, 0, &cloud->m_quad, z);
            }
        }
    }
}
