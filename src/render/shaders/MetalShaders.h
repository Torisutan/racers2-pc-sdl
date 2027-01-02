// Made by tools/shaders.py from the shaders in this folder. Do not change it by hand.
// checksum: 39a2dd167a0ef342e7b5d08778e3f9a3f590c12ba711cd73eedeb0be19b89a77

// flat.vert
static const char sFlatVertexText[] = R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Values
{
    float4x4 transform;
};

struct main0_out
{
    float4 shade [[user(locn0)]];
    float2 place [[user(locn1)]];
    float4 gl_Position [[position, invariant]];
};

struct main0_in
{
    float4 position [[attribute(0)]];
    float4 vertexColour [[attribute(1)]];
    float2 vertexPlace [[attribute(2)]];
};

vertex main0_out main0(main0_in in [[stage_in]], constant Values& _31 [[buffer(0)]])
{
    main0_out out = {};
    out.shade = in.vertexColour.zyxw;
    out.place = in.vertexPlace;
    float4 _37 = _31.transform * in.position;
    out.gl_Position = _37;
    return out;
}
)metal";

// flat.frag
static const char sFlatFragmentText[] = R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

constant bool holes_tmp [[function_constant(0)]];
constant bool holes = is_function_constant_defined(holes_tmp) ? holes_tmp : false;

struct Values
{
    char _m0_pad[64];
    float leastAlpha;
};

struct main0_out
{
    float4 colour [[color(0)]];
};

struct main0_in
{
    float4 shade [[user(locn0)]];
    float2 place [[user(locn1)]];
};

fragment main0_out main0(main0_in in [[stage_in]], constant Values& _35 [[buffer(0)]], texture2d<float> picture [[texture(0)]], sampler pictureSmplr [[sampler(0)]])
{
    main0_out out = {};
    out.colour = picture.sample(pictureSmplr, in.place) * in.shade;
    bool _42;
    if (holes)
    {
        _42 = out.colour.w < _35.leastAlpha;
    }
    else
    {
        _42 = holes;
    }
    if (_42)
    {
        discard_fragment();
    }
    return out;
}
)metal";

// model.vert -DSECOND=0 -DTERRAIN=0
static const char sModelVertexText0[] = R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Place
{
    float4x4 transform;
};

constant bool lit_tmp [[function_constant(0)]];
constant bool lit = is_function_constant_defined(lit_tmp) ? lit_tmp : false;
constant bool _55 = (!lit);

struct Values
{
    float4x4 toCamera;
    float4x4 secondTransform;
    float3x3 turnNormal;
    float4 material[4];
    float materialAlpha;
    int numLights;
};

struct Lights
{
    float4 lights[48];
};

constant int secondFrom_tmp [[function_constant(1)]];
constant int secondFrom = is_function_constant_defined(secondFrom_tmp) ? secondFrom_tmp : 0;

struct main0_out
{
    float4 shade [[user(locn0)]];
    float3 gloss [[user(locn1)]];
    float2 place [[user(locn2)]];
    float4 gl_Position [[position, invariant]];
    float gl_PointSize [[point_size]];
};

struct main0_in
{
    float3 position [[attribute(0)]];
    float3 normal [[attribute(1)]];
    float4 vertexColour [[attribute(2)]];
    float2 vertexPlace [[attribute(3)]];
};

vertex main0_out main0(main0_in in [[stage_in]], constant Place& _19 [[buffer(0)]], constant Values& _67 [[buffer(1)]], constant Lights& _128 [[buffer(2)]])
{
    main0_out out = {};
    float4 _31 = float4(in.position, 1.0);
    float4 _32 = _19.transform * _31;
    out.gl_Position = _32;
    out.gl_PointSize = 1.0;
    out.place = in.vertexPlace;
    out.gloss = float3(0.0);
    out.shade = in.vertexColour.zyxw;
    if (_55)
    {
        return out;
    }
    float3 shine = float3(0.0);
    float3 seen = (_67.toCamera * float4(in.position, 1.0)).xyz;
    float3 facing = _67.turnNormal * in.normal;
    float4 surface = mix(_67.material[2], in.vertexColour.zyxw, float4(_67.material[1].w));
    float3 colour = _67.material[0].xyz + (in.vertexColour.zyx * _67.material[0].w);
    for (int i = 0; i < _67.numLights; i++)
    {
        float4 source = _128.lights[i * 6];
        float4 direction = _128.lights[(i * 6) + 1];
        float4 ambient = _128.lights[(i * 6) + 2];
        float4 diffuse = _128.lights[(i * 6) + 3];
        float4 specular = _128.lights[(i * 6) + 4];
        float4 cone = _128.lights[(i * 6) + 5];
        float3 toLight = -direction.xyz;
        float strength = 1.0;
        if (source.w != 0.0)
        {
            toLight = source.xyz - seen;
            float _distance = length(toLight);
            if (_distance > direction.w)
            {
                continue;
            }
            toLight /= float3(_distance);
            strength = 1.0 / (_distance * diffuse.w);
            if (source.w == 2.0)
            {
                float middle = dot(-toLight, direction.xyz);
                if (middle <= cone.y)
                {
                    continue;
                }
                if (middle <= cone.x)
                {
                    strength *= powr((middle - cone.y) / (cone.x - cone.y), cone.z);
                }
            }
        }
        colour += ((_67.material[1].xyz * ambient.xyz) * strength);
        float towards = dot(facing, toLight);
        if (towards > 0.0)
        {
            colour += ((surface.xyz * diffuse.xyz) * (towards * strength));
            float mirrored = dot(facing, fast::normalize(toLight - fast::normalize(seen)));
            if ((_67.material[3].w != 0.0) && (mirrored > 0.0))
            {
                shine += ((_67.material[3].xyz * specular.xyz) * (powr(mirrored, _67.material[3].w) * strength));
            }
        }
    }
    out.shade = fast::clamp(float4(colour, surface.w), float4(0.0), float4(1.0));
    out.gloss = fast::clamp(shine, float3(0.0), float3(1.0));
    return out;
}
)metal";

// model.vert -DSECOND=1 -DTERRAIN=0
static const char sModelVertexText1[] = R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Place
{
    float4x4 transform;
};

constant int secondFrom_tmp [[function_constant(1)]];
constant int secondFrom = is_function_constant_defined(secondFrom_tmp) ? secondFrom_tmp : 0;
constant bool _50 = (secondFrom != 0);

