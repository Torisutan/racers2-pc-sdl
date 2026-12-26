// Weapon Icespikes.cpp — cWeaponIcespikes. PS2 twin Weapon Icespikes.cpp / cWeaponIcespikes. Backend base.

#include "WeaponIcespikes.h"
#include "SubFrame.h"
#include "PortableMaths.h"
#include "MathsConstants.h"
#include "MiniFigConstants.h"

int cWeaponIcespikes::m_PositionsSet;   // 0x005740a0
// The shard-shape table: the corner offsets of each shard triangle.
Vector cWeaponIcespikes::m_ShardPositions[16][4];   // 0x005741c0  (4 Vectors per shard, 3 used)

// The icicle's spawn descriptor (LR2.MAP): ten times the mass of the other weapons, a tenth of the inertia.
sInitLegoWeapon DefaultLWIcespikesInit = sInitGeneralMobile(   // 0x005740a8
    sInitCObject(10),
    sInitMobilePhysics(
        sInitAtomPhysics(Vector(0.0f, 0.0f, 0.0f), Quaternion(Vector(0.0f, 0.0f, 0.0f), 1.0f), 0.5f, 0.5f, 0),
        10.0f, MatDiag(0.1f, 0.1f, 0.1f)),
    sFileName("game data\\arctic\\objects\\models\\bergs_icicle.md2"));

// cWeaponIcespikes::GetTotalWeaponEffectTime()  (OG 0x00485d30; PS2 cWeaponIcespikes::GetTotalWeaponEffectTime)
// -- constant 1.0f on-screen time (PS2 returns 0x3f800000; PC loads the pooled 1.0f constant).
float cWeaponIcespikes::GetTotalWeaponEffectTime()
{
    return 1.0f;
}

// PC 0x00488b00, shared with Oilslick. Both PAL overrides activate the base weapon and select it.
void cWeaponIcespikes::ActivateWeapon(cLegoRacer *racer)
{
    cLegoWeapon::ActivateWeapon(racer);
    state = 3;
}

// PC 0x00486030, PAL 0x00363410. Deactivation puts the object to sleep in all three subsystems.
void cWeaponIcespikes::DeactivateWeapon()
{
    cLegoWeapon::DeactivateWeapon();
    m_State.SetSleepingUpdate(1);
    m_State.SetSleepingRender(1);
    m_State.SetFlag1(1);
}

#include "Random.h"   // cRandomWrapper::GetRandomWrapper 0x004b99b0


#include "FloatToInt.h"      // FloatToInt (the shard fade)

// The spike's timing and size (LR2.MAP names, in this order). VC6 keeps them as .rdata objects and loads them, so
// `1.0f / m_RiseTime` is divided at run time.
const float cWeaponIcespikes::m_RiseTime = 0.5f;          // 0x0053373c
const float cWeaponIcespikes::m_HoldTime = 5.0f;          // 0x00533740
const float cWeaponIcespikes::m_MeltTime = 2.0f;          // 0x00533744
const float cWeaponIcespikes::m_ShatterTime = 1.4f;       // 0x00533748
const float cWeaponIcespikes::m_MaxHeight = 5.0f;         // 0x0053374c
const float cWeaponIcespikes::m_FudgeVertical = 2.0f;     // 0x00533750
const float cWeaponIcespikes::m_ShardSizeRandom = 0.2f;   // 0x00533754
const float cWeaponIcespikes::m_ShardVelMax = 3.0f;       // 0x00533758
const float cWeaponIcespikes::m_ShardMaxRot = 0.08f;      // 0x0053375c
const float cWeaponIcespikes::m_ShardBaseRadius = 2.4f;   // 0x00533760

static inline float RandWobble(float k)
{
    cRandomWrapper *w = cRandomWrapper::GetRandomWrapper();
    if (w->m_randomEnabled == 0)
        return 0.0f;
    return 2.0f * w->a0.GetScaledRand(k) - k;
}

