#version 460
// What throws shadows, as the sun sees it.
#extension GL_GOOGLE_include_directive : require
#include "scene.glsl"
layout(location = 0) out vec2 place;
layout(location = 1) flat out uint material;

#define object Objects(objects).all[gl_InstanceIndex]
#define points(at) Word(Points(object.points), at)

void main()
{
    const uint first = uint(gl_VertexIndex) * object.size;
    const uint at = first + object.position;
    const vec3 position = uintBitsToFloat(uvec3(points(at), points(at + 1), points(at + 2)));
    place = object.place == NOTHING ? vec2(0.0) : uintBitsToFloat(uvec2(points(first + object.place), points(first + object.place + 1)));
    material = object.material;
    const vec4 seen = vec4(object.world * vec4(position, 1.0), 1.0);
    gl_Position = vec4(Tiles(shadows).all[tile].toTile * seen, dot(Tiles(shadows).all[tile].away, seen));
    if (Tiles(shadows).all[tile].away.xyz == vec3(0.0))
        gl_Position.z = max(gl_Position.z, 0.0);        // too far towards the sun, but its shadow counts
}