struct Values
{
    float4x4 toCamera;
    float4x4 secondTransform;
    float3x3 turnNormal;
    float4 material[4];
    float materialAlpha;
    int numLights;
};

constant bool _68 = (secondFrom == 2);
constant bool lit_tmp [[function_constant(0)]];
constant bool lit = is_function_constant_defined(lit_tmp) ? lit_tmp : false;
constant bool _109 = (!lit);

struct Lights
{
    float4 lights[48];
};

struct main0_out
{
    float4 shade [[user(locn0)]];
    float3 gloss [[user(locn1)]];
    float2 place [[user(locn2)]];
    float3 secondPlace [[user(locn3)]];
    float4 gl_Position [[position, invariant]];
    float gl_PointSize [[point_size]];
};

struct main0_in
{
    float3 position [[attribute(0)]];
    float3 normal [[attribute(1)]];
    float4 vertexColour [[attribute(2)]];
    float2 vertexPlace [[attribute(3)]];
};

vertex main0_out main0(main0_in in [[stage_in]], constant Place& _19 [[buffer(0)]], constant Values& _60 [[buffer(1)]], constant Lights& _171 [[buffer(2)]])
{
    main0_out out = {};
    float4 _31 = float4(in.position, 1.0);
    float4 _32 = _19.transform * _31;
    out.gl_Position = _32;
    out.gl_PointSize = 1.0;
    out.place = in.vertexPlace;
    out.secondPlace = float3(0.0);
    if (_50)
    {
        float3 direction = _60.turnNormal * in.normal;
        if (_68)
        {
            float3 toEye = -fast::normalize((_60.toCamera * float4(in.position, 1.0)).xyz);
            direction = (direction * (2.0 * dot(toEye, direction))) - toEye;
        }
        out.secondPlace = (_60.secondTransform * float4(direction, 1.0)).xyz;
    }
    out.gloss = float3(0.0);
    out.shade = in.vertexColour.zyxw;
    if (_109)
    {
        return out;
    }
    float3 shine = float3(0.0);
    float3 seen = (_60.toCamera * float4(in.position, 1.0)).xyz;
    float3 facing = _60.turnNormal * in.normal;
    float4 surface = mix(_60.material[2], in.vertexColour.zyxw, float4(_60.material[1].w));
    float3 colour = _60.material[0].xyz + (in.vertexColour.zyx * _60.material[0].w);
    for (int i = 0; i < _60.numLights; i++)
    {
        float4 source = _171.lights[i * 6];
        float4 direction_1 = _171.lights[(i * 6) + 1];
        float4 ambient = _171.lights[(i * 6) + 2];
        float4 diffuse = _171.lights[(i * 6) + 3];
        float4 specular = _171.lights[(i * 6) + 4];
        float4 cone = _171.lights[(i * 6) + 5];
        float3 toLight = -direction_1.xyz;
        float strength = 1.0;
        if (source.w != 0.0)
        {
            toLight = source.xyz - seen;
            float _distance = length(toLight);
            if (_distance > direction_1.w)
            {
                continue;
            }
            toLight /= float3(_distance);
            strength = 1.0 / (_distance * diffuse.w);
            if (source.w == 2.0)
            {
                float middle = dot(-toLight, direction_1.xyz);
                if (middle <= cone.y)
                {
                    continue;
                }
                if (middle <= cone.x)
                {
                    strength *= powr((middle - cone.y) / (cone.x - cone.y), cone.z);
                }
            }
        }
        colour += ((_60.material[1].xyz * ambient.xyz) * strength);
        float towards = dot(facing, toLight);
        if (towards > 0.0)
        {
            colour += ((surface.xyz * diffuse.xyz) * (towards * strength));
            float mirrored = dot(facing, fast::normalize(toLight - fast::normalize(seen)));
            if ((_60.material[3].w != 0.0) && (mirrored > 0.0))
            {
                shine += ((_60.material[3].xyz * specular.xyz) * (powr(mirrored, _60.material[3].w) * strength));
            }
        }
    }
    out.shade = fast::clamp(float4(colour, surface.w), float4(0.0), float4(1.0));
    out.gloss = fast::clamp(shine, float3(0.0), float3(1.0));
    return out;
}
)metal";

// model.frag -DSECOND=0
static const char sModelFragmentText0[] = R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

constant int combine_tmp [[function_constant(1)]];
constant int combine = is_function_constant_defined(combine_tmp) ? combine_tmp : 0;
constant bool _24 = (combine == 0);
constant bool _36 = (combine == 1);
constant bool holes_tmp [[function_constant(0)]];
constant bool holes = is_function_constant_defined(holes_tmp) ? holes_tmp : false;

struct Limit
{
    char _m0_pad[64];
    float leastAlpha;
};

struct Values
{
    float4x4 toCamera;
    float4x4 secondTransform;
    float3x3 turnNormal;
    float4 material[4];
    float materialAlpha;
    int numLights;
};

struct main0_out
{
    float4 colour [[color(0)]];
};

struct main0_in
{
    float4 shade [[user(locn0)]];
    float3 gloss [[user(locn1)]];
    float2 place [[user(locn2)]];
};

fragment main0_out main0(main0_in in [[stage_in]], constant Limit& _64 [[buffer(0)]], texture2d<float> picture [[texture(0)]], sampler pictureSmplr [[sampler(0)]])
{
    main0_out out = {};
    float4 plain = picture.sample(pictureSmplr, in.place);
    if (_24)
    {
        out.colour = plain * in.shade;
    }
    else
    {
        if (_36)
        {
            out.colour = float4(plain.xyz * in.shade.xyz, plain.w);
        }
        else
        {
            out.colour = plain;
        }
    }
    bool _69;
    if (holes)
    {
        _69 = out.colour.w < _64.leastAlpha;
    }
    else
    {
        _69 = holes;
    }
    if (_69)
    {
        discard_fragment();
    }
    float4 _76 = out.colour;
    float3 _78 = _76.xyz + in.gloss;
    out.colour.x = _78.x;
    out.colour.y = _78.y;
    out.colour.z = _78.z;
    return out;
}
)metal";

// model.frag -DSECOND=1
static const char sModelFragmentText1[] = R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

constant int combine_tmp [[function_constant(1)]];
constant int combine = is_function_constant_defined(combine_tmp) ? combine_tmp : 0;
constant bool _33 = (combine == 0);
constant bool _45 = (combine == 1);
constant bool _64 = (combine == 2);
constant bool _70 = (combine == 3);
constant bool _78 = (combine == 4);

