#version 460
// From the light that reaches the camera to the picture on the screen.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#include "colour.glsl"
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(push_constant) uniform Values {
    uint light;                 // its place in the table of textures
};
layout(location = 0) out vec4 colour;
void main()
{
    colour = vec4(ToSeen(texelFetch(pictures[light], ivec2(gl_FragCoord.xy), 0).rgb), 1.0);
}
