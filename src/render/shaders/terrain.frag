#version 450
// The terrain: its textures are added up at once, as drawing it again for each of them costs a graphics chip that draws in tiles far more.
layout(constant_id = 1) const int layers = 1;
layout(set = 0, binding = 0) uniform sampler2D picture0;
layout(set = 1, binding = 0) uniform sampler2D picture1;
layout(set = 3, binding = 0) uniform sampler2D picture2;
layout(set = 4, binding = 0) uniform sampler2D picture3;
layout(location = 2) in vec2 place;
layout(location = 4) in vec3 layerShade[4];
layout(location = 0) out vec4 colour;
void main()
{
    colour = vec4(texture(picture0, place).rgb * layerShade[0], 1.0);
    if (layers > 1)
        colour.rgb += texture(picture1, place).rgb * layerShade[1];
    if (layers > 2)
        colour.rgb += texture(picture2, place).rgb * layerShade[2];
    if (layers > 3)
        colour.rgb += texture(picture3, place).rgb * layerShade[3];
}
