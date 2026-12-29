#version 460
// The average of what paths.comp has added up.
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_scalar_block_layout : require
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Sums { vec4 all[]; };
layout(push_constant, scalar) uniform Values {
    uvec2 sums;
    uint  width;
};
layout(location = 0) out vec4 colour;
void main()
{
    const uvec2 pixel = uvec2(gl_FragCoord.xy);
    const vec4 sum = Sums(sums).all[pixel.y * width + pixel.x];
    colour = vec4(sum.rgb / max(sum.a, 1.0), 1.0);
}
