#version 460
#extension GL_GOOGLE_include_directive : require
#include "moved.glsl"
layout(location = 0) in vec3 now;
layout(location = 1) in vec3 before;
layout(location = 2) flat in uint isNew;
layout(location = 0) out vec2 way;
void main() { way = isNew != 0 || before.z <= 0.0 ? vec2(UNKNOWN) : before.xy / before.z - now.xy / now.z; }
