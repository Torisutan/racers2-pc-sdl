// Wind.cpp — cEffectWind. PS2 twin Wind.cpp / cEffectWind. Backend base.

#include "Wind.h"
#include "MobilePhysics.h"   // cAtomPhysics::PhysicsDeltaTime
#include "MathsConstants.h"
#include "Random.h"

// cEffectWind::cEffectWind()  (OG 0x0047b230; PS2 __ct__11cEffectWind) -- zero the state fields and seed the two
// gust constants (5.0f scale, 0.5f bias). PS2 body identical (same offsets/constants).
cEffectWind::cEffectWind()
{
    m_wind.x = 0.0f;
    m_wind.y = 0.0f;
    m_wind.z = 0.0f;
    m_change.x = 0.0f;
    m_change.y = 0.0f;
    m_change.z = 0.0f;
    gustScale = 5.0f;
    gustBias = 0.5f;
    m_time = 0.0f;
}

// [inferred] name and inline form. A random value between -limit and limit; Camera Shaker has a helper with the same two
// arguments. Update proves the by-value limit: the doubled force is one shared value there, and retail copies it once more for
// the third draw (0x0047b2f4). The parentheses only round the doubled draw to float; retail's instruction order needs it [inferred].
// `value`: [inferred, known only from the bytes (owner OK 24.12.2026)].
static inline float RandomSpread(cRandomWrapper *random, float limit)
{
    float value = (2.0f * random->GetNonCriticalRandFloat(limit)) - limit;
    return value;
}

// cEffectWind::Update()  (OG 0x0047b260, 0x194; PS2 0x002cfd20) -- remember the last wind; draw a new change when the timer
// runs out (half as strong upwards), otherwise add a tenth of the change to the wind.
void cEffectWind::Update()
{
    m_lastWind = m_wind;
    m_time -= cAtomPhysics::PhysicsDeltaTime;
    if (m_time <= 0.0f) {
        float force = gustScale * 0.01f;
        force *= cAtomPhysics::PhysicsDeltaTime;
        float x = RandomSpread(cRandomWrapper::GetRandomWrapper(), force * 2.0f);
        float y = RandomSpread(cRandomWrapper::GetRandomWrapper(), force);
        float z = RandomSpread(cRandomWrapper::GetRandomWrapper(), force * 2.0f);
        m_change = Vector(x, y, z);
        cRandomWrapper *random = cRandomWrapper::GetRandomWrapper();
        m_time = random->GetNonCriticalRandFloat(gustBias) + 0.3f;
    } else {
        // The three steps: [inferred, known only from the bytes (owner OK 24.12.2026)]; other sets of three locals give the same bytes.
        float stepX = m_change.x * 0.1f;
        m_wind.x += stepX;
        float stepY = m_change.y * 0.1f;
        m_wind.y += stepY;
        float stepZ = m_change.z * 0.1f;
        m_wind.z += stepZ;
    }
}

// cEffectWind::GetGust(float)  (OG 0x0047b400; PS2 GetGust__11cEffectWindFf @0x2cff90) -- scale the amount to 0.003x,
// draw three values from the second random stream into a gust Vector, store it at +0x24 and return it (PS2
// returns this+0x24; the OG builds a named stack Vector, copies it in and returns lea [esi+0x24]).
// The amount is multiplied by the draw first, then doubled, as in PS2 (0x2d000c).
Vector &cEffectWind::GetGust(float amount)
{
    Vector g;
    amount *= 0.003f;
    g.x = RandomSpread(cRandomWrapper::GetRandomWrapper(), amount);
    g.y = RandomSpread(cRandomWrapper::GetRandomWrapper(), amount);
    g.z = RandomSpread(cRandomWrapper::GetRandomWrapper(), amount);
    gust = g;
    return gust;
}
