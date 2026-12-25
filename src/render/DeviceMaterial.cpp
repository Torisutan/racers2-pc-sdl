// cMaterial's Direct3D form (PC only, file name [inferred]). Its .obj is 0x004fb7d0..0x004fb857: opened by its
// start-up code, closed by the next start-up code at 0x004fb860.
#include <windows.h>
#include <d3d8.h>
#include "Textures.h"
#include "MathsConstants.h"

// OG 0x004fb7f0
void cMaterial::GetDeviceMaterial(D3DMATERIAL8 *material)
{
    float alpha = 1.0f - props.m_unknown44;
    material->Ambient.r = props.m_colour0.r;
    material->Ambient.g = props.m_colour0.g;
    material->Ambient.b = props.m_colour0.b;
    material->Ambient.a = alpha;
    material->Diffuse.r = props.m_colour10.r;
    material->Diffuse.g = props.m_colour10.g;
    material->Diffuse.b = props.m_colour10.b;
    material->Diffuse.a = alpha;
    material->Emissive.r = props.m_lightColour.r;
    material->Emissive.g = props.m_lightColour.g;
    material->Emissive.b = props.m_lightColour.b;
    material->Emissive.a = alpha;
    material->Specular.r = props.m_colour20.r;
    material->Specular.g = props.m_colour20.g;
    material->Specular.b = props.m_colour20.b;
    material->Specular.a = alpha;
    material->Power = props.m_unknown40;
}