struct Values
{
    float4x4 toCamera;
    float4x4 secondTransform;
    float3x3 turnNormal;
    float4 material[4];
    float materialAlpha;
    int numLights;
};

constant bool holes_tmp [[function_constant(0)]];
constant bool holes = is_function_constant_defined(holes_tmp) ? holes_tmp : false;

struct Limit
{
    char _m0_pad[64];
    float leastAlpha;
};

struct main0_out
{
    float4 colour [[color(0)]];
};

struct main0_in
{
    float4 shade [[user(locn0)]];
    float3 gloss [[user(locn1)]];
    float2 place [[user(locn2)]];
    float3 secondPlace [[user(locn3)]];
};

fragment main0_out main0(main0_in in [[stage_in]], constant Values& _122 [[buffer(1)]], constant Limit& _138 [[buffer(0)]], texture2d<float> picture [[texture(0)]], texture2d<float> second [[texture(1)]], sampler pictureSmplr [[sampler(0)]], sampler secondSmplr [[sampler(1)]])
{
    main0_out out = {};
    float4 plain = picture.sample(pictureSmplr, in.place);
    float4 around = second.sample(secondSmplr, in.secondPlace.xy);
    if (_33)
    {
        out.colour = plain * in.shade;
    }
    else
    {
        if (_45)
        {
            out.colour = float4(plain.xyz * in.shade.xyz, plain.w);
        }
        else
        {
            if (_64)
            {
                out.colour = plain;
            }
            else
            {
                if (_70)
                {
                    out.colour = around * in.shade;
                }
                else
                {
                    if (_78)
                    {
                        out.colour = float4(fast::clamp(around.xyz + ((plain.xyz * around.w) * in.shade.xyz), float3(0.0), float3(1.0)), plain.w);
                    }
                    else
                    {
                        out.colour = float4(mix(plain.xyz * in.shade.xyz, around.xyz, float3(in.shade.w)), _122.materialAlpha);
                    }
                }
            }
        }
    }
    bool _143;
    if (holes)
    {
        _143 = out.colour.w < _138.leastAlpha;
    }
    else
    {
        _143 = holes;
    }
    if (_143)
    {
        discard_fragment();
    }
    float4 _149 = out.colour;
    float3 _151 = _149.xyz + in.gloss;
    out.colour.x = _151.x;
    out.colour.y = _151.y;
    out.colour.z = _151.z;
    return out;
}
)metal";

// model.frag -DSECOND=2
static const char sModelFragmentText2[] = R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

constant int combine_tmp [[function_constant(1)]];
constant int combine = is_function_constant_defined(combine_tmp) ? combine_tmp : 0;
constant bool _35 = (combine == 0);
constant bool _47 = (combine == 1);
constant bool _66 = (combine == 2);
constant bool _72 = (combine == 3);
constant bool _80 = (combine == 4);

struct Values
{
    float4x4 toCamera;
    float4x4 secondTransform;
    float3x3 turnNormal;
    float4 material[4];
    float materialAlpha;
    int numLights;
};

constant bool holes_tmp [[function_constant(0)]];
constant bool holes = is_function_constant_defined(holes_tmp) ? holes_tmp : false;

struct Limit
{
    char _m0_pad[64];
    float leastAlpha;
};

struct main0_out
{
    float4 colour [[color(0)]];
};

struct main0_in
{
    float4 shade [[user(locn0)]];
    float3 gloss [[user(locn1)]];
    float2 place [[user(locn2)]];
    float3 secondPlace [[user(locn3)]];
};

fragment main0_out main0(main0_in in [[stage_in]], constant Values& _124 [[buffer(1)]], constant Limit& _140 [[buffer(0)]], texture2d<float> picture [[texture(0)]], texturecube<float> second [[texture(1)]], sampler pictureSmplr [[sampler(0)]], sampler secondSmplr [[sampler(1)]])
{
    main0_out out = {};
    float4 plain = picture.sample(pictureSmplr, in.place);
    float4 around = second.sample(secondSmplr, in.secondPlace);
    if (_35)
    {
        out.colour = plain * in.shade;
    }
    else
    {
        if (_47)
        {
            out.colour = float4(plain.xyz * in.shade.xyz, plain.w);
        }
        else
        {
            if (_66)
            {
                out.colour = plain;
            }
            else
            {
                if (_72)
                {
                    out.colour = around * in.shade;
                }
                else
                {
                    if (_80)
                    {
                        out.colour = float4(fast::clamp(around.xyz + ((plain.xyz * around.w) * in.shade.xyz), float3(0.0), float3(1.0)), plain.w);
                    }
                    else
                    {
                        out.colour = float4(mix(plain.xyz * in.shade.xyz, around.xyz, float3(in.shade.w)), _124.materialAlpha);
                    }
                }
            }
        }
    }
    bool _145;
    if (holes)
    {
        _145 = out.colour.w < _140.leastAlpha;
    }
    else
    {
        _145 = holes;
    }
    if (_145)
    {
        discard_fragment();
    }
    float4 _151 = out.colour;
    float3 _153 = _151.xyz + in.gloss;
    out.colour.x = _153.x;
    out.colour.y = _153.y;
    out.colour.z = _153.z;
    return out;
}
)metal";

// model.vert -DSECOND=0 -DTERRAIN=1
static const char sTerrainVertexText[] = R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wmissing-braces"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

template<typename T, uint Num>
struct spvUnsafeArray
{
    T elements[Num ? Num : 1];
    
    thread T& operator [] (size_t pos) thread
    {
        return elements[pos];
    }
    constexpr const thread T& operator [] (size_t pos) const thread
    {
        return elements[pos];
    }
    
    device T& operator [] (size_t pos) device
    {
        return elements[pos];
    }
    constexpr const device T& operator [] (size_t pos) const device
    {
        return elements[pos];
    }
    
    constexpr const constant T& operator [] (size_t pos) const constant
    {
        return elements[pos];
    }
    
    threadgroup T& operator [] (size_t pos) threadgroup
    {
        return elements[pos];
    }
    constexpr const threadgroup T& operator [] (size_t pos) const threadgroup
    {
        return elements[pos];
    }
};

struct Place
{
    float4x4 transform;
};

struct Values
{
    float4x4 toCamera;
    float4x4 secondTransform;
    float3x3 turnNormal;
    float4 material[4];
    float materialAlpha;
    int numLights;
};

