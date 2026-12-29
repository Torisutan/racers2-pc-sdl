// What the passes get that follow the rays of a camera (sRayValues, ModernRenderer.cpp).
layout(push_constant, scalar) uniform Values {
    uvec2 scene, things, hits, objects, materials;
    vec3  middle, right, down;  // sScreenRays
    vec2  nearness;
    vec3  eye;
    ivec2 corner, size;         // of its part of the picture
    uint  width;                // of the whole picture
    uint  flats;                // RAY_FLAT of its camera
    uvec2 more;                 // for paths.comp: sPath, else 0
};
vec3 GetWay(vec2 pixel)         // in its part
{
    const vec2 at = (pixel + 0.5) / vec2(size) * 2.0 - 1.0;
    return middle + right * at.x + down * at.y;
}
