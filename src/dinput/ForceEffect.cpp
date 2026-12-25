// ForceEffect.cpp -- PC DirectInput 8 force-feedback effect wrapper (LR2, PC).
// Cluster 0x004ed520-0x004ed7c0: a cForceEffect owning an IDirectInputEffect (@+0x04). Each setter
// builds a DIEFFECT parameter block (a per-parameter Build_* helper) and pushes it to the effect via
// IDirectInputEffect::SetParameters (vtable[0x18]) with effect-specific DIEP_* flags; Stop() calls
// IDirectInputEffect::Stop (vtable[0x20]). No PS2 twin (PS2 rumble = pad API) -> local ordinal names
// ApplyA..ApplyG + TODO. **This .obj keeps frame pointers -> compile with /Oy- (base flags + /Oy-).**
// Uses the DX8 SDK dinput.h.

#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>

#include "ForceEffect.h"
#include "DirectInput.h"        // CheckHR
#include "DInputFormat.h"       // the DIEFFECT builders

HRESULT g_lastHR;   // 0x006e4634


#define FE_SETP "IDirectInputEffect_SetParameters"

// cForceEffect::cForceEffect()  (OG 0x004ec670, 0x10 bytes) -- the default ctor: zero the first four
// dwords and return `this`.
//   mov eax,ecx / xor ecx,ecx / mov [eax+0xc],ecx / mov [eax+4],ecx / mov [eax+8],ecx / mov [eax],ecx / ret
// The class is known from cGameController (DInputController.cpp), whose array of these also gets the
// ForceEffect.cpp methods.
// STORE ORDER IS +0xc, +4, +8, +0 -- NOT declaration order, so this must be a BODY of assignments; a
// member-init list would emit declaration order and mismatch.
cForceEffect::cForceEffect()
{
    m_numAxes = 0;
    m_effect = 0;
    m_dirty = 0;
    m_device = 0;
}

// cForceEffect::cForceEffect(device, kind, type)  (OG FUN_004ec680, 0x004ec680, 378B; [inferred])
// Build the parameter block for `kind` and let the device make the effect.
cForceEffect::cForceEffect(IDirectInputDevice8A *device, int kind, unsigned type)
{
    if (type > 2)
        type = 2;
    m_numAxes = type;
    m_fieldE0 = 0;
    m_effect = 0;
    m_dirty = 0;
    m_device = device;
    if (m_device == 0)
        return;
    DIEFFECT *desc;
    switch (kind) {
    case 0:
        desc = BuildAxisFormat(type, 0, 0);
        g_lastHR = device->CreateEffect(GUID_ConstantForce, desc, &m_effect, 0);
        return;
    case 1:
        desc = BuildButtonFormat(type, 0);
        g_lastHR = device->CreateEffect(GUID_Friction, desc, &m_effect, 0);
        return;
    case 2:
        desc = BuildPovFormat(type, 0);
        g_lastHR = device->CreateEffect(GUID_Spring, desc, &m_effect, 0);
        return;
    case 3:
        desc = BuildScaledFormat(type, 1.0f, 0);
        g_lastHR = device->CreateEffect(GUID_Sine, desc, &m_effect, 0);
        return;
    case 4:
        desc = BuildCurveFormat(type, 1.0f, 0, 0.5f);
        g_lastHR = device->CreateEffect(GUID_Square, desc, &m_effect, 0);
        return;
    case 5:
        desc = BuildRelFormat(type, 0, 0);
        g_lastHR = device->CreateEffect(GUID_ConstantForce, desc, &m_effect, 0);
        return;
    case 6:
        desc = BuildDualFormat(type, 0, 0, 0);
        g_lastHR = device->CreateEffect(GUID_Sine, desc, &m_effect, 0);
        break;
    }
}

// Empty; folded into the shared empty body 0x00479030.
cForceEffect::~cForceEffect()
{
}