struct Lights
{
    float4 lights[48];
};

constant bool lit_tmp [[function_constant(0)]];
constant bool lit = is_function_constant_defined(lit_tmp) ? lit_tmp : false;
constant int secondFrom_tmp [[function_constant(1)]];
constant int secondFrom = is_function_constant_defined(secondFrom_tmp) ? secondFrom_tmp : 0;

struct main0_out
{
    float2 place [[user(locn2)]];
    float3 layerShade_0 [[user(locn4)]];
    float3 layerShade_1 [[user(locn5)]];
    float3 layerShade_2 [[user(locn6)]];
    float3 layerShade_3 [[user(locn7)]];
    float4 gl_Position [[position, invariant]];
    float gl_PointSize [[point_size]];
};

struct main0_in
{
    float3 position [[attribute(0)]];
    float3 normal [[attribute(1)]];
    float4 vertexColour [[attribute(2)]];
    float2 vertexPlace [[attribute(3)]];
};

vertex main0_out main0(main0_in in [[stage_in]], constant Place& _19 [[buffer(0)]], constant Values& _54 [[buffer(1)]], constant Lights& _118 [[buffer(2)]])
{
    main0_out out = {};
    spvUnsafeArray<float3, 4> layerShade = {};
    float4 _31 = float4(in.position, 1.0);
    float4 _32 = _19.transform * _31;
    out.gl_Position = _32;
    out.gl_PointSize = 1.0;
    out.place = in.vertexPlace;
    float3 shine = float3(0.0);
    float3 seen = (_54.toCamera * float4(in.position, 1.0)).xyz;
    float3 facing = _54.turnNormal * in.normal;
    float4 surface = mix(_54.material[2], in.vertexColour.zyxw, float4(_54.material[1].w));
    float3 colour = _54.material[0].xyz + (in.vertexColour.zyx * _54.material[0].w);
    for (int i = 0; i < _54.numLights; i++)
    {
        float4 source = _118.lights[i * 6];
        float4 direction = _118.lights[(i * 6) + 1];
        float4 ambient = _118.lights[(i * 6) + 2];
        float4 diffuse = _118.lights[(i * 6) + 3];
        float4 specular = _118.lights[(i * 6) + 4];
        float4 cone = _118.lights[(i * 6) + 5];
        float3 toLight = -direction.xyz;
        float strength = 1.0;
        if (source.w != 0.0)
        {
            toLight = source.xyz - seen;
            float _distance = length(toLight);
            if (_distance > direction.w)
            {
                continue;
            }
            toLight /= float3(_distance);
            strength = 1.0 / (_distance * diffuse.w);
            if (source.w == 2.0)
            {
                float middle = dot(-toLight, direction.xyz);
                if (middle <= cone.y)
                {
                    continue;
                }
                if (middle <= cone.x)
                {
                    strength *= powr((middle - cone.y) / (cone.x - cone.y), cone.z);
                }
            }
        }
        colour += ((_54.material[1].xyz * ambient.xyz) * strength);
        float towards = dot(facing, toLight);
        if (towards > 0.0)
        {
            colour += ((surface.xyz * diffuse.xyz) * (towards * strength));
            float mirrored = dot(facing, fast::normalize(toLight - fast::normalize(seen)));
            if ((_54.material[3].w != 0.0) && (mirrored > 0.0))
            {
                shine += ((_54.material[3].xyz * specular.xyz) * (powr(mirrored, _54.material[3].w) * strength));
            }
        }
    }
    for (int i_1 = 0; i_1 < 4; i_1++)
    {
        layerShade[i_1] = fast::clamp(colour * in.vertexColour[i_1], float3(0.0), float3(1.0));
    }
    out.layerShade_0 = layerShade[0];
    out.layerShade_1 = layerShade[1];
    out.layerShade_2 = layerShade[2];
    out.layerShade_3 = layerShade[3];
    return out;
}
)metal";

// terrain.frag
static const char sTerrainFragmentText[] = R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wmissing-braces"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

template<typename T, uint Num>
struct spvUnsafeArray
{
    T elements[Num ? Num : 1];
    
    thread T& operator [] (size_t pos) thread
    {
        return elements[pos];
    }
    constexpr const thread T& operator [] (size_t pos) const thread
    {
        return elements[pos];
    }
    
    device T& operator [] (size_t pos) device
    {
        return elements[pos];
    }
    constexpr const device T& operator [] (size_t pos) const device
    {
        return elements[pos];
    }
    
    constexpr const constant T& operator [] (size_t pos) const constant
    {
        return elements[pos];
    }
    
    threadgroup T& operator [] (size_t pos) threadgroup
    {
        return elements[pos];
    }
    constexpr const threadgroup T& operator [] (size_t pos) const threadgroup
    {
        return elements[pos];
    }
};

constant int layers_tmp [[function_constant(1)]];
constant int layers = is_function_constant_defined(layers_tmp) ? layers_tmp : 1;
constant bool _41 = (layers > 1);
constant bool _66 = (layers > 2);
constant bool _87 = (layers > 3);

struct main0_out
{
    float4 colour [[color(0)]];
};

struct main0_in
{
    float2 place [[user(locn2)]];
    float3 layerShade_0 [[user(locn4)]];
    float3 layerShade_1 [[user(locn5)]];
    float3 layerShade_2 [[user(locn6)]];
    float3 layerShade_3 [[user(locn7)]];
};

fragment main0_out main0(main0_in in [[stage_in]], texture2d<float> picture0 [[texture(0)]], texture2d<float> picture1 [[texture(1)]], texture2d<float> picture2 [[texture(2)]], texture2d<float> picture3 [[texture(3)]], sampler picture0Smplr [[sampler(0)]], sampler picture1Smplr [[sampler(1)]], sampler picture2Smplr [[sampler(2)]], sampler picture3Smplr [[sampler(3)]])
{
    main0_out out = {};
    spvUnsafeArray<float3, 4> layerShade = {};
    layerShade[0] = in.layerShade_0;
    layerShade[1] = in.layerShade_1;
    layerShade[2] = in.layerShade_2;
    layerShade[3] = in.layerShade_3;
    out.colour = float4(picture0.sample(picture0Smplr, in.place).xyz * layerShade[0], 1.0);
    if (_41)
    {
        float4 _52 = out.colour;
        float3 _54 = _52.xyz + (picture1.sample(picture1Smplr, in.place).xyz * layerShade[1]);
        out.colour.x = _54.x;
        out.colour.y = _54.y;
        out.colour.z = _54.z;
    }
    if (_66)
    {
        float4 _77 = out.colour;
        float3 _79 = _77.xyz + (picture2.sample(picture2Smplr, in.place).xyz * layerShade[2]);
        out.colour.x = _79.x;
        out.colour.y = _79.y;
        out.colour.z = _79.z;
    }
    if (_87)
    {
        float4 _98 = out.colour;
        float3 _100 = _98.xyz + (picture3.sample(picture3Smplr, in.place).xyz * layerShade[3]);
        out.colour.x = _100.x;
        out.colour.y = _100.y;
        out.colour.z = _100.z;
    }
    return out;
}
)metal";