// cWeaponIcespikes::UpdateObject(float)  (OG 0x00486080, 0x430; PS2 UpdateObject__16cWeaponIcespikesFf
// 0x003634f0) -- the dropped spike's life, once the weapon is in use (state 4+). f188 is the phase:
//   2  grow:   the height rises to m_MaxHeight over m_RiseTime while the base wobbles in x/z;
//   3  stand:  wait m_HoldTime;
//   4  shrink: the height falls back over m_MeltTime, then the weapon is deactivated;
//   5  shattered (ShatterSpike): the stump sinks twice as fast, the shards fade out over the second half
//      of m_MeltTime and each one drifts by its velocity (gravity on .y), spinning about x round
//      its centre; deactivated after m_ShatterTime.
// Any other phase restarts the grow. The weapon's own m_vel serves as the per-shard step (both builds).
int cWeaponIcespikes::UpdateObject(float dt)
{
    int active = cLegoWeapon::UpdateObject(dt);
    if (state < 4)
        return active;
    m_spikePos = m_basePos;
    m_spikePos.y += m_height;
    switch (f188) {
    case 2:
        timer += dt;
        m_height = m_MaxHeight * (1.0f / m_RiseTime * timer);
        if (timer > m_RiseTime) {
            timer = 0.0f;
            f188 = 3;
            m_height = m_MaxHeight;
        }
        m_basePos.x += RandWobble(0.05f);
        m_basePos.z += RandWobble(0.05f);
        break;
    case 3:
        timer += dt;
        if (timer > m_HoldTime) {
            timer = 0.0f;
            f188 = 4;
        }
        break;
    case 4:
        timer += dt;
        m_height = m_MaxHeight * (1.0f - 1.0f / m_MeltTime * timer);
        if (timer > m_MeltTime)
            DeactivateWeapon();
        break;
    case 5: {
        timer += dt;
        m_height = m_MaxHeight * (1.0f - 2.0f / m_MeltTime * timer);
        if (m_height < 0.0f)
            m_height = 0.0f;
        if (timer > m_ShatterTime)
            DeactivateWeapon();
        float fade = 2.0f - 2.0f / m_MeltTime * timer;
        if (fade > 1.0f)
            fade = 1.0f;
        unsigned char c = (unsigned char)FloatToInt(fade * 255.0f);
        cBGRA col;
        col.a = c;
        col.b = c;
        col.g = c;
        col.r = c;
        m_colour = col;

        for (int n = 0; n < 0x10; n++) {
            sIceShard *shard = &m_shards[n];
            m_vel = shard->m_velocity;
            m_vel *= dt;
            Vector centre = shard->m_centre;
            float cosA = shard->m_spinCos;
            float sinA = shard->m_spinSin;
            for (int i = 0; i < 3; i++) {
                Vector p = shard->m_triangle.v[i].pos;
                p -= shard->m_centre;
                float y = p.y;
                p.y = p.y * cosA - p.z * sinA;
                p.z = p.z * cosA + y * sinA;
                p += centre;
                p += m_vel;
                shard->m_triangle.v[i].pos = p;
            }
            shard->m_centre += m_vel;
            shard->m_velocity.y += cMobilePhysics::AccelDueToGravity * dt;
            cBGRA colour = m_colour;
            shard->m_triangle.v[0].colour = colour;
            shard->m_triangle.v[1].colour = colour;
            shard->m_triangle.v[2].colour = colour;
        }
        break;
    }
    default:
        timer = 0.0f;
        f188 = 2;
        break;
    }
    SetPosition(m_spikePos);
    return 1;
}

#include "LegoRacer.h"       // cLegoRacer::m_i60
#include "Renderer.h"        // gpRenderer + cRenderer::device @+0x7c

// cWeaponIcespikes::Render()  (OG 0x004864c0, 0x4a bytes; PS2 0x363a40, vtable slot 12) -- draw the ice
// spikes, but only while the weapon is in state 4 and more than one spike remains. Two spikes to four fall
// back to the plain cObject::Render; five or more draws the 16-element spike batch at +0x198, stride 0x84.
//
// SIZE INCLUDES THE TAIL JUMP: the `ret` is at 0x00486504 but the function does NOT end there -- the
// `jmp 0x004aa790` at 0x00486505 is the tail-call for the short-count arm, and `90` padding only starts at
// 0x0048650a. So 0x4a is right, and stopping at the `ret` would have truncated the body by five bytes.
// 0x004aa790 is cObject::Render (oracle-named, already commented as slot 12 in include/Object.h); the
// non-virtual callee view was added there this tick.
//
// DO NOT HOIST gpRenderer: the OG re-reads 0x00549dfc INSIDE the loop every iteration (`mov eax,[...]` is
// the first instruction of the loop body), so the global stays in the loop, unlike the cSea/cShootingStars
// members of this family which load the device once.
//
// FAMILY: mode 3 and the literal 0x64, the same immediates as the byte-matched cWeaponOilslick::Render --
// but Oilslick draws ONE batch at this+0x198 while this walks SIXTEEN of them. The family gives the call
// shape; the count, stride and guards came off the listing and are confirmed by the PS2 twin.
//
// port: between two steps the shards are drawn from copies, as the renderer reads them only after Render and they are the state
// of the game themselves. There are eight of these weapons (cWeaponsManager); one without a place here is drawn as in retail.
struct sDrawnShards {
    const cWeaponIcespikes *weapon;
    sRenderTriangle         shards[16];
};
static sDrawnShards sAllDrawnShards[8];

