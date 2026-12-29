// For "/surfaces N": what a thing is made of instead of how it is lit, the same for things that are drawn and for those that rays meet.
// N: 1 the colour of its texture, 2 which way it faces, 3 another colour for each object. The ground is one for this.
// 4: like 1, with everything that is clear, and with the light of what has its final colour.
layout(constant_id = 8) const int shown = 0;
vec3 ShowSurface(vec3 picture, vec3 facing, uint number)
{
    if (shown == 2)
        return facing * 0.5 + 0.5;
    if (shown == 3)
        return number == NOTHING ? vec3(0.5) : unpackUnorm4x8((number + 1) * 0x9e3779b1u).rgb;
    return picture;
}
