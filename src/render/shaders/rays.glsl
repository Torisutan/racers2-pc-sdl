// The depth of the solid things in a picture of half the size, and where in the world they are, counted from the camera (ScreenRays.h).
#include "slots.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(push_constant, scalar) uniform Values {
    vec3  middle, right, down;
    vec2  nearness;
    ivec4 area;                 // left, top, width, height of this camera's part, in pixels of this picture
    vec2  start, step;          // x and y of the pixel 0 0, and from one to the next
    uint  depths;               // their places in the table of textures
#ifdef FOR_PROBES
    uint  wide;                 // so many pixels are in each line of `lights`
    uvec2 probes, lights;       // probes.glsl
    vec3  eye;                  // in the world
#else
    uint  raw;                  // only for smooth.frag
    uvec2 movements;            // only for occlusion.frag, see movement.glsl
    int   camera;               // in movements. -1 = there is no picture before
    uint  before;               // the light of that one, in the size of the whole picture
#endif
};
float GetDepth(ivec2 pixel) { return texelFetch(pictures[SLOT(depths, 0)], clamp(pixel, area.xy, area.xy + area.zw - 1), 0).r; }
float GetNearness(float depth) { return nearness.x * depth + nearness.y; }
vec3 GetPlace(ivec2 pixel, float depth)
{
    const vec2 at = start + step * vec2(pixel);
    return (middle + right * at.x + down * at.y) / GetNearness(depth);
}