// FUN_004ed520 -- push a parameter update to the effect (no null-guard; flags 0x20000140).
void cForceEffect::ApplyA(float a, float b)
{
    DIEFFECT *p = BuildAxisFormat(m_numAxes, a, b);
    g_lastHR = m_effect->SetParameters(p, 0x20000140);
    if (g_lastHR != 0) {
        CheckHR(m_device, g_lastHR, FE_SETP);
        return;
    }
    m_dirty = 1;
}

// FUN_004ed580 -- flags 0x20000100.
void cForceEffect::ApplyB(float a)
{
    if (m_effect != 0) {
        DIEFFECT *p = BuildPovFormat(m_numAxes, a);
        g_lastHR = m_effect->SetParameters(p, 0x20000100);
        if (g_lastHR != 0) {
            CheckHR(m_device, g_lastHR, FE_SETP);
            return;
        }
        m_dirty = 1;
    }
}

// FUN_004ed5e0 -- flags 0x20000100.
void cForceEffect::ApplyC(float a)
{
    if (m_effect != 0) {
        DIEFFECT *p = BuildButtonFormat(m_numAxes, a);
        g_lastHR = m_effect->SetParameters(p, 0x20000100);
        if (g_lastHR != 0) {
            CheckHR(m_device, g_lastHR, FE_SETP);
            return;
        }
        m_dirty = 1;
    }
}

// FUN_004ed640 -- flags 0x20000141.
void cForceEffect::ApplyD(float a, float b)
{
    if (m_effect != 0) {
        DIEFFECT *p = BuildRelFormat(m_numAxes, a, b);
        g_lastHR = m_effect->SetParameters(p, 0x20000141);
        if (g_lastHR != 0) {
            CheckHR(m_device, g_lastHR, FE_SETP);
            return;
        }
        m_dirty = 1;
    }
}

// FUN_004ed6a0 -- flags 0x20000100.
void cForceEffect::ApplyE(float a, float b)
{
    if (m_effect != 0) {
        DIEFFECT *p = BuildScaledFormat(m_numAxes, a, b);
        g_lastHR = m_effect->SetParameters(p, 0x20000100);
        if (g_lastHR != 0) {
            CheckHR(m_device, g_lastHR, FE_SETP);
            return;
        }
        m_dirty = 1;
    }
}

// FUN_004ed700 -- flags 0x20000101.
void cForceEffect::ApplyF(float a, float b, float c)
{
    if (m_effect != 0) {
        DIEFFECT *p = BuildDualFormat(m_numAxes, a, b, c);
        g_lastHR = m_effect->SetParameters(p, 0x20000101);
        if (g_lastHR != 0) {
            CheckHR(m_device, g_lastHR, FE_SETP);
            return;
        }
        m_dirty = 1;
    }
}

// FUN_004ed760 -- flags 0x20000140.
void cForceEffect::ApplyG(float a, float b, float c)
{
    if (m_effect != 0) {
        DIEFFECT *p = BuildCurveFormat(m_numAxes, a, b, c);
        g_lastHR = m_effect->SetParameters(p, 0x20000140);
        if (g_lastHR != 0) {
            CheckHR(m_device, g_lastHR, FE_SETP);
            return;
        }
        m_dirty = 1;
    }
}

// FUN_004ed7c0 -- stop the effect if it is armed; brief settle delay; report success.
// The clear stands in a two-pass loop: retail loads the member, runs the loop, stores it once afterwards.
int cForceEffect::Stop()
{
    if (m_effect != 0 && m_dirty != 0) {
        g_lastHR = m_effect->Stop();
        m_dirty = 0;
        for (int i = 0; i < 2; i++)
            m_fieldE0 = 0;
        return g_lastHR == 0;
    }
    return 0;
}

// FUN_004ed810 -- give the effect back to DirectInput and forget the device.
int cForceEffect::Release()
{
    if (m_effect != 0) {
        m_effect->Unload();
        m_effect->Release();
        m_effect = 0;
    }
    m_device = 0;
    m_dirty = 0;
    m_numAxes = 0;
    return 1;
}
