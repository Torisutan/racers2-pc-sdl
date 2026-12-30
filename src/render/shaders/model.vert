#version 450
// Models, with the light of Direct3D: worked out for each vertex, in the space of the camera. The normals are not made one long again.
// BUMPS: 1 for relief.frag, which gets the light of the sun apart. SECOND: 1 with a second texture. TERRAIN: 1 for the terrain, whose vertices have the weights of its four textures in place of a colour.
layout(constant_id = 0) const bool lit = false;         // else the vertices have their final colour
layout(constant_id = 1) const int secondFrom = 0;       // the second texture shows: 0 nothing (there is none), 1 where the normal points, 2 what is mirrored
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec4 vertexColour;              // blue, green, red, alpha
layout(location = 3) in vec2 vertexPlace;
layout(push_constant) uniform Place {
    mat4 transform;
};
layout(set = 2, binding = 0) uniform Values {           // see sModelBlock
    mat4 toCamera;
    mat4 secondTransform;
    mat3 turnNormal;
    vec4 material[4];                                   // see sModelMaterial
    float materialAlpha;
    int numLights;
};
layout(set = 2, binding = 1) uniform Lights {
    vec4 lights[48];                                    // six for each light, see sShaderLight
};
#if BUMPS
layout(location = 0) out vec4 shade;
layout(location = 1) out vec3 gloss;
layout(location = 3) out vec4 weights;
layout(location = 4) out vec3 sunlit;
layout(location = 5) out vec3 across;
layout(location = 6) out vec3 there;
layout(location = 7) flat out vec3 toSun;
#elif TERRAIN
layout(location = 4) out vec3 layerShade[4];            // the light times the weight
#else
layout(location = 0) out vec4 shade;
layout(location = 1) out vec3 gloss;
#endif
layout(location = 2) out vec2 place;
#if SECOND
layout(location = 3) out vec3 secondPlace;
#endif
invariant gl_Position;
void main()
{
    gl_Position = transform * vec4(position, 1.0);
    gl_PointSize = 1.0;
    place = vertexPlace;
#if SECOND
    secondPlace = vec3(0.0);
    if (secondFrom != 0) {
        vec3 direction = turnNormal * normal;
        if (secondFrom == 2) {
            vec3 toEye = -normalize((toCamera * vec4(position, 1.0)).xyz);
            direction = 2.0 * dot(toEye, direction) * direction - toEye;
        }
        secondPlace = (secondTransform * vec4(direction, 1.0)).xyz;
    }
#endif
#if !TERRAIN
    gloss = vec3(0.0);
    shade = vertexColour.bgra;
    if (!lit)
        return;
#endif
#if BUMPS
    sunlit = toSun = vec3(0.0);
#endif
    vec3 shine = vec3(0.0);
    vec3 seen = (toCamera * vec4(position, 1.0)).xyz;
    vec3 facing = turnNormal * normal;
    vec4 surface = mix(material[2], vertexColour.bgra, material[1].w);
    vec3 colour = material[0].rgb + material[0].a * vertexColour.bgr;
    for (int i = 0; i < numLights; i++) {
        vec4 source = lights[i * 6], direction = lights[i * 6 + 1], ambient = lights[i * 6 + 2];
        vec4 diffuse = lights[i * 6 + 3], specular = lights[i * 6 + 4], cone = lights[i * 6 + 5];
        vec3 toLight = -direction.xyz;
        float strength = 1.0;
        if (source.w != 0.0) {
            toLight = source.xyz - seen;
            float distance = length(toLight);
            if (distance > direction.w)
                continue;
            toLight /= distance;
            strength = 1.0 / (distance * diffuse.w);
            if (source.w == 2.0) {
                float middle = dot(-toLight, direction.xyz);
                if (middle <= cone.y)
                    continue;
                if (middle <= cone.x)
                    strength *= pow((middle - cone.y) / (cone.x - cone.y), cone.z);
            }
        }
        colour += material[1].rgb * ambient.rgb * strength;
        float towards = dot(facing, toLight);
#if BUMPS
        bool isSun = source.w == 0.0 && toSun == vec3(0.0);
        if (isSun) {                                    // the pixels do that
            toSun = toLight;
            sunlit = surface.rgb * diffuse.rgb;
        }
#endif
        if (towards > 0.0) {
#if BUMPS
            if (!isSun)
#endif
            colour += surface.rgb * diffuse.rgb * (towards * strength);
            float mirrored = dot(facing, normalize(toLight - normalize(seen)));
            if (material[3].w != 0.0 && mirrored > 0.0)
                shine += material[3].rgb * specular.rgb * (pow(mirrored, material[3].w) * strength);
        }
    }
#if BUMPS
    shade = vec4(colour, clamp(surface.a, 0.0, 1.0));
    gloss = clamp(shine, 0.0, 1.0);
    weights = vertexColour;
    across = facing;
    there = seen;
#elif TERRAIN
    for (int i = 0; i < 4; i++)
        layerShade[i] = clamp(colour * vertexColour[i], 0.0, 1.0);
#else
    shade = clamp(vec4(colour, surface.a), 0.0, 1.0);
    gloss = clamp(shine, 0.0, 1.0);
#endif
}
