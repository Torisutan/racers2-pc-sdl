#version 460
// Things that have moved since the last picture: where they were on it. All else follows from the depth, see steady.frag.
#extension GL_GOOGLE_include_directive : require
#define MOVED 1
#include "scene.glsl"
layout(location = 0) out vec3 now;              // x, y and w on the picture
layout(location = 1) out vec3 before;
layout(location = 2) flat out uint isNew;
invariant gl_Position;

vec3 ReadVector(Points points, uint at)
{
    return uintBitsToFloat(uvec3(Word(points, at), Word(points, at + 1), Word(points, at + 2)));
}

void main()
{
    const uint at = uint(gl_VertexIndex) * Objects(objects).all[gl_InstanceIndex].size + Objects(objects).all[gl_InstanceIndex].position;
    const uint view = Objects(objects).all[gl_InstanceIndex].camera, move = Objects(objects).all[gl_InstanceIndex].moved;
    const vec3 position = ReadVector(Points(Objects(objects).all[gl_InstanceIndex].points), at);
    const vec3 seen = Objects(objects).all[gl_InstanceIndex].world * vec4(position, 1.0);
    gl_Position = Cameras(cameras).all[view].toPicture * vec4(seen, 1.0);
    now = gl_Position.xyw;
    gl_Position.xy += Cameras(cameras).all[view].jitter * gl_Position.w;
    const vec3 old = Moves(moves).all[move].world * vec4(ReadVector(OldPoints(Moves(moves).all[move].points), at), 1.0);
    before = (Movements(movements).all[Cameras(cameras).all[view].movement].toPicture * vec4(old, 1.0)).xyw;
    isNew = Moves(moves).all[move].isNew;
}