// volume.vert
static const char sVolumeVertexText[] = R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Values
{
    float4x4 transform;
};

struct main0_out
{
    float4 gl_Position [[position, invariant]];
};

struct main0_in
{
    float3 position [[attribute(0)]];
};

vertex main0_out main0(main0_in in [[stage_in]], constant Values& _19 [[buffer(0)]])
{
    main0_out out = {};
    float4 _31 = float4(in.position, 1.0);
    float4 _32 = _19.transform * _31;
    out.gl_Position = _32;
    return out;
}
)metal";

// model.vert -DSECOND=0 -DTERRAIN=0 -DBUMPS=1
static const char sModelBumpsVertexText[] = R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Place
{
    float4x4 transform;
};

constant bool lit_tmp [[function_constant(0)]];
constant bool lit = is_function_constant_defined(lit_tmp) ? lit_tmp : false;
constant bool _55 = (!lit);

struct Values
{
    float4x4 toCamera;
    float4x4 secondTransform;
    float3x3 turnNormal;
    float4 material[4];
    float materialAlpha;
    int numLights;
};

struct Lights
{
    float4 lights[48];
};

constant int secondFrom_tmp [[function_constant(1)]];
constant int secondFrom = is_function_constant_defined(secondFrom_tmp) ? secondFrom_tmp : 0;

struct main0_out
{
    float4 shade [[user(locn0)]];
    float3 gloss [[user(locn1)]];
    float2 place [[user(locn2)]];
    float4 weights [[user(locn3)]];
    float3 sunlit [[user(locn4)]];
    float3 across [[user(locn5)]];
    float3 there [[user(locn6)]];
    float3 toSun [[user(locn7)]];
    float4 gl_Position [[position, invariant]];
    float gl_PointSize [[point_size]];
};

struct main0_in
{
    float3 position [[attribute(0)]];
    float3 normal [[attribute(1)]];
    float4 vertexColour [[attribute(2)]];
    float2 vertexPlace [[attribute(3)]];
};

vertex main0_out main0(main0_in in [[stage_in]], constant Place& _19 [[buffer(0)]], constant Values& _69 [[buffer(1)]], constant Lights& _130 [[buffer(2)]])
{
    main0_out out = {};
    float4 _31 = float4(in.position, 1.0);
    float4 _32 = _19.transform * _31;
    out.gl_Position = _32;
    out.gl_PointSize = 1.0;
    out.place = in.vertexPlace;
    out.gloss = float3(0.0);
    out.shade = in.vertexColour.zyxw;
    if (_55)
    {
        return out;
    }
    out.toSun = float3(0.0);
    out.sunlit = float3(0.0);
    float3 shine = float3(0.0);
    float3 seen = (_69.toCamera * float4(in.position, 1.0)).xyz;
    float3 facing = _69.turnNormal * in.normal;
    float4 surface = mix(_69.material[2], in.vertexColour.zyxw, float4(_69.material[1].w));
    float3 colour = _69.material[0].xyz + (in.vertexColour.zyx * _69.material[0].w);
    for (int i = 0; i < _69.numLights; i++)
    {
        float4 source = _130.lights[i * 6];
        float4 direction = _130.lights[(i * 6) + 1];
        float4 ambient = _130.lights[(i * 6) + 2];
        float4 diffuse = _130.lights[(i * 6) + 3];
        float4 specular = _130.lights[(i * 6) + 4];
        float4 cone = _130.lights[(i * 6) + 5];
        float3 toLight = -direction.xyz;
        float strength = 1.0;
        if (source.w != 0.0)
        {
            toLight = source.xyz - seen;
            float _distance = length(toLight);
            if (_distance > direction.w)
            {
                continue;
            }
            toLight /= float3(_distance);
            strength = 1.0 / (_distance * diffuse.w);
            if (source.w == 2.0)
            {
                float middle = dot(-toLight, direction.xyz);
                if (middle <= cone.y)
                {
                    continue;
                }
                if (middle <= cone.x)
                {
                    strength *= powr((middle - cone.y) / (cone.x - cone.y), cone.z);
                }
            }
        }
        colour += ((_69.material[1].xyz * ambient.xyz) * strength);
        float towards = dot(facing, toLight);
        bool _261 = source.w == 0.0;
        bool _268;
        if (_261)
        {
            _268 = all(out.toSun == float3(0.0));
        }
        else
        {
            _268 = _261;
        }
        bool isSun = _268;
        if (isSun)
        {
            out.toSun = toLight;
            out.sunlit = surface.xyz * diffuse.xyz;
        }
        if (towards > 0.0)
        {
            if (!isSun)
            {
                colour += ((surface.xyz * diffuse.xyz) * (towards * strength));
            }
            float mirrored = dot(facing, fast::normalize(toLight - fast::normalize(seen)));
            if ((_69.material[3].w != 0.0) && (mirrored > 0.0))
            {
                shine += ((_69.material[3].xyz * specular.xyz) * (powr(mirrored, _69.material[3].w) * strength));
            }
        }
    }
    out.shade = float4(colour, fast::clamp(surface.w, 0.0, 1.0));
    out.gloss = fast::clamp(shine, float3(0.0), float3(1.0));
    out.weights = in.vertexColour;
    out.across = facing;
    out.there = seen;
    return out;
}
)metal";

// relief.frag -DTERRAIN=0
static const char sModelBumpsFragmentText[] = R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Values
{
    float4x4 toCamera;
    float4x4 relief;
};

constant bool holes_tmp [[function_constant(0)]];
constant bool holes = is_function_constant_defined(holes_tmp) ? holes_tmp : false;

struct Limit
{
    char _m0_pad[64];
    float leastAlpha;
};

