#version 460
// Adds the light that one lamp sends to the camera through the haze. It is drawn over the part of the picture that the lamp can reach.
// Walls between the lamp and the haze are not asked for.
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_EXT_samplerless_texture_functions : require
#extension GL_EXT_scalar_block_layout : require
layout(set = 0, binding = 0) uniform texture2D pictures[];
layout(push_constant, scalar) uniform Values {
    vec3  middle, right, down;  // see sScreenRays
    vec2  nearness;
    vec2  start, step;          // x and y of the pixel 0 0, and from one to the next
    vec3  lamp;                 // from the camera
    float range;
    vec3  light;                // at the distance 1, times how thick the haze is
    vec3  direction;            // of a spotlight
    vec3  cone;                 // cosines of half its angle, inside and outside, and how it gets darker between them. x < -1 = it shines everywhere
    uint  depth;                // in the table of textures
    uint  turn;                 // another number for each picture
};
layout(location = 0) out vec4 colour;

const int   LOOKS = 10;
const float SIZE = 3.0;             // of a lamp: closer to it the haze does not get brighter

// The part of the way through the cone, `from` a place that is counted from its tip. y <= x = there is none.
vec2 CutCone(vec3 from, vec3 way, vec2 part)
{
    const float squared = cone.y * cone.y, a = dot(way, direction), b = dot(from, direction);
    const float first = a * a - squared, half2 = a * b - squared * dot(way, from), last = b * b - squared * dot(from, from), root = half2 * half2 - first * last;
    if (cone.y <= 0.0 || abs(first) < 1.0e-6)
        return part;                // the looks find out
    if (root <= 0.0)
        return vec2(0.0);
    const float left = (-half2 - sqrt(root)) / first, right = (-half2 + sqrt(root)) / first, less = min(left, right), more = max(left, right);
    if (first > 0.0)                // it leaves the cone never, or came from far away
        return a > 0.0 ? vec2(max(part.x, more), part.y) : vec2(part.x, min(part.y, less));
    return b + a * (less + more) * 0.5 > 0.0 ? vec2(max(part.x, less), min(part.y, more)) : vec2(0.0);       // the other one is the cone behind the lamp
}

void main()
{
    const ivec2 pixel = ivec2(gl_FragCoord.xy);
    const vec2 at = start + step * vec2(pixel);
    const vec3 along = middle + right * at.x + down * at.y, way = normalize(along);
    const float depth = texelFetch(pictures[depth], pixel, 0).r, near = nearness.x * depth + nearness.y;
    colour = vec4(0.0);
    // Where the way is in the ball around the lamp, counted from the place that is nearest to it
    const float nearest = dot(lamp, way), aside = dot(lamp, lamp) - nearest * nearest, inside = range * range - aside;
    if (inside <= 0.0)
        return;
    const float end = depth >= 1.0 || near <= 0.0 ? 1.0e9 : length(along) / near;
    vec2 part = vec2(max(-nearest, -sqrt(inside)), min(end - nearest, sqrt(inside)));
    const vec3 from = way * nearest - lamp;
    const bool isSpot = cone.x >= -1.0;
    if (isSpot)
        part = CutCone(from, way, part);
    if (part.y <= part.x)
        return;
    const float off = sqrt(max(aside, 0.0) + SIZE * SIZE), angle = atan(part.x / off), wide = atan(part.y / off) - angle;
    if (!isSpot) {
        // 1 / distance squared, less what is left of it at the end of the range
        colour.rgb = light * max(wide / off - (part.y - part.x) / (range * range + SIZE * SIZE), 0.0);
        return;
    }
    // Each look stands for the same angle seen from the lamp, so for the same light.
    const float turned = fract(52.9829189 * fract(dot(vec2(pixel) + 5.588238 * float(turn % 64u), vec2(0.06711056, 0.00583715))));
    float sum = 0.0;
    for (int i = 0; i < LOOKS; i++) {
        const vec3 place = from + way * (tan(angle + wide * (float(i) + turned) / float(LOOKS)) * off);
        const float away = length(place), middle = dot(place, direction) / max(away, 1.0e-6), far = away / range;
        const float strength = pow(clamp((middle - cone.y) / max(cone.x - cone.y, 1.0e-4), 0.0, 1.0), max(cone.z, 0.01)) * max(1.0 - far * far * far * far, 0.0);
        sum += strength * strength;
    }
    colour.rgb = light * (sum * wide / (off * float(LOOKS)));
}
