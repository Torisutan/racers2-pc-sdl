// Overlay clipping (file name [inferred] from the PS2 build's "PS2 Overlay Renderer.cpp", which holds this function and
// RenderOverlay; the PC build has RenderOverlay in Rendering.cpp). Its .obj is 0x004fb860..0x004fba0a: opened by its
// start-up code, closed by that of Force Objects.cpp at 0x004fba10.
#include "Overlay.h"
#include "FloatBits.h"
#include "PortableMaths.h"
#include "MathsConstants.h"   // TWOPI: start-up code 0x004fb870 -> 0x006f9988

// Port: both functions are for every renderer now, so they do not belong to cPS2Renderer.

// cPS2Renderer::ClipOverlay(sOverlayProps&)  (0x004fb880; PS2 0x00260ee0). Cut an overlay to its clip window, the texture
// with it. 0 when nothing is left, and on PC for a turned overlay too (the PS2 caller tests the angle instead).
static int ClipOverlay(sOverlayProps &props)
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

// [inferred] The two coordinates of a point turned about the origin.
static inline float TurnedX(float x, float y, float s, float c)
{
    float along = x * c;
    float across = y * s;
    return along - across;
}
static inline float TurnedY(float x, float y, float s, float c)
{
    float along = y * c;
    float across = x * s;
    return across + along;
}

// Where an overlay is drawn, in pixels: top left, top right, bottom left, bottom right, cut to its clip window or turned about its centre.
// `origin` and `size` are those of the viewport. 0 = nothing of it can be seen. The first half of RenderOverlay 0x004df260: the angle is
// tested as an integer (0x004df3db).
int GetOverlayCorners(const sOverlayProps &props, const sPoint &origin, const sPoint &size, sPoint corner[4], cTextureUV uv[4])
{
    sOverlayProps clipped = props;
    if ((props.corner[0].x < props.clip[0].x || props.corner[0].y < props.clip[0].y || props.corner[1].x > props.clip[1].x ||
         props.corner[1].y > props.clip[1].y) && ClipOverlay(clipped) == 0)
        return 0;
    if (FloatBits(clipped.angle) != 0) {
        float angle = -clipped.angle;
        float s = (float)Sin(angle);
        float c = (float)Cos(angle);
        sPoint half = clipped.corner[1];
        half -= clipped.corner[0];
        half *= 0.5f;
        sPoint centre = clipped.corner[0];
        centre += half;
        centre.x *= size.x;
        centre.y *= size.y;
        centre += origin;
        half.x *= size.x;
        half.y *= size.y;
        for (int i = 0; i < 4; i++) {
            float x = i & 1 ? half.x : -half.x;
            float y = i & 2 ? half.y : -half.y;
            corner[i].x = TurnedX(x, y, s, c) + centre.x;
            corner[i].y = TurnedY(x, y, s, c) + centre.y;
        }
    } else {
        for (int i = 0; i < 4; i++) {
            corner[i].x = clipped.corner[i & 1].x * size.x + origin.x;
            corner[i].y = clipped.corner[i >> 1].y * size.y + origin.y;
        }
    }
    for (int i = 0; i < 4; i++) {
        uv[i].u = clipped.texture.m_uv[i & 1].u;
        uv[i].v = clipped.texture.m_uv[i >> 1].v;
    }
    return 1;
}