static sRenderTriangle *GetDrawnShards(const cWeaponIcespikes *weapon)
{
    sDrawnShards *unused = 0;
    for (sDrawnShards &drawn : sAllDrawnShards) {
        if (drawn.weapon == weapon)
            return drawn.shards;
        if (drawn.weapon == 0)
            unused = &drawn;
    }
    if (unused == 0)
        return 0;
    unused->weapon = weapon;
    return unused->shards;
}

// Take back a part of what UpdateObject has done to the shard with the last step: turned it round its centre, moved both by the
// velocity, then added gravity to that.
static void MoveShardToSubFrame(const sIceShard &shard, sRenderTriangle &drawn)
{
    const float dt = cAtomPhysics::PhysicsDeltaTime;
    Vector step = shard.m_velocity;
    step.y -= cMobilePhysics::AccelDueToGravity * dt;
    step *= dt;
    drawn = shard.m_triangle;
    for (int i = 0; i < 3; i++) {
        Vector offset = shard.m_triangle.v[i].pos;
        offset -= shard.m_centre;
        const float y = offset.y;
        offset.y = y * shard.m_spinCos + offset.z * shard.m_spinSin;
        offset.z = offset.z * shard.m_spinCos - y * shard.m_spinSin;
        offset += shard.m_centre;
        offset -= step;
        drawn.v[i].pos.LinearInterpolation(offset, shard.m_triangle.v[i].pos, gSubFrame);
    }
}

void cWeaponIcespikes::Render()
{
    if (state == 4 && f188 > 1) {
        if (f188 >= 5) {
            sRenderTriangle *drawn = timer > 0.0f && gSubFrame != 0.0f ? GetDrawnShards(this) : 0;        // port
            for (int i = 0; i < 0x10; i++)
            {
                if (drawn != 0) {
                    MoveShardToSubFrame(m_shards[i], drawn[i]);
                    gpRenderer->AddSorted(RENDER_TYPE_3, 0, &drawn[i], 0x64);
                } else {
                    gpRenderer->AddSorted(RENDER_TYPE_3, 0, &m_shards[i], 0x64);
                }
            }
        } else {
            cObject::Render();
        }
    }
}

// cWeaponIcespikes::ShutDownObject()  (OG 0x00485f90, vtable slot 7) -- base teardown, then unload the texture.
void cWeaponIcespikes::ShutDownObject()
{
    cLegoWeapon::ShutDownObject();
    for (sDrawnShards &drawn : sAllDrawnShards) {        // port
        if (drawn.weapon == this)
            drawn.weapon = 0;
    }
    gpRenderer->UnloadTexture(m_texture, 1);
}

#include "CollisionSystem.h"   // cCollisionInfo / cAtomPhysics::m_owner
#include "String24.h"
#include "LegoObjectMessages.h"   // LRMSG_* message-name globals

// cWeaponIcespikes::PreventCollisionImpulse(cCollisionInfo*)  (OG 0x00486a20, 0x50 bytes, ends 0x00486a70
// with NO padding; PS2 PreventCollisionImpulse__16cWeaponIcespikesFP14cCollisionInfo) -- of the two parties
// in the collision record, pick the one that is NOT this weapon; if its gate object @+0x54 refuses (slot 0
// returns 0) leave the impulse alone and return 1; otherwise notify that party and shatter the spike.
//
// THE SHAPE IS src/car/LegoCar.cpp's BYTE-MATCHED cLegoCar::PreventCollisionImpulse, extended by one guard.
// info+0x28 and info+0x2c are the two colliding parties, each a pointer whose +0x04 is the object; the code
// takes the first, and if that IS us it takes the second instead.
//
// THE `-0x58` IS EXPLAINED (U-1, 30.11.2026): an override of cMobilePhysics slot 13 receives `this` = the
// +0x58 subobject, so every use of `this` as the weapon object (compare, message parameter, ShatterSpike's
// receiver) is the -0x58 conversion. The "gate object" at other+0x54 is cObject::m_physics, and its slot 0
// is cAtomPhysics::IsMobile(int) const.
//
// `ret 4` = one stack arg. BOTH exits set eax explicitly (`mov eax,1` / `xor eax,eax`).
int cWeaponIcespikes::PreventCollisionImpulse(cCollisionInfo *info)
{
    cObject *other = info->bodyA->m_owner;
    if (this == other)
        other = info->bodyB->m_owner;

    if (other->m_physics->IsMobile(0) == 0)
        return 1;

    other->ProcessMessage(LRMSG_HitIceSpike, this);
    ShatterSpike();
    return 0;
}

