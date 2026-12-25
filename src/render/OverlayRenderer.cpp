// Overlay clipping (file name [inferred] from the PS2 build's "PS2 Overlay Renderer.cpp", which holds this function and
// RenderOverlay; the PC build has RenderOverlay in Rendering.cpp). Its .obj is 0x004fb860..0x004fba0a: opened by its
// start-up code, closed by that of Force Objects.cpp at 0x004fba10.
#include <windows.h>
#include <d3d8.h>
#include "PS2Renderer.h"
#include "Overlay.h"
#include "MathsConstants.h"   // TWOPI: start-up code 0x004fb870 -> 0x006f9988

// cPS2Renderer::ClipOverlay(sOverlayProps&)  (0x004fb880; PS2 0x00260ee0). Cut an overlay to its clip window, the texture
// with it. 0 when nothing is left, and on PC for a turned overlay too (the PS2 caller tests the angle instead).
int cPS2Renderer::ClipOverlay(sOverlayProps &props)
{
    float width = props.corner[1].x - props.corner[0].x;
    float height = props.corner[1].y - props.corner[0].y;
    if (props.angle != 0.0f)
        return 0;
    width = width <= 0.0f ? 0.0f : 1.0f / width;
    height = height <= 0.0f ? 0.0f : 1.0f / height;
    if (props.corner[0].x < props.clip[0].x) {
        float cut = (props.clip[0].x - props.corner[0].x) * width;
        if (cut <= 0.0f)
            return 0;
        props.texture.m_uv[0].u += (props.texture.m_uv[1].u - props.texture.m_uv[0].u) * cut;
        props.corner[0].x = props.clip[0].x;
    }
    if (props.corner[1].x > props.clip[1].x) {
        float cut = (props.corner[1].x - props.clip[1].x) * width;
        if (cut <= 0.0f)
            return 0;
        props.texture.m_uv[1].u -= (props.texture.m_uv[1].u - props.texture.m_uv[0].u) * cut;
        props.corner[1].x = props.clip[1].x;
    }
    if (props.corner[0].y < props.clip[0].y) {
        float cut = (props.clip[0].y - props.corner[0].y) * height;
        if (cut <= 0.0f)
            return 0;
        props.texture.m_uv[0].v += (props.texture.m_uv[1].v - props.texture.m_uv[0].v) * cut;
        props.corner[0].y = props.clip[0].y;
    }
    if (props.corner[1].y > props.clip[1].y) {
        float cut = (props.corner[1].y - props.clip[1].y) * height;
        if (cut <= 0.0f)
            return 0;
        props.texture.m_uv[1].v -= (props.texture.m_uv[1].v - props.texture.m_uv[0].v) * cut;
        props.corner[1].y = props.clip[1].y;
    }
    return 1;
}