constant int layers_tmp [[function_constant(1)]];
constant int layers = is_function_constant_defined(layers_tmp) ? layers_tmp : 1;

struct main0_out
{
    float4 colour [[color(0)]];
};

struct main0_in
{
    float4 shade [[user(locn0)]];
    float3 gloss [[user(locn1)]];
    float2 place [[user(locn2)]];
    float3 sunlit [[user(locn4)]];
    float3 across [[user(locn5)]];
    float3 there [[user(locn6)]];
    float3 toSun [[user(locn7), flat]];
};

static inline __attribute__((always_inline))
float GetHeight(texture2d<float> from, sampler fromSmplr, thread const float2& at, thread const float2& right, thread const float2& down)
{
    return dot(from.sample(fromSmplr, at, gradient2d(right, down)).xyz, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
}

static inline __attribute__((always_inline))
float GetGround(thread const float2& at, thread const float2& right, thread const float2& down, texture2d<float> picture, sampler pictureSmplr, constant Values& _51)
{
    float2 param = at;
    float2 param_1 = right;
    float2 param_2 = down;
    return GetHeight(picture, pictureSmplr, param, param_1, param_2) * _51.relief[0].x;
}

fragment main0_out main0(main0_in in [[stage_in]], constant Values& _51 [[buffer(1)]], constant Limit& _408 [[buffer(0)]], texture2d<float> picture [[texture(0)]], texture2d<float> picture1 [[texture(1)]], sampler pictureSmplr [[sampler(0)]], sampler picture1Smplr [[sampler(1)]])
{
    main0_out out = {};
    float2 right = dfdx(in.place);
    float2 down = dfdy(in.place);
    float2 at = in.place;
    float2 size = float2(int2(picture.get_width(), picture.get_height()));
    float3 x = dfdx(in.there);
    float3 y = dfdy(in.there);
    float away = fast::max(length(right * size), length(down * size));
    float fade = fast::clamp(1.5 - (away * 0.4000000059604644775390625), 0.0, 1.0);
    float strong = length(in.across);
    float3 _116;
    if (strong > 0.0)
    {
        _116 = in.across / float3(strong);
    }
    else
    {
        _116 = float3(0.0);
    }
    float3 normal = _116;
    if ((fade > 0.0) && (strong > 0.0))
    {
        float3 off = fast::normalize(cross(x, y) + float3(0.0, 9.9999999600419720025001879548654e-13, 0.0));
        if (dot(off, in.there) > 0.0)
        {
            off = -off;
        }
        float3 a = cross(y, off);
        float3 b = cross(off, x);
        float whole = dot(x, a);
        whole = (abs(whole) < 9.9999999600419720025001879548654e-13) ? 9.9999999600419720025001879548654e-13 : whole;
        float3 u = ((a * right.x) + (b * down.x)) / float3(whole);
        float3 v = ((a * right.y) + (b * down.y)) / float3(whole);
        u /= float3(fast::max(length(u), 9.9999999392252902907785028219223e-09));
        v /= float3(fast::max(length(v), 9.9999999392252902907785028219223e-09));
        float wide = fast::max(4.0 / fast::max(away, 0.001000000047497451305389404296875), 1.0);
        float2 param = in.place;
        float2 param_1 = right * wide;
        float2 param_2 = down * wide;
        float2 param_3 = in.place;
        float2 param_4 = float2(1.0, 0.0);
        float2 param_5 = float2(0.0, 1.0);
        float higher = GetGround(param, param_1, param_2, picture, pictureSmplr, _51) - GetGround(param_3, param_4, param_5, picture, pictureSmplr, _51);
        float3 toEye = -fast::normalize(in.there);
        float2 way = (float2(dot(u, toEye), dot(v, toEye)) / float2(fast::max(dot(off, toEye), 0.300000011920928955078125))) * (higher * 10.0);
        at -= (((way * fast::min(1.0, 6.0 / fast::max(length(way), 9.9999999747524270787835121154785e-07))) / size) * fade);
        float2 slope;
        if (_51.relief[1].x != 0.0)
        {
            float3 n = (picture1.sample(picture1Smplr, at, gradient2d(right, down)).xyz * 2.0) - float3(1.0);
            slope = (float2(n.x, -n.y) / float2(fast::max(n.z, 0.20000000298023223876953125))) * 0.4000000059604644775390625;
        }
        else
        {
            float apart = fast::max(away, 1.0);
            float2 param_6 = at;
            float2 param_7 = right;
            float2 param_8 = down;
            float here = GetGround(param_6, param_7, param_8, picture, pictureSmplr, _51);
            float2 param_9 = at + float2(apart / size.x, 0.0);
            float2 param_10 = right;
            float2 param_11 = down;
            float2 param_12 = at + float2(0.0, apart / size.y);
            float2 param_13 = right;
            float2 param_14 = down;
            slope = (float2(GetGround(param_9, param_10, param_11, picture, pictureSmplr, _51) - here, GetGround(param_12, param_13, param_14, picture, pictureSmplr, _51) - here) / float2(apart)) * 10.0;
        }
        normal = fast::normalize(normal - (((u * slope.x) + (v * slope.y)) * fade));
    }
    float3 light = in.shade.xyz + (in.sunlit * (fast::max(dot(normal, in.toSun), 0.0) * strong));
    out.colour = picture.sample(pictureSmplr, at, gradient2d(right, down)) * float4(fast::clamp(light, float3(0.0), float3(1.0)), in.shade.w);
    bool _413;
    if (holes)
    {
        _413 = out.colour.w < _408.leastAlpha;
    }
    else
    {
        _413 = holes;
    }
    if (_413)
    {
        discard_fragment();
    }
    float4 _419 = out.colour;
    float3 _421 = _419.xyz + in.gloss;
    out.colour.x = _421.x;
    out.colour.y = _421.y;
    out.colour.z = _421.z;
    return out;
}
)metal";

// model.vert -DSECOND=0 -DTERRAIN=1 -DBUMPS=1
static const char sTerrainBumpsVertexText[] = R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Place
{
    float4x4 transform;
};

struct Values
{
    float4x4 toCamera;
    float4x4 secondTransform;
    float3x3 turnNormal;
    float4 material[4];
    float materialAlpha;
    int numLights;
};

struct Lights
{
    float4 lights[48];
};

constant bool lit_tmp [[function_constant(0)]];
constant bool lit = is_function_constant_defined(lit_tmp) ? lit_tmp : false;
constant int secondFrom_tmp [[function_constant(1)]];
constant int secondFrom = is_function_constant_defined(secondFrom_tmp) ? secondFrom_tmp : 0;