// cWeaponIcespikes::PreparePhysics()  (vtable slot 9, folded at 0x00473140)
int cWeaponIcespikes::PreparePhysics()
{
    return 0;
}

// cWeaponIcespikes::UpdatePhysics()  (OG 0x00486a70, 0x6 bytes; PS2 UpdatePhysics__16cWeaponIcespikesFv) -- always answers 1.
int cWeaponIcespikes::UpdatePhysics()
{
    return 1;
}

// ShatterSpike's two +/-k draws over the class's m_Shard* constants (LR2.MAP); the two helpers are [inferred].
static inline float Jitter(const float &k)
{
    cRandomWrapper *w = cRandomWrapper::GetRandomWrapper();
    float range = k;
    if (w->m_randomEnabled == 0)
        return 0.0f;
    return 2.0f * (w->a0.rand() * range) - range;
}
static inline float Spread(const float &k, float scale)
{
    cRandomWrapper *w = cRandomWrapper::GetRandomWrapper();
    float range = k * scale;
    return w->m_randomEnabled == 0 ? 0.0f : (2.0f * w->a0.GetScaledRand(range)) - range;
}
// cWeaponIcespikes::ShatterSpike()  (OG 0x00486700, 0x314; PS2 ShatterSpike__16cWeaponIcespikesFv 0x363ce0)
// -- body-confirmed. Break the spike into its 16 shards and scatter them.
//
// Sets the state to 5, clears the timer, puts the weapon's collision object to sleep, then walks the 16
// shard records (base +0x198, stride 0x84) against the static shape table (+0xc floats per shard). Each
// record gets: its centre (shape corner 0 + the spike's world position @+0x9e8), then three jittered
// corners (each shape corner + a +/-0.2 random offset, then the world position), then a random angular
// velocity (+/-3, +/-6, +/-3) and a random spin angle of +/-0.08 stored as its sine and cosine.
void cWeaponIcespikes::ShatterSpike()
{
    f188 = 5;
    timer = 0;
    SleepWeaponCollision();

    sIceShard *shard = m_shards;
    Vector *shape = m_ShardPositions[0];
    for (int n = 0; n < 16; n++, shard++, shape += 4) {
        shard->m_centre = shape[0];
        shard->m_centre += m_spikePos;
        for (int i = 0; i < 3; i++) {
            Vector c;
            switch (i) {
            case 1:
                c = shape[1];
                break;
            case 2:
                c = shape[2];
                break;
            default:
                c = shape[0];
                break;
            }
            c.x += Jitter(m_ShardSizeRandom);
            c.y += Jitter(m_ShardSizeRandom);
            c.z += Jitter(m_ShardSizeRandom);
            c += m_spikePos;
            shard->m_triangle.v[i].pos = c;
        }
        shard->m_velocity.x = Spread(m_ShardVelMax, 1.0f);
        shard->m_velocity.y = Spread(m_ShardVelMax, 2.0f);
        shard->m_velocity.z = Spread(m_ShardVelMax, 1.0f);
        float a = Spread(m_ShardMaxRot, 1.0f);
        shard->m_spinSin = (float)Sin(a);
        shard->m_spinCos = (float)Cos(a);
    }
}

// cWeaponIcespikes::cWeaponIcespikes(sInitLegoWeapon*)  (OG 0x00485c90, 0x70) -- the shards build themselves.
cWeaponIcespikes::cWeaponIcespikes(sInitLegoWeapon *init)
    : cLegoWeapon(init)
{
    m_kind = 9;
    m_PositionsSet = 0;
}

// sRenderPrimitive::sRenderPrimitive(int)  (OG 0x00485d00, 0x11; it follows the weapon's ctor, its only caller)
sRenderPrimitive::sRenderPrimitive(int kind)
{
    m_kind = kind;
    m_flags = 0;
}

