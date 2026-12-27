#version 450
layout(constant_id = 0) const bool holes = false;       // what is more transparent than leastAlpha is left out
layout(set = 0, binding = 0) uniform sampler2D picture;
layout(push_constant) uniform Values {
    layout(offset = 64) float leastAlpha;
};
layout(location = 0) in vec4 shade;
layout(location = 1) in vec2 place;
layout(location = 0) out vec4 colour;
void main()
{
    colour = texture(picture, place) * shade;
    if (holes && colour.a < leastAlpha)
        discard;
}
