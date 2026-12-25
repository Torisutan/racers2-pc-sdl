#ifndef LR2_POINT_H
#define LR2_POINT_H

#include "FloatBits.h"


// sPoint — the engine's 2-float UI/overlay point (position, size, clip corner). PS2 oracle: appears
// only as a parameter type (0 methods), e.g. cOverlay::SetPosition(const sPoint&) /
// cTextString::SetPosition(const sPoint&,int) / cMessageBox::Begin(int,const sPoint&,float) — a pure
// value type. SPINE HEADER: previously defined identically in BuilderCommon.h, MenuItems.h,
// NetworkControl.h and Overlay.cpp; unified here.
static inline float PointAbs(float value)   // [inferred]
{
    int bits = FloatBits(value) & 0x7fffffff;
    return BitsToFloat(bits);
}

struct sPoint {
    float x, y;

    // Inline constructors, so LR2.MAP has no symbol for them. The empty one is the 2-element array helper's
    // argument (0x00409190); the other stores both floats (start-up code 0x00417b40..0x00417cf0).
    sPoint() {}
    sPoint(float px, float py) : x(px), y(py) {}

    // [inferred] Scale in place: 0x004ae480 copies a point whole, then scales the copy.
    sPoint &operator+=(const sPoint &p)
    {
        x += p.x;
        y += p.y;
        return *this;
    }
    sPoint &operator-=(const sPoint &p)   // [inferred] (cHUDManager::CalcMapPosition 0x0042d5f0)
    {
        x -= p.x;
        y -= p.y;
        return *this;
    }
    // [inferred] name. Equal to within 0.0001: the PS2 cLeagueTracks::Update and cLobbyDetailsDisplay::Update make the answer first
    // and test it afterwards.
    int operator==(const sPoint &p) const
    {
        return PointAbs(x - p.x) <= 0.0001f && PointAbs(y - p.y) <= 0.0001f;
    }
    sPoint &operator*=(float s)
    {
        x *= s;
        y *= s;
        return *this;
    }
};

#endif // LR2_POINT_H