// cWeaponIcespikes::UseWeapon()  (OG 0x00485fb0, 0x71; PS2 0x003632f0) -- drop the spike and wake the object;
// nothing to drop it on ends the weapon.
void cWeaponIcespikes::UseWeapon()
{
    state = 4;
    if (DropASpike() == 0) {
        DeactivateWeapon();
        return;
    }
    f188 = 1;
    m_State.SetSleepingUpdate(0);
    m_State.SetSleepingRender(0);
    m_State.SetFlag1(0);
    m_physGroup = m_target->m_i60;
    WakeWeaponCollision();
}

#include "LegoBergRacer.h"   // cLegoBergRacer::GetLastGroundContact / GetSurfaceNormal

// cWeaponIcespikes::DropASpike()  (OG 0x00486510, 0x1c2 bytes; PS2 0x00363ae0) -- plant the spike under the berg
// where it last touched the ground, sunk by its own height, and stand it along the ground's normal. Only the
// berg can, and only within eight metres of the ground.
int cWeaponIcespikes::DropASpike()
{
    cLegoBergRacer *berg = (cLegoBergRacer *)m_target;
    if (berg->m_i64 != 4)
        return 0;

    Vector bergPos = *berg->GetPosition();
    Vector contact = berg->GetLastGroundContact();
    Vector normal = berg->GetSurfaceNormal();
    Vector away = bergPos;
    away -= contact;
    if (away.GetLengthSquared() > 64.0f)
        return 0;

    m_basePos = contact;
    m_basePos.y -= m_MaxHeight + m_FudgeVertical;
    m_height = 0.0f;
    SetPosition(m_basePos);

    static Vector eye(0.0f, 0.0f, 0.0f);    // 0x005744d0
    static Vector look(0.0f, 0.0f, 1.0f);   // 0x005744c0
    Quaternion stand;
    stand.CreateLineOfSightOri(look, eye, normal, 0);
    SetOrientation(stand);
    return 1;
}

#include <math.h>   // sin / cos, expanded in place

// cWeaponIcespikes::InitialiseObject()  (OG 0x00485d40, 0x24f; PS2 0x00362f40, slot 4) -- white, textured shards; the first
// spike also works out the shape table: sixteen slices of a cone, each with its middle in the fourth entry. The object
// sleeps until the weapon is used.
void cWeaponIcespikes::InitialiseObject()
{
    if (!m_State.flag23) {
        m_texture = gpRenderer->LoadTexture("game data\\arctic\\textures\\icecrystal.tga", 0, -1, 1, 1);
        unsigned char c = (unsigned char)FloatToInt(255.0f);
        cBGRA white;
        white.a = c;
        white.b = c;
        white.g = c;
        white.r = c;
        cTextureUV uv0(0.0f, 1.0f);
        cTextureUV uv1(1.0f, 1.0f);
        cTextureUV uv2(1.0f, 0.0f);
        for (int i = 0; i < 16; i++) {
            sRenderTriangle &triangle = m_shards[i].m_triangle;
            triangle.v[0].uv = uv0;
            triangle.v[1].uv = uv1;
            triangle.v[2].uv = uv2;
            triangle.m_mode = 2;
            triangle.v[0].colour = white;
            triangle.v[1].colour = white;
            triangle.v[2].colour = white;
            triangle.m_material = m_texture;
        }
        if (m_PositionsSet == 0) {
            m_PositionsSet = 1;
            Vector top(0.0f, m_MaxHeight, 0.0f);
            Vector left(0.0f, 0.0f, 0.0f);
            Vector right(0.0f, 0.0f, 0.0f);
            Vector middle(0.0f, m_MaxHeight * 0.5f, 0.0f);
            float step = (PI + PI) / 16.0f;
            float angle = 0.0f;
            Vector *shape = m_ShardPositions[0];
            for (int j = 0; j < 16; j++, shape += 4) {
                left.x = (float)Cos(angle) * m_ShardBaseRadius;
                right.x = (float)Cos(angle + step) * m_ShardBaseRadius;
                left.z = (float)Sin(angle) * m_ShardBaseRadius;
                right.z = (float)Sin(angle + step) * m_ShardBaseRadius;
                middle.x = (float)Cos(angle + step * 0.5f) * (m_ShardBaseRadius * 0.5f);
                middle.z = (float)Sin(angle + step * 0.5f) * (m_ShardBaseRadius * 0.5f);
                shape[0] = top;
                shape[1] = left;
                shape[2] = right;
                shape[3] = middle;
                angle += step;
            }
        }
    }
    cLegoWeapon::InitialiseObject();
    m_State.SetSleepingRender(1);
    m_State.SetSleepingUpdate(1);
    m_State.SetFlag1(1);
}
