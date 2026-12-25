// Camera Shaker.cpp (LR2.MAP).

#include "CameraShaker.h"
#include "MathsConstants.h"
#include "MiniFigConstants.h"
#include <math.h>
#include "Random.h"
#include "RaceData.h"           // gpRaceData
#include "Camera.h"             // cCamera::m_eyeOffset
#include "ControlInterface.h"   // cControlInterface::GetController
#include "ControlGeneric.h"     // cController::GetRealDevice
#include "InputDevice.h"
#include "LegoRacer.h"

// PAL 0x002eb260 and 0x002eb270. Both owner calls reach the shared return at PC 0x00479030.
void cEffectCameraShaker::Initialise()
{
}

void cEffectCameraShaker::Shutdown()
{
}

// 0x0046ff90, PAL 0x002eb890
void cEffectCameraShaker::StartGlobalShake(float duration, float strength, cLegoRacer *racer)
{
    sCameraShake *shake = GetNextShake();
    if (shake) {
        shake->kind = 1;
        shake->duration = duration;
        shake->timeRemaining = duration;
        shake->strength = strength;
        shake->currentStrength = strength;
        shake->offset = Vector(0.0f, 0.0f, 0.0f);
        shake->racer = racer;
    }
}

// 0x00470000, PAL 0x002eb900
void cEffectCameraShaker::MakeAShake(int kind, Vector &at, float duration, float radius,
                                     float strength, cLegoRacer *racer)
{
    sCameraShake *shake = GetNextShake();
    if (shake) {
        shake->kind = kind;
        shake->origin = at;
        shake->duration = duration;
        shake->timeRemaining = duration;
        shake->radius = radius;
        shake->strength = strength;
        shake->currentStrength = strength;
        shake->offset = Vector(0.0f, 0.0f, 0.0f);
        shake->racer = racer;
    }
}

// 0x00470090, PAL 0x002eb9b0
sCameraShake *cEffectCameraShaker::GetNextShake()
{
    if (m_numShakes == 32)
        return 0;
    return &m_shakes[m_numShakes++];
}

// 0x004700b0, PAL 0x002eb9f0
void cEffectCameraShaker::StopAShake(int index)
{
    --m_numShakes;
    m_shakes[index] = m_shakes[m_numShakes];
}

// [inferred] A random value within +-range. The OG calls cRandqfloat::rand 0x0043bcb0 for the first of the three draws and
// expands it for the other two, where VC6's inline budget still allows it.
static inline float RandomSpreadCalled(cRandomWrapper *random, float range) { return random->a1.rand() * range * 2.0f - range; }
static inline float RandomSpread(cRandomWrapper *random, float range) { return random->GetNonCriticalRandFloat() * range * 2.0f - range; }

// [inferred] Pass a shake on to the player's hands: weak ones are left out, the rest rumble at 30 to 100 percent.
static inline void ApplyShake(cLegoRacerFeedback &feedback, const Vector &shake, float duration)
{
    if (feedback.m_device != 0) {
        float strength = shake.GetLength();
        if (strength >= 0.05f) {
            strength = (strength - 0.05f) / 0.95f;
            if (strength < 0.3f)
                strength = 0.3f;
            else if (strength > 1.0f)
                strength = 1.0f;
            float slowdown = strength * 40.0f;
            float period = 80.0f - slowdown;
            feedback.m_device->ApplyRumble(period, strength, duration);
        }
    }
}

// 0x0046fb50, 0x43b; PS2 0x002eb280. End the shakes whose time is up, move the others on at random, and give every racer's
// camera the sum of those it can feel: kinds 3 and 4 only reach as far as their radius, kinds 2 and 4 do not fade.
void cEffectCameraShaker::Update(float dt)
{
    int i;
    sCameraShake *shake = m_shakes;
    for (i = 0; i < m_numShakes; i++, shake++) {
        shake->timeRemaining -= dt;
        if (shake->timeRemaining < 0.0f) {
            StopAShake(i);
            shake--;
            i--;
        }
    }

    sCameraShake *active = m_shakes;
    for (int j = 0; j < m_numShakes; j++, active++) {
        switch (active->kind) {
        case 1:
        case 3:
        default:
            active->currentStrength = active->timeRemaining / active->duration * active->strength;
            break;
        case 2:
        case 4:
            active->currentStrength = active->strength;
            break;
        }
        float range = active->currentStrength * 0.01f;
        active->offset.x += RandomSpreadCalled(gRandom(), range);
        active->offset.y += RandomSpread(gRandom(), range);
        active->offset.z += RandomSpread(gRandom(), range);
        active->offset *= 0.8f;
    }

    for (int k = 0; k < gpRaceData->m_numRacers; k++) {
        cLegoRacer *racer = gpRaceData->m_racers[k];
        if (racer == 0)
            continue;
        cCamera *camera = racer->m_camera;
        if (camera == 0)
            continue;
        Vector total(0.0f, 0.0f, 0.0f);
        sCameraShake *felt = m_shakes;
        for (int n = 0; n < m_numShakes; n++, felt++) {
            Vector offset;
            int affected = 0;
            switch (felt->kind) {
            case 1:
            case 2:
            default:
                offset = felt->offset;
                offset *= felt->currentStrength;
                total += offset;
                affected = 1;
                break;
            case 3:
            case 4: {
                Vector gap = felt->origin;
                gap -= *camera->GetPosition();
                float distance = gap.GetLength();
                if (distance < felt->radius) {
                    float fade = (felt->radius - distance) / felt->radius;
                    offset = felt->offset;
                    offset *= felt->currentStrength;
                    offset *= fade;
                    total += offset;
                    affected = 1;
                }
                break;
            }
            }
            if (affected && racer->GetForceFeedbackDevice() && dt + felt->timeRemaining == felt->duration)
                ApplyShake(racer->m_feedback, offset, felt->duration);
        }
        camera->m_eyeOffset = total;
    }
}