struct main0_out
{
    float4 shade [[user(locn0)]];
    float3 gloss [[user(locn1)]];
    float2 place [[user(locn2)]];
    float4 weights [[user(locn3)]];
    float3 sunlit [[user(locn4)]];
    float3 across [[user(locn5)]];
    float3 there [[user(locn6)]];
    float3 toSun [[user(locn7)]];
    float4 gl_Position [[position, invariant]];
    float gl_PointSize [[point_size]];
};

struct main0_in
{
    float3 position [[attribute(0)]];
    float3 normal [[attribute(1)]];
    float4 vertexColour [[attribute(2)]];
    float2 vertexPlace [[attribute(3)]];
};

vertex main0_out main0(main0_in in [[stage_in]], constant Place& _19 [[buffer(0)]], constant Values& _57 [[buffer(1)]], constant Lights& _121 [[buffer(2)]])
{
    main0_out out = {};
    float4 _31 = float4(in.position, 1.0);
    float4 _32 = _19.transform * _31;
    out.gl_Position = _32;
    out.gl_PointSize = 1.0;
    out.place = in.vertexPlace;
    out.toSun = float3(0.0);
    out.sunlit = float3(0.0);
    float3 shine = float3(0.0);
    float3 seen = (_57.toCamera * float4(in.position, 1.0)).xyz;
    float3 facing = _57.turnNormal * in.normal;
    float4 surface = mix(_57.material[2], in.vertexColour.zyxw, float4(_57.material[1].w));
    float3 colour = _57.material[0].xyz + (in.vertexColour.zyx * _57.material[0].w);
    for (int i = 0; i < _57.numLights; i++)
    {
        float4 source = _121.lights[i * 6];
        float4 direction = _121.lights[(i * 6) + 1];
        float4 ambient = _121.lights[(i * 6) + 2];
        float4 diffuse = _121.lights[(i * 6) + 3];
        float4 specular = _121.lights[(i * 6) + 4];
        float4 cone = _121.lights[(i * 6) + 5];
        float3 toLight = -direction.xyz;
        float strength = 1.0;
        if (source.w != 0.0)
        {
            toLight = source.xyz - seen;
            float _distance = length(toLight);
            if (_distance > direction.w)
            {
                continue;
            }
            toLight /= float3(_distance);
            strength = 1.0 / (_distance * diffuse.w);
            if (source.w == 2.0)
            {
                float middle = dot(-toLight, direction.xyz);
                if (middle <= cone.y)
                {
                    continue;
                }
                if (middle <= cone.x)
                {
                    strength *= powr((middle - cone.y) / (cone.x - cone.y), cone.z);
                }
            }
        }
        colour += ((_57.material[1].xyz * ambient.xyz) * strength);
        float towards = dot(facing, toLight);
        bool _252 = source.w == 0.0;
        bool _259;
        if (_252)
        {
            _259 = all(out.toSun == float3(0.0));
        }
        else
        {
            _259 = _252;
        }
        bool isSun = _259;
        if (isSun)
        {
            out.toSun = toLight;
            out.sunlit = surface.xyz * diffuse.xyz;
        }
        if (towards > 0.0)
        {
            if (!isSun)
            {
                colour += ((surface.xyz * diffuse.xyz) * (towards * strength));
            }
            float mirrored = dot(facing, fast::normalize(toLight - fast::normalize(seen)));
            if ((_57.material[3].w != 0.0) && (mirrored > 0.0))
            {
                shine += ((_57.material[3].xyz * specular.xyz) * (powr(mirrored, _57.material[3].w) * strength));
            }
        }
    }
    out.shade = float4(colour, fast::clamp(surface.w, 0.0, 1.0));
    out.gloss = fast::clamp(shine, float3(0.0), float3(1.0));
    out.weights = in.vertexColour;
    out.across = facing;
    out.there = seen;
    return out;
}
)metal";

// relief.frag -DTERRAIN=1
static const char sTerrainBumpsFragmentText[] = R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Values
{
    float4x4 toCamera;
    float4x4 relief;
};

constant int layers_tmp [[function_constant(1)]];
constant int layers = is_function_constant_defined(layers_tmp) ? layers_tmp : 1;
constant bool _81 = (layers > 1);
constant bool _105 = (layers > 2);
constant bool _129 = (layers > 3);
constant bool _456 = (layers > 1);
constant bool _483 = (layers > 2);
constant bool _509 = (layers > 3);
constant bool holes_tmp [[function_constant(0)]];
constant bool holes = is_function_constant_defined(holes_tmp) ? holes_tmp : false;

struct Limit
{
    float leastAlpha;
};

struct main0_out
{
    float4 colour [[color(0)]];
};

struct main0_in
{
    float4 shade [[user(locn0)]];
    float2 place [[user(locn2)]];
    float4 weights [[user(locn3)]];
    float3 sunlit [[user(locn4)]];
    float3 across [[user(locn5)]];
    float3 there [[user(locn6)]];
    float3 toSun [[user(locn7), flat]];
};

static inline __attribute__((always_inline))
float GetHeight(texture2d<float> from, sampler fromSmplr, thread const float2& at, thread const float2& right, thread const float2& down)
{
    return dot(from.sample(fromSmplr, at, gradient2d(right, down)).xyz, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875));
}

static inline __attribute__((always_inline))
float GetGround(thread const float2& at, thread const float2& right, thread const float2& down, constant Values& _45, thread float4& weights, texture2d<float> picture, sampler pictureSmplr, texture2d<float> picture1, sampler picture1Smplr, texture2d<float> picture2, sampler picture2Smplr, texture2d<float> picture3, sampler picture3Smplr)
{
    float4 high = _45.relief[0] * weights;
    float sum = 0.0;
    if (high.x > 0.0)
    {
        float2 param = at;
        float2 param_1 = right;
        float2 param_2 = down;
        sum += (GetHeight(picture, pictureSmplr, param, param_1, param_2) * high.x);
    }
    bool _88;
    if (_81)
    {
        _88 = high.y > 0.0;
    }
    else
    {
        _88 = _81;
    }
    if (_88)
    {
        float2 param_3 = at;
        float2 param_4 = right;
        float2 param_5 = down;
        sum += (GetHeight(picture1, picture1Smplr, param_3, param_4, param_5) * high.y);
    }
    bool _112;
    if (_105)
    {
        _112 = high.z > 0.0;
    }
    else
    {
        _112 = _105;
    }
    if (_112)
    {
        float2 param_6 = at;
        float2 param_7 = right;
        float2 param_8 = down;
        sum += (GetHeight(picture2, picture2Smplr, param_6, param_7, param_8) * high.z);
    }
    bool _136;
    if (_129)
    {
        _136 = high.w > 0.0;
    }
    else
    {
        _136 = _129;
    }
    if (_136)
    {
        float2 param_9 = at;
        float2 param_10 = right;
        float2 param_11 = down;
        sum += (GetHeight(picture3, picture3Smplr, param_9, param_10, param_11) * high.w);
    }
    return sum;
}

