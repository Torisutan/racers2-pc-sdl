// Lights.cpp -- the lights of the game hand their settings to the renderer. PS2 names: PS2 Lighting.cpp; the original spoke to
// Direct3D here, that part is in src/lighting/PS2Lighting.cpp now.
#include "Lighting.h"
#include "Renderer.h"

static sLightSettings GetSettings(const cLight &light, eLightType type)
{
    sLightSettings settings = {};
    settings.type = type;
    settings.ambient = light.m_ambient;
    settings.diffuse = light.m_diffuse;
    settings.specular = light.m_specular;
    settings.position = Vector(0.0f, 0.0f, 0.0f);
    settings.direction = Vector(0.0f, 0.0f, 0.0f);
    settings.range = 2147483648.0f;
    return settings;
}

// OG 0x004bef60
void cDirectionalLight::SetLightInfo()
{
    sLightSettings settings = GetSettings(*this, LIGHT_DIRECTIONAL);
    settings.direction = m_direction;
    gpRenderer->SetLight(m_lightIndex, settings);
}

// OG 0x004bee30
void cPointLight::SetLightInfo()
{
    sLightSettings settings = GetSettings(*this, LIGHT_POINT);
    settings.position = m_position;
    settings.range = m_range.range;
    settings.attenuation = m_range.attenuation;
    gpRenderer->SetLight(m_lightIndex, settings);
}

// OG 0x004befe0
void cSpotLight::SetLightInfo()
{
    sLightSettings settings = GetSettings(*this, LIGHT_SPOT);
    settings.position = m_position;
    settings.direction = m_direction;
    settings.range = m_range.range;
    settings.attenuation = m_range.attenuation;
    settings.cone = m_cone;
    gpRenderer->SetLight(m_lightIndex, settings);
}

// OG 0x004bedb0
void cAmbientLight::SetLightInfo()
{
    const cRGBA &colour = m_init.m_colour;
    gpRenderer->SetAmbientLight(sColour(colour.r * (1.0f / 255.0f), colour.g * (1.0f / 255.0f), colour.b * (1.0f / 255.0f),
                                        colour.a * (1.0f / 255.0f)));
}

// OG 0x004bece0
void cLight::CreateLight()
{
    m_lightIndex = gpRenderer->CreateLight();
}

// OG 0x004bed00
void cLight::DeleteLight()
{
    if (m_lightIndex != -1) {
        gpRenderer->DeleteLight(m_lightIndex);
        m_lightIndex = -1;
    }
}

// OG 0x004bed30
void cLight::SwitchLight(unsigned int on)
{
    gpRenderer->SwitchLight(m_lightIndex, on == 1);
    m_on = on;
}