fragment main0_out main0(main0_in in [[stage_in]], constant Values& _45 [[buffer(1)]], texture2d<float> picture [[texture(0)]], texture2d<float> picture1 [[texture(1)]], texture2d<float> picture2 [[texture(2)]], texture2d<float> picture3 [[texture(3)]], sampler pictureSmplr [[sampler(0)]], sampler picture1Smplr [[sampler(1)]], sampler picture2Smplr [[sampler(2)]], sampler picture3Smplr [[sampler(3)]])
{
    main0_out out = {};
    float2 right = dfdx(in.place);
    float2 down = dfdy(in.place);
    float2 at = in.place;
    float2 size = float2(int2(picture.get_width(), picture.get_height()));
    float3 x = dfdx(in.there);
    float3 y = dfdy(in.there);
    float away = fast::max(length(right * size), length(down * size));
    float fade = fast::clamp(1.5 - (away * 0.4000000059604644775390625), 0.0, 1.0);
    float strong = length(in.across);
    float3 _205;
    if (strong > 0.0)
    {
        _205 = in.across / float3(strong);
    }
    else
    {
        _205 = float3(0.0);
    }
    float3 normal = _205;
    if ((fade > 0.0) && (strong > 0.0))
    {
        float3 off = fast::normalize(cross(x, y) + float3(0.0, 9.9999999600419720025001879548654e-13, 0.0));
        if (dot(off, in.there) > 0.0)
        {
            off = -off;
        }
        float3 a = cross(y, off);
        float3 b = cross(off, x);
        float whole = dot(x, a);
        whole = (abs(whole) < 9.9999999600419720025001879548654e-13) ? 9.9999999600419720025001879548654e-13 : whole;
        float3 u = ((a * right.x) + (b * down.x)) / float3(whole);
        float3 v = ((a * right.y) + (b * down.y)) / float3(whole);
        u /= float3(fast::max(length(u), 9.9999999392252902907785028219223e-09));
        v /= float3(fast::max(length(v), 9.9999999392252902907785028219223e-09));
        float wide = fast::max(4.0 / fast::max(away, 0.001000000047497451305389404296875), 1.0);
        float2 param = in.place;
        float2 param_1 = right * wide;
        float2 param_2 = down * wide;
        float2 param_3 = in.place;
        float2 param_4 = float2(1.0, 0.0);
        float2 param_5 = float2(0.0, 1.0);
        float higher = GetGround(param, param_1, param_2, _45, in.weights, picture, pictureSmplr, picture1, picture1Smplr, picture2, picture2Smplr, picture3, picture3Smplr) - GetGround(param_3, param_4, param_5, _45, in.weights, picture, pictureSmplr, picture1, picture1Smplr, picture2, picture2Smplr, picture3, picture3Smplr);
        float3 toEye = -fast::normalize(in.there);
        float2 way = (float2(dot(u, toEye), dot(v, toEye)) / float2(fast::max(dot(off, toEye), 0.300000011920928955078125))) * (higher * 10.0);
        at -= (((way * fast::min(1.0, 6.0 / fast::max(length(way), 9.9999999747524270787835121154785e-07))) / size) * fade);
        float apart = fast::max(away, 1.0);
        float2 param_6 = at;
        float2 param_7 = right;
        float2 param_8 = down;
        float here = GetGround(param_6, param_7, param_8, _45, in.weights, picture, pictureSmplr, picture1, picture1Smplr, picture2, picture2Smplr, picture3, picture3Smplr);
        float2 param_9 = at + float2(apart / size.x, 0.0);
        float2 param_10 = right;
        float2 param_11 = down;
        float2 param_12 = at + float2(0.0, apart / size.y);
        float2 param_13 = right;
        float2 param_14 = down;
        float2 slope = (float2(GetGround(param_9, param_10, param_11, _45, in.weights, picture, pictureSmplr, picture1, picture1Smplr, picture2, picture2Smplr, picture3, picture3Smplr) - here, GetGround(param_12, param_13, param_14, _45, in.weights, picture, pictureSmplr, picture1, picture1Smplr, picture2, picture2Smplr, picture3, picture3Smplr) - here) / float2(apart)) * 10.0;
        normal = fast::normalize(normal - (((u * slope.x) + (v * slope.y)) * fade));
    }
    float3 light = in.shade.xyz + (in.sunlit * (fast::max(dot(normal, in.toSun), 0.0) * strong));
    out.colour = float4(picture.sample(pictureSmplr, at, gradient2d(right, down)).xyz * fast::clamp(light * in.weights.x, float3(0.0), float3(1.0)), 1.0);
    if (_456)
    {
        float4 _473 = out.colour;
        float3 _475 = _473.xyz + (picture1.sample(picture1Smplr, at, gradient2d(right, down)).xyz * fast::clamp(light * in.weights.y, float3(0.0), float3(1.0)));
        out.colour.x = _475.x;
        out.colour.y = _475.y;
        out.colour.z = _475.z;
    }
    if (_483)
    {
        float4 _500 = out.colour;
        float3 _502 = _500.xyz + (picture2.sample(picture2Smplr, at, gradient2d(right, down)).xyz * fast::clamp(light * in.weights.z, float3(0.0), float3(1.0)));
        out.colour.x = _502.x;
        out.colour.y = _502.y;
        out.colour.z = _502.z;
    }
    if (_509)
    {
        float4 _526 = out.colour;
        float3 _528 = _526.xyz + (picture3.sample(picture3Smplr, at, gradient2d(right, down)).xyz * fast::clamp(light * in.weights.w, float3(0.0), float3(1.0)));
        out.colour.x = _528.x;
        out.colour.y = _528.y;
        out.colour.z = _528.z;
    }
    return out;
}
)metal";
