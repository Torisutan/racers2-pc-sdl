// Made by tools/shaders.py from the shaders in this folder. Do not change it by hand.
// checksum: 87801b7bfd96420947ce77b8c4e51c918ffaa8772f097611e190cb319f25d655
enum { METAL_PICTURES = 24, METAL_SHADOW_MAP = 48, METAL_COMPARE = 11 };
enum eMetalTable { METAL_CAMERAS = 1, METAL_OBJECTS = 2, METAL_MATERIALS = 3, METAL_LIGHTS = 4, METAL_POINTS = 5, METAL_TILES = 6, METAL_MOVES = 7, METAL_MOVEMENTS = 8, METAL_EXPOSURES = 9, METAL_OLD_POINTS = 10 };

// object.vert -DTERRAIN=0 -DONLY_DEPTH=0
static const char *const sObjectVertexText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wmissing-braces"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float3 packed_float4x3[4];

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

struct sObject
{
float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct sMaterial
{
float4 glow;
float4 ambient;
float4 diffuse;
float4 specular;
float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
spvUnsafeArray<uint, 4> layers;
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
float4 polishes;
float4 clears;
float4 heights;
uint bumpPicture;
};

struct sLit
{
float3 light;
float3 around;
float3 sun;
float3 shine;
float faces;
float3 lamps;
float3 lamp;
};

struct Points
{
uint2 slot;
};

struct sLight
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct BoundLights
{
sLight _all[1];
};

constant bool probed_tmp [[function_constant(15)]];
constant bool probed = is_function_constant_defined(probed_tmp) ? probed_tmp : false;
constant bool _328 = (!probed);
constant bool _528 = (!probed);
constant bool _896 = (!probed);

struct BoundPoints
{
uint _all[1];
};

struct sCamera
{
float4x4 toPicture;
packed_float4x3 view;
packed_float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
packed_float3 sky[4];
packed_float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
packed_float2 smallStart;
packed_float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

struct BoundCameras
{
sCamera _all[1];
};

constant int effect_tmp [[function_constant(13)]];
constant int effect = is_function_constant_defined(effect_tmp) ? effect_tmp : 0;
constant bool _1187 = (effect != 3);

struct sObject_1
{
packed_float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct BoundObjects
{
sObject_1 _all[1];
};

struct sMaterial_1
{
packed_float4 glow;
packed_float4 ambient;
packed_float4 diffuse;
packed_float4 specular;
packed_float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
uint layers[4];
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
packed_float4 polishes;
packed_float4 clears;
packed_float4 heights;
uint bumpPicture;
};

struct BoundMaterials
{
sMaterial_1 _all[1];
};

struct sCamera_1
{
float4x4 toPicture;
float4x3 view;
float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
spvUnsafeArray<float3, 4> sky;
float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
float2 smallStart;
float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

constant bool _1434 = (effect == 1);
constant bool _1436 = (effect == 3);
constant bool onScreen_tmp [[function_constant(1)]];
constant bool onScreen = is_function_constant_defined(onScreen_tmp) ? onScreen_tmp : false;
constant bool _1531 = (!onScreen);
constant bool _1736 = (effect != 0);
constant bool _1739 = (effect != 2);
constant bool _1740 = (effect != 4);
constant bool _1741 = (_1739 && _1740);
constant bool _1756 = (!onScreen);
constant bool shines_tmp [[function_constant(2)]];
constant bool shines = is_function_constant_defined(shines_tmp) ? shines_tmp : false;
constant bool byLamp_tmp [[function_constant(4)]];
constant bool byLamp = is_function_constant_defined(byLamp_tmp) ? byLamp_tmp : false;

struct sLight_1
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct sMovement
{
float4x4 toPicture;
float4x4 toBefore;
float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int halved_tmp [[function_constant(16)]];
constant int halved = is_function_constant_defined(halved_tmp) ? halved_tmp : 0;
constant bool oneHalved_tmp [[function_constant(17)]];
constant bool oneHalved = is_function_constant_defined(oneHalved_tmp) ? oneHalved_tmp : false;

struct sTile
{
float4x3 toTile;
float4 away;
float2 corner;
float size;
float edge;
float pixel;
float depth;
};

struct BoundTiles
{
sTile _all[1];
};

struct sMove
{
float4x3 world;
uint2 points;
uint isNew;
};

struct BoundMoves
{
sMove _all[1];
};

struct Places
{
uint2 cameras;
uint2 objects;
uint2 materials;
uint2 lights;
uint2 shadows;
uint2 moves;
uint2 movements;
uint lastObject;
uint lastMaterial;
uint tile;
};

struct main0_out
{
float4 shade [[user(locn0)]];
float3 gloss [[user(locn1)]];
float2 place [[user(locn2)]];
float3 secondPlace [[user(locn3)]];
uint number [[user(locn4)]];
float3 facing [[user(locn5)]];
float3 seen [[user(locn6)]];
uint material [[user(locn8)]];
uint isLit [[user(locn9)]];
float open [[user(locn10)]];
float3 sun [[user(locn11)]];
float4 lamp [[user(locn12)]];
float4 haze [[user(locn13)]];
float3 toSun [[user(locn14)]];
float3 skyAlways [[user(locn15)]];
float3 skyX [[user(locn16)]];
float3 skyY [[user(locn17)]];
float3 skyZ [[user(locn18)]];
float4 gl_Position [[position, invariant]];
float gl_PointSize [[point_size]];
};

static inline __attribute__((always_inline))
float3 ReadVector(thread const Points& points, thread const uint& at, const device BoundPoints& boundPoints)
{
return as_type<float3>(uint3(boundPoints._all[at], boundPoints._all[at + 1u], boundPoints._all[at + 2u]));
}

static inline __attribute__((always_inline))
float GetOpen(thread const uint& sun, thread const float3& painted)
{
float _281;
if ((sun == 0u) || (sun == 3u))
{
_281 = 1.0;
}
else
{
float _287;
if (sun == 2u)
{
_287 = 0.0;
}
else
{
_287 = mix(0.3499999940395355224609375, 1.0, smoothstep(0.0, 0.5, fast::max(painted.x, fast::max(painted.y, painted.z))));
}
_281 = _287;
}
return _281;
}

static inline __attribute__((always_inline))
float4 GetHaze(thread const uint& kind, thread const float3& way, thread const float& thick, thread const float3& horizon, thread const float& open)
{
if (kind == 0u)
{
return float4(0.0, 0.0, 0.0, 1.0);
}
float left = 1.0 / (1.0 + ((((dot(way, way) * thick) * thick) * open) / (1.0 + (fast::max(way.y, 0.0) / 500.0))));
float3 _995;
if (kind == 1u)
{
_995 = horizon;
}
else
{
_995 = float3(float(kind == 4u));
}
return float4(_995 * (1.0 - left), left);
}

static inline __attribute__((always_inline))
float3 FindPlace(thread const sObject& object, thread const float3& pixel, const device BoundCameras& boundCameras)
{
float2 nearness = boundCameras._all[object.normal].nearness;
float4x3 back = float4x3(float3(boundCameras._all[object.camera].view[0]), float3(boundCameras._all[object.camera].view[1]), float3(boundCameras._all[object.camera].view[2]), float3(boundCameras._all[object.camera].view[3]));
return float3(boundCameras._all[object.normal].eye) + (((back[0] + (back[1] * pixel.x)) + (back[2] * pixel.y)) / float3((nearness.x * pixel.z) + nearness.y));
}

static inline __attribute__((always_inline))
bool Meet(thread const uint& light, thread const float3& seen, thread float3& toLight, thread float& strength, const device BoundLights& boundLights)
{
toLight = -boundLights._all[light].direction.xyz;
strength = 1.0;
if (((device float*)&boundLights._all[light].position)[3u] == 0.0)
{
return true;
}
toLight = boundLights._all[light].position.xyz - seen;
float squared = fast::max(dot(toLight, toLight), 9.9999999392252902907785028219223e-09);
float most = ((device float*)&boundLights._all[light].direction)[3u] * ((device float*)&boundLights._all[light].direction)[3u];
if (squared > most)
{
return false;
}
float _distance = sqrt(squared);
float far = squared / most;
float fade = 1.0 - (far * far);
toLight /= float3(_distance);
strength = (fade * fade) / (_distance * ((device float*)&boundLights._all[light].diffuse)[3u]);
if (((device float*)&boundLights._all[light].position)[3u] == 2.0)
{
float middle = dot(-toLight, boundLights._all[light].direction.xyz);
if (middle <= ((device float*)&boundLights._all[light].cone)[1u])
{
return false;
}
if (middle <= ((device float*)&boundLights._all[light].cone)[0u])
{
strength *= powr((middle - ((device float*)&boundLights._all[light].cone)[1u]) / (((device float*)&boundLights._all[light].cone)[0u] - ((device float*)&boundLights._all[light].cone)[1u]), ((device float*)&boundLights._all[light].cone)[2u]);
}
}
return true;
}

static inline __attribute__((always_inline))
float3 ToLight(thread const float3& seen)
{
return seen * ((seen * ((seen * 0.305306017398834228515625) + float3(0.6821711063385009765625))) + float3(0.01252287812530994415283203125));
}

static inline __attribute__((always_inline))
float3 GetSky(thread const float3& always, thread const float3& x, thread const float3& y, thread const float3& z, thread const float3& facing, thread const float& open)
{
float size = length(facing);
if (size == 0.0)
{
return float3(1.0);
}
return mix(float3(1.0), fast::clamp(always + ((((x * facing.x) + (y * facing.y)) + (z * facing.z)) / float3(size)), float3(0.20000000298023223876953125), float3(2.0)), float3(open));
}

static inline __attribute__((always_inline))
void LightParticle(thread const sObject& object, thread const sMaterial& surface, const device BoundLights& boundLights, const device BoundPoints& boundPoints, const device BoundCameras& boundCameras, thread uint& gl_VertexIndex, thread float3& seen, thread float& open, thread float4& haze, thread float3& gloss, thread float3& sun, thread float4& shade)
{
Points points = Points{ uint2(0u) };
uint first = (uint(int(gl_VertexIndex)) / 6u) * 6u;
Points param = points;
uint param_1 = (first * object.size) + object.position;
sObject param_2 = object;
float3 param_3 = ReadVector(param, param_1, boundPoints);
float3 corner = FindPlace(param_2, param_3, boundCameras);
Points param_4 = points;
uint param_5 = ((first + 5u) * object.size) + object.position;
sObject param_6 = object;
float3 param_7 = ReadVector(param_4, param_5, boundPoints);
float3 other = FindPlace(param_6, param_7, boundCameras);
Points param_8 = points;
uint param_9 = (uint(int(gl_VertexIndex)) * object.size) + object.position;
sObject param_10 = object;
float3 param_11 = ReadVector(param_8, param_9, boundPoints);
seen = FindPlace(param_10, param_11, boundCameras);
float3 middle = (corner + other) * 0.5;
float3 toEye = float3(boundCameras._all[object.normal].eye) - middle;
float radius = fast::max(distance(corner, other) * 0.5, 9.9999997473787516355514526367188e-05);
open = (radius * 0.699999988079071044921875) / fast::max(((device float*)&boundCameras._all[object.camera].view[3])[0u], 9.9999999747524270787835121154785e-07);
uint param_12 = surface.haze;
float3 param_13 = -toEye;
float param_14 = boundCameras._all[object.normal].haze;
float3 param_15 = float3(boundCameras._all[object.normal].horizon);
float param_16 = 1.0;
haze = GetHaze(param_12, param_13, param_14, param_15, param_16);
gloss = float3(1.0);
if (_1187)
{
return;
}
float3 normal = fast::normalize((((seen - middle) / float3(radius)) * 0.800000011920928955078125) + (fast::normalize(toEye) * 0.60000002384185791015625));
float everywhere = 0.0;
float direct = 0.0;
float towards = 0.0;
float3 lamps = float3(0.0);
float3 param_19;
float param_20;
for (int i = 0; i < object.numLights; i++)
{
uint light = object.firstLight + uint(i);
uint param_17 = light;
float3 param_18 = middle;
bool _1233 = Meet(param_17, param_18, param_19, param_20, boundLights);
float3 toLight = param_19;
float strength = param_20;
if (!_1233)
{
continue;
}
float3 bright = fast::max(boundLights._all[light].diffuse.xyz, float3(0.0));
if (((device float*)&boundLights._all[light].position)[3u] != 0.0)
{
float3 param_21 = fast::min(bright * strength, float3(1.5));
lamps += (ToLight(param_21) * (0.60000002384185791015625 + (0.4000000059604644775390625 * dot(normal, toLight))));
continue;
}
everywhere += dot(fast::max(boundLights._all[light].ambient.xyz, float3(0.0)), float3(0.3333333432674407958984375));
if (((device float*)&boundLights._all[light].cone)[3u] == 1.0)
{
direct = dot(bright, float3(0.3333333432674407958984375));
towards = dot(normal, toLight);
}
else
{
everywhere += dot(bright, float3(0.16666667163372039794921875));
}
}
float part = fast::min(direct / ((direct + everywhere) + 0.001000000047497451305389404296875), 0.60000002384185791015625);
float3 param_22 = float3(boundCameras._all[object.normal].sky[0]);
float3 param_23 = float3(boundCameras._all[object.normal].sky[1]);
float3 param_24 = float3(boundCameras._all[object.normal].sky[2]);
float3 param_25 = float3(boundCameras._all[object.normal].sky[3]);
float3 param_26 = normal;
float param_27 = 1.0;
gloss = (GetSky(param_22, param_23, param_24, param_25, param_26, param_27) * (1.0 - part)) + lamps;
sun = float3(part * (1.0 + (0.3499999940395355224609375 * towards)));
float most = fast::max(shade.x, fast::max(shade.y, shade.z));
float flame = smoothstep(0.300000011920928955078125, 0.60000002384185791015625, (most - fast::min(shade.x, fast::min(shade.y, shade.z))) / fast::max(most, 0.001000000047497451305389404296875));
gloss = mix(gloss, float3(1.0), float3(flame));
sun *= (1.0 - flame);
}

static inline __attribute__((always_inline))
uint GetSunKind(thread const uint& sun)
{
return (probed && (sun < 3u)) ? 0u : sun;
}

static inline __attribute__((always_inline))
float3 GetAround(thread const sObject& object, thread const sMaterial& surface, thread const float3& glow, thread const float3& seen, const device BoundLights& boundLights)
{
float3 around = glow;
float3 param_2;
float param_3;
for (int i = 0; (i < object.numLights) && _328; i++)
{
uint light = object.firstLight + uint(i);
uint param = light;
float3 param_1 = seen;
bool _345 = Meet(param, param_1, param_2, param_3, boundLights);
float3 toLight = param_2;
float strength = param_3;
if (_345)
{
around += fast::clamp((surface.ambient.xyz * boundLights._all[light].ambient.xyz) * strength, float3(-1.5), float3(1.5));
}
}
return fast::clamp(around, float3(0.0), float3(1.5));
}

static inline __attribute__((always_inline))
float3 GetThrough(thread const uint& first, thread const int& count, thread const float3& facing, thread const float& clear, const device BoundLights& boundLights)
{
float3 through = float3(0.0);
bool _792 = clear <= 0.0;
bool _800;
if (!_792)
{
_800 = dot(facing, facing) == 0.0;
}
else
{
_800 = _792;
}
if (_800)
{
return through;
}
for (int i = 0; i < count; i++)
{
uint light = first + uint(i);
if (((device float*)&boundLights._all[light].position)[3u] != 0.0)
{
continue;
}
float towards = -dot(fast::normalize(facing), boundLights._all[light].direction.xyz);
float3 param = fast::clamp(boundLights._all[light].diffuse.xyz, float3(0.0), float3(1.0));
through += (ToLight(param) * ((fast::max((towards + 0.800000011920928955078125) / 1.7999999523162841796875, 0.0) - fast::max(towards, 0.0)) + 0.2199999988079071044921875));
}
return (through * float3(0.300000011920928955078125, 0.64999997615814208984375, 0.89999997615814208984375)) * clear;
}

static inline __attribute__((always_inline))
sLit GetLight(thread const uint& first, thread const int& count, thread const float3& around, thread const float3& sky, thread const float3& own, thread const float& open, thread const bool& shaded, thread const bool& painted, thread const float& shadow, thread const float& lamp, thread const float& lampShadow, thread const float3& facing, thread const float3& seen, thread const float3& eye, thread const float3& base, thread const float& unevenness, thread const float& roughness, thread const float& metal, thread const bool& shiny, const device BoundLights& boundLights)
{
float reach = length(facing);
float size = probed ? 1.0 : reach;
float3 _423;
if (reach > 0.0)
{
_423 = facing / float3(reach);
}
else
{
_423 = float3(0.0);
}
float3 normal = _423;
float3 toEye = fast::normalize(eye - seen);
float3 param = around;
float3 _441 = ToLight(param);
sLit lit;
lit.around = _441;
lit.light = _441;
lit.lamp = float3(0.0);
lit.lamps = float3(0.0);
lit.shine = float3(0.0);
lit.sun = float3(0.0);
lit.faces = 0.0;
float3 everywhere = lit.around;
float left = 1.0;
float3 param_3;
float param_4;
float3 _594;
for (int i = 0; i < count; i++)
{
uint light = first + uint(i);
uint param_1 = light;
float3 param_2 = seen;
bool _477 = Meet(param_1, param_2, param_3, param_4, boundLights);
float3 toLight = param_3;
float strength = param_4;
if (!_477)
{
continue;
}
bool _490;
if (probed)
{
_490 = ((device float*)&boundLights._all[light].position)[3u] == 0.0;
}
else
{
_490 = probed;
}
bool _497;
if (_490)
{
_497 = ((device float*)&boundLights._all[light].cone)[3u] != 1.0;
}
else
{
_497 = _490;
}
if (_497)
{
continue;
}
float towards = dot(normal, toLight);
bool _513;
if (shaded)
{
_513 = ((device float*)&boundLights._all[light].cone)[3u] == 1.0;
}
else
{
_513 = shaded;
}
bool isSun = _513;
if (isSun && (!painted))
{
lit.faces = smoothstep(0.0, 0.4000000059604644775390625, towards);
}
if ((isSun && (!painted)) && _528)
{
lit.light -= (everywhere * 0.5);
left = 0.5;
lit.sun += ((everywhere * 0.5) * lit.faces);
}
if (towards <= 0.0)
{
continue;
}
if ((((device float*)&boundLights._all[light].position)[3u] == 0.0) && (!isSun))
{
strength *= open;
}
bool _566 = lamp != 0.0;
bool _574;
if (_566)
{
_574 = ((device float*)&boundLights._all[light].cone)[3u] == lamp;
}
else
{
_574 = _566;
}
bool isLamp = _574;
if (isLamp)
{
strength *= lampShadow;
}
float3 more = fast::clamp((own * boundLights._all[light].diffuse.xyz) * strength, float3(-1.5), float3(1.5));
if (probed)
{
float3 param_5 = fast::max(more, float3(0.0));
_594 = ToLight(param_5);
}
else
{
float3 param_6 = fast::max(around + more, float3(0.0));
_594 = ToLight(param_6) - everywhere;
}
float3 added = _594 * (towards * size);
if (isSun)
{
lit.sun += added;
}
else
{
lit.light += added;
}
if (((device float*)&boundLights._all[light].position)[3u] != 0.0)
{
lit.lamps += added;
}
if (isLamp)
{
lit.lamp = added;
}
if (shiny)
{
float3 between = fast::normalize(toLight + toEye);
float a = fast::clamp(roughness * roughness, 0.00999999977648258209228515625, 1.0);
if (isSun)
{
strength *= shadow;
}
float wide = fast::min((a * a) + fast::min(2.0 * unevenness, 0.180000007152557373046875), 1.0);
float nh = fast::max(dot(normal, between), 0.0);
float nv = fast::max(dot(normal, toEye), 0.001000000047497451305389404296875);
float bottom = ((nh * nh) * (wide - 1.0)) + 1.0;
float seenPart = 0.5 / mix((2.0 * towards) * nv, towards + nv, sqrt(wide));
float3 least = mix(float3(0.04500000178813934326171875), base, float3(metal));
float past = 1.0 - fast::max(dot(toEye, between), 0.0);
float past2 = past * past;
float3 mirrored = least + ((float3(1.0) - least) * ((past2 * past2) * past));
float3 param_7 = fast::clamp(boundLights._all[light].diffuse.xyz * strength, float3(0.0), float3(1.5));
lit.shine += ((ToLight(param_7) * mirrored) * (((wide / (bottom * bottom)) * seenPart) * towards));
}
}
lit.light += ((everywhere * left) * (sky - float3(1.0)));
lit.around *= sky;
lit.light = fast::max(lit.light, float3(0.0));
return lit;
}

static inline __attribute__((always_inline))
float3 GetDarkUncut(thread const sLit& lit)
{
float3 without = lit.light - lit.lamps;
float3 _all = fast::clamp(without + lit.sun, float3(0.0), float3(1.0));
float3 dark = fast::min(fast::clamp(without, float3(0.0), float3(1.0)), _all * mix(1.0, 0.449999988079071044921875, lit.faces));
if (_896)
{
dark += (_all * fast::max(0.119999997317790985107421875 - (dot(dark, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / fast::max(dot(_all, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 9.9999997473787516355514526367188e-05)), 0.0));
}
return fast::max(dark + lit.lamps, float3(0.0));
}

static inline __attribute__((always_inline))
float3 GetDark(thread const sLit& lit)
{
sLit param = lit;
return fast::min(GetDarkUncut(param), float3(1.0));
}

static inline __attribute__((always_inline))
sLit WithoutLamp(thread sLit& lit)
{
lit.light -= lit.lamp;
lit.lamps -= lit.lamp;
return lit;
}

vertex main0_out main0(const device BoundLights& boundLights [[buffer(4)]], const device BoundPoints& boundPoints [[buffer(5)]], const device BoundCameras& boundCameras [[buffer(1)]], const device BoundObjects& boundObjects [[buffer(2)]], const device BoundMaterials& boundMaterials [[buffer(3)]], uint gl_VertexIndex [[vertex_id]], uint gl_InstanceIndex [[instance_id]])
{
main0_out out = {};
sObject _1388;
_1388.world = float4x3(float3(boundObjects._all[int(gl_InstanceIndex)].world[0]), float3(boundObjects._all[int(gl_InstanceIndex)].world[1]), float3(boundObjects._all[int(gl_InstanceIndex)].world[2]), float3(boundObjects._all[int(gl_InstanceIndex)].world[3]));
_1388.points = boundObjects._all[int(gl_InstanceIndex)].points;
_1388.size = boundObjects._all[int(gl_InstanceIndex)].size;
_1388.position = boundObjects._all[int(gl_InstanceIndex)].position;
_1388.normal = boundObjects._all[int(gl_InstanceIndex)].normal;
_1388.colour = boundObjects._all[int(gl_InstanceIndex)].colour;
_1388.place = boundObjects._all[int(gl_InstanceIndex)].place;
_1388.material = boundObjects._all[int(gl_InstanceIndex)].material;
_1388.camera = boundObjects._all[int(gl_InstanceIndex)].camera;
_1388.firstLight = boundObjects._all[int(gl_InstanceIndex)].firstLight;
_1388.numLights = boundObjects._all[int(gl_InstanceIndex)].numLights;
_1388.moved = boundObjects._all[int(gl_InstanceIndex)].moved;
sObject object = _1388;
sMaterial _1402;
_1402.glow = float4(boundMaterials._all[object.material].glow);
_1402.ambient = float4(boundMaterials._all[object.material].ambient);
_1402.diffuse = float4(boundMaterials._all[object.material].diffuse);
_1402.specular = float4(boundMaterials._all[object.material].specular);
_1402.secondTransform = float4x3(float3(boundMaterials._all[object.material].secondTransform[0]), float3(boundMaterials._all[object.material].secondTransform[1]), float3(boundMaterials._all[object.material].secondTransform[2]), float3(boundMaterials._all[object.material].secondTransform[3]));
_1402.alpha = boundMaterials._all[object.material].alpha;
_1402.leastAlpha = boundMaterials._all[object.material].leastAlpha;
_1402.combine = boundMaterials._all[object.material].combine;
_1402.secondFrom = boundMaterials._all[object.material].secondFrom;
_1402.secondIsCube = boundMaterials._all[object.material].secondIsCube;
_1402.picture = boundMaterials._all[object.material].picture;
_1402.pictureSampler = boundMaterials._all[object.material].pictureSampler;
_1402.second = boundMaterials._all[object.material].second;
_1402.secondSampler = boundMaterials._all[object.material].secondSampler;
_1402.darkens = boundMaterials._all[object.material].darkens;
_1402.haze = boundMaterials._all[object.material].haze;
_1402.numLayers = boundMaterials._all[object.material].numLayers;
_1402.layers[0] = boundMaterials._all[object.material].layers[0];
_1402.layers[1] = boundMaterials._all[object.material].layers[1];
_1402.layers[2] = boundMaterials._all[object.material].layers[2];
_1402.layers[3] = boundMaterials._all[object.material].layers[3];
_1402.roughness = boundMaterials._all[object.material].roughness;
_1402.metal = boundMaterials._all[object.material].metal;
_1402.shines = boundMaterials._all[object.material].shines;
_1402.isClear = boundMaterials._all[object.material].isClear;
_1402.sun = boundMaterials._all[object.material].sun;
_1402.blend = boundMaterials._all[object.material].blend;
_1402.bias0 = boundMaterials._all[object.material].bias0;
_1402.polish = boundMaterials._all[object.material].polish;
_1402.straight = boundMaterials._all[object.material].straight;
_1402.polishes = float4(boundMaterials._all[object.material].polishes);
_1402.clears = float4(boundMaterials._all[object.material].clears);
_1402.heights = float4(boundMaterials._all[object.material].heights);
_1402.bumpPicture = boundMaterials._all[object.material].bumpPicture;
sMaterial surface = _1402;
sCamera_1 _1412;
_1412.toPicture = boundCameras._all[object.camera].toPicture;
_1412.view = float4x3(float3(boundCameras._all[object.camera].view[0]), float3(boundCameras._all[object.camera].view[1]), float3(boundCameras._all[object.camera].view[2]), float3(boundCameras._all[object.camera].view[3]));
_1412.eye = float3(boundCameras._all[object.camera].eye);
_1412.firstTile = boundCameras._all[object.camera].firstTile;
_1412.numTiles = boundCameras._all[object.camera].numTiles;
_1412.shadowMap = boundCameras._all[object.camera].shadowMap;
_1412.lamp = boundCameras._all[object.camera].lamp;
_1412.lampTile = boundCameras._all[object.camera].lampTile;
_1412.sky[0] = float3(boundCameras._all[object.camera].sky[0]);
_1412.sky[1] = float3(boundCameras._all[object.camera].sky[1]);
_1412.sky[2] = float3(boundCameras._all[object.camera].sky[2]);
_1412.sky[3] = float3(boundCameras._all[object.camera].sky[3]);
_1412.horizon = float3(boundCameras._all[object.camera].horizon);
_1412.haze = boundCameras._all[object.camera].haze;
_1412.occlusion = boundCameras._all[object.camera].occlusion;
_1412.solid = boundCameras._all[object.camera].solid;
_1412.nearness = boundCameras._all[object.camera].nearness;
_1412.jitter = boundCameras._all[object.camera].jitter;
_1412.movement = boundCameras._all[object.camera].movement;
_1412.smallStart = float2(boundCameras._all[object.camera].smallStart);
_1412.smallStep = float2(boundCameras._all[object.camera].smallStep);
_1412.last = boundCameras._all[object.camera].last;
_1412.skyCube = boundCameras._all[object.camera].skyCube;
_1412.time = boundCameras._all[object.camera].time;
_1412.rayScene = boundCameras._all[object.camera].rayScene;
_1412.things = boundCameras._all[object.camera].things;
_1412.ice = boundCameras._all[object.camera].ice;
_1412.puddles = boundCameras._all[object.camera].puddles;
_1412.probes = boundCameras._all[object.camera].probes;
_1412.probeLights = boundCameras._all[object.camera].probeLights;
sCamera_1 camera = _1412;
Points points = Points{ uint2(0u) };
uint first = uint(int(gl_VertexIndex)) * object.size;
Points param = points;
uint param_1 = first + object.position;
float3 position = ReadVector(param, param_1, boundPoints);
float3 _1438;
if (((object.normal == 4294967295u) || _1434) || _1436)
{
_1438 = float3(0.0);
}
else
{
Points param_2 = points;
uint param_3 = first + object.normal;
_1438 = ReadVector(param_2, param_3, boundPoints);
}
float3 normal = _1438;
float4 _1455;
if (object.colour == 4294967295u)
{
_1455 = float4(1.0);
}
else
{
_1455 = unpack_unorm4x8_to_float(boundPoints._all[first + object.colour]).zyxw;
}
float4 colour = _1455;
float2 _1474;
if (object.place == 4294967295u)
{
_1474 = float2(0.0);
}
else
{
_1474 = as_type<float2>(uint2(boundPoints._all[first + object.place], boundPoints._all[(first + object.place) + 1u]));
}
out.place = _1474;
out.number = uint(int(gl_InstanceIndex));
out.material = object.material;
out.isLit = uint((object.numLights < 0) ? 0 : 1);
out.seen = object.world * float4(position, 1.0);
float4 _1527 = float4(out.seen, 1.0);
float4 _1528 = camera.toPicture * _1527;
out.gl_Position = _1528;
if (_1531)
{
float _1538 = out.gl_Position.w;
float2 _1539 = camera.jitter * _1538;
float4 _1541 = out.gl_Position;
float2 _1543 = _1541.xy + _1539;
float _1545 = _1543.x;
out.gl_Position.x = _1545;
float _1547 = _1543.y;
out.gl_Position.y = _1547;
}
out.gl_PointSize = 1.0;
float3x3 turn = float3x3(object.world[0], object.world[1], object.world[2]);
float3x3 across = float3x3(float3(cross(turn[1], turn[2])), float3(cross(turn[2], turn[0])), float3(cross(turn[0], turn[1])));
float size = dot(turn[0], across[0]);
out.facing = (across * normal) / float3((size == 0.0) ? 1.0 : size);
float3 fromEye = fast::normalize(out.seen - camera.eye);
out.toSun = float3(0.0);
for (int i = 0; i < object.numLights; i++)
{
uint light = object.firstLight + uint(i);
if (((device float*)&boundLights._all[light].position)[3u] != 0.0)
{
continue;
}
out.toSun = -boundLights._all[light].direction.xyz;
if (((device float*)&boundLights._all[light].cone)[3u] == 1.0)
{
break;
}
}
out.skyAlways = camera.sky[0];
out.skyX = camera.sky[1];
out.skyY = camera.sky[2];
out.skyZ = camera.sky[3];
out.secondPlace = float3(0.0);
if (surface.secondFrom != 0u)
{
float3 direction = out.facing;
if (surface.secondFrom == 2u)
{
direction = (out.facing * (2.0 * dot(-fromEye, out.facing))) + fromEye;
}
out.secondPlace = surface.secondTransform * float4(float3x3(camera.view[0], camera.view[1], camera.view[2]) * direction, 1.0);
}
out.gloss = float3(0.0);
out.open = 1.0;
out.sun = float3(0.0);
out.lamp = float4(0.0);
out.shade = colour;
float4 _1699;
if (onScreen)
{
_1699 = float4(0.0, 0.0, 0.0, 1.0);
}
else
{
uint _1711;
if (surface.sun == 2u)
{
_1711 = 1u;
}
else
{
_1711 = surface.sun;
}
uint param_4 = _1711;
float3 param_5 = colour.xyz;
uint param_6 = surface.haze;
float3 param_7 = out.seen - camera.eye;
float param_8 = camera.haze;
float3 param_9 = camera.horizon;
float param_10 = GetOpen(param_4, param_5);
_1699 = GetHaze(param_6, param_7, param_8, param_9, param_10);
}
out.haze = _1699;
if (_1736)
{
out.isLit = 0u;
if (_1741)
{
sObject param_11 = object;
sMaterial param_12 = surface;
LightParticle(param_11, param_12, boundLights, boundPoints, boundCameras, gl_VertexIndex, out.seen, out.open, out.haze, out.gloss, out.sun, out.shade);
}
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
if (object.numLights < 0)
{
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
if (_1756)
{
uint param_13 = surface.sun;
uint kind = GetSunKind(param_13);
uint param_14 = kind;
float3 param_15 = colour.xyz;
out.open = GetOpen(param_14, param_15);
float3 _1773;
if (probed)
{
_1773 = float3(0.0);
}
else
{
_1773 = colour.xyz * surface.glow.w;
}
sObject param_16 = object;
sMaterial param_17 = surface;
float3 param_18 = surface.glow.xyz + _1773;
float3 param_19 = out.seen;
out.gloss = GetAround(param_16, param_17, param_18, param_19, boundLights);
uint param_20 = object.firstLight;
int param_21 = object.numLights;
float3 param_22 = out.facing;
float param_23 = surface.clears.x;
float3 through = GetThrough(param_20, param_21, param_22, param_23, boundLights) * out.open;
if (shines)
{
out.sun = through;
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
bool _1826;
if (probed)
{
bool _1818 = surface.sun == 1u;
bool _1825;
if (!_1818)
{
_1825 = surface.sun == 2u;
}
else
{
_1825 = _1818;
}
_1826 = _1825;
}
else
{
_1826 = probed;
}
float3 _1827;
if (_1826)
{
_1827 = surface.diffuse.xyz;
}
else
{
_1827 = mix(surface.diffuse, colour, float4(surface.ambient.w)).xyz;
}
float3 own = _1827;
float3 _1847;
if (probed || (kind > 1u))
{
_1847 = float3(1.0);
}
else
{
float3 param_24 = camera.sky[0];
float3 param_25 = camera.sky[1];
float3 param_26 = camera.sky[2];
float3 param_27 = camera.sky[3];
float3 param_28 = out.facing;
float param_29 = out.open;
_1847 = GetSky(param_24, param_25, param_26, param_27, param_28, param_29);
}
float _1877;
if (byLamp)
{
_1877 = camera.lamp;
}
else
{
_1877 = 0.0;
}
uint param_30 = object.firstLight;
int param_31 = object.numLights;
float3 param_32 = out.gloss;
float3 param_33 = _1847;
float3 param_34 = own;
float param_35 = out.open;
bool param_36 = (camera.numTiles != 0u) && (kind < 2u);
bool param_37 = kind == 1u;
float param_38 = 1.0;
float param_39 = _1877;
float param_40 = 1.0;
float3 param_41 = out.facing;
float3 param_42 = out.seen;
float3 param_43 = float3(0.0);
float3 param_44 = float3(0.0);
float param_45 = 0.0;
float param_46 = 1.0;
float param_47 = 0.0;
bool param_48 = false;
sLit lit = GetLight(param_30, param_31, param_32, param_33, param_34, param_35, param_36, param_37, param_38, param_39, param_40, param_41, param_42, param_43, param_44, param_45, param_46, param_47, param_48, boundLights);
sLit param_49 = lit;
out.gloss = fast::min(GetDark(param_49) + through, float3(1.0));
out.sun = fast::clamp((lit.light + lit.sun) + through, float3(0.0), float3(1.0)) - out.gloss;
if (byLamp)
{
sLit param_50 = lit;
sLit _1938 = WithoutLamp(param_50);
sLit alone = _1938;
sLit param_51 = alone;
float3 dark = fast::min(GetDark(param_51) + through, float3(1.0));
float3 _1949 = out.gloss - dark;
out.lamp.x = _1949.x;
out.lamp.y = _1949.y;
out.lamp.z = _1949.z;
float3 more = (fast::clamp((alone.light + alone.sun) + through, float3(0.0), float3(1.0)) - dark) - out.sun;
out.lamp.w = fast::clamp(dot(more, float3(1.0)) / fast::max(dot(out.lamp.xyz, float3(1.0)), 9.9999997473787516355514526367188e-05), 0.0, 1.0);
}
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
float4 own_1 = mix(surface.diffuse, colour, float4(surface.ambient.w));
float3 light_1 = surface.glow.xyz + (colour.xyz * surface.glow.w);
for (uint i_1 = 0u; i_1 < uint(object.numLights); i_1++)
{
uint _2016 = object.firstLight + i_1;
sLight_1 _2020;
_2020.position = boundLights._all[_2016].position;
_2020.direction = boundLights._all[_2016].direction;
_2020.ambient = boundLights._all[_2016].ambient;
_2020.diffuse = boundLights._all[_2016].diffuse;
_2020.specular = boundLights._all[_2016].specular;
_2020.cone = boundLights._all[_2016].cone;
sLight_1 source = _2020;
float3 toLight = -source.direction.xyz;
float strength = 1.0;
if (source.position.w != 0.0)
{
toLight = source.position.xyz - out.seen;
float _distance = length(toLight);
if (_distance > source.direction.w)
{
continue;
}
toLight /= float3(_distance);
strength = 1.0 / (_distance * source.diffuse.w);
if (source.position.w == 2.0)
{
float middle = dot(-toLight, source.direction.xyz);
if (middle <= source.cone.y)
{
continue;
}
if (middle <= source.cone.x)
{
strength *= powr((middle - source.cone.y) / (source.cone.x - source.cone.y), source.cone.z);
}
}
}
light_1 += ((surface.ambient.xyz * source.ambient.xyz) * strength);
float towards = dot(out.facing, toLight);
if (towards > 0.0)
{
light_1 += ((own_1.xyz * source.diffuse.xyz) * (towards * strength));
float mirrored = dot(out.facing, fast::normalize(toLight - fromEye));
if ((surface.specular.w != 0.0) && (mirrored > 0.0))
{
out.gloss += ((surface.specular.xyz * source.specular.xyz) * (powr(mirrored, surface.specular.w) * strength));
}
}
}
out.shade = fast::clamp(float4(light_1, own_1.w), float4(0.0), float4(1.0));
out.gloss = fast::clamp(out.gloss, float3(0.0), float3(1.0));
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
)metal",
0 };

// object.frag -DTERRAIN=0
static const char *const sObjectFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wmissing-braces"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float3 packed_float4x3[4];
typedef packed_float4 packed_float4x4[4];
typedef packed_float3 packed_float3x3[3];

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

// Implementation of signed integer mod accurate to SPIR-V specification
template<typename Tx, typename Ty>
inline Tx spvSMod(Tx x, Ty y)
{
Tx remainder = x - y * (x / y);
return select(Tx(remainder + y), remainder, remainder == 0 || (x >= 0) == (y >= 0));
}

template <typename T>
static inline depth2d<T> spvDepthCast(texture2d<T> t)
{
return reinterpret_cast<thread const depth2d<T> &>(t);
}

template <typename T>
static inline depth2d_array<T> spvDepthCast(texture2d_array<T> t)
{
return reinterpret_cast<thread const depth2d_array<T> &>(t);
}

template <typename T>
static inline depthcube<T> spvDepthCast(texturecube<T> t)
{
return reinterpret_cast<thread const depthcube<T> &>(t);
}

template <typename T>
static inline depthcube_array<T> spvDepthCast(texturecube_array<T> t)
{
return reinterpret_cast<thread const depthcube_array<T> &>(t);
}

struct sLit
{
float3 light;
float3 around;
float3 sun;
float3 shine;
float faces;
float3 lamps;
float3 lamp;
};

struct sProbeLight
{
float3 _all;
float3 x;
float3 y;
float3 z;
float closed;
};

struct sLie
{
float3 off;
float3 right;
float3 down;
float unit;
float away;
};

struct sLight
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct BoundLights
{
sLight _all[1];
};

constant bool probed_tmp [[function_constant(15)]];
constant bool probed = is_function_constant_defined(probed_tmp) ? probed_tmp : false;
constant bool _717 = (!probed);
constant bool _1008 = (!probed);

struct sTile
{
packed_float4x3 toTile;
packed_float4 away;
packed_float2 corner;
float size;
float edge;
float pixel;
float depth;
};

struct BoundTiles
{
sTile _all[1];
};

constant int shown_tmp [[function_constant(8)]];
constant int shown = is_function_constant_defined(shown_tmp) ? shown_tmp : 0;
constant bool _1484 = (shown == 2);
constant bool _1492 = (shown == 3);

struct sCamera
{
float4x4 toPicture;
packed_float4x3 view;
packed_float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
packed_float3 sky[4];
packed_float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
packed_float2 smallStart;
packed_float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

struct BoundCameras
{
sCamera _all[1];
};

struct sObject
{
packed_float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct BoundObjects
{
sObject _all[1];
};

struct Places
{
uint2 cameras;
uint2 objects;
uint2 materials;
uint2 lights;
uint2 shadows;
uint2 moves;
uint2 movements;
uint lastObject;
uint lastMaterial;
uint tile;
};

constant bool byLamp_tmp [[function_constant(4)]];
constant bool byLamp = is_function_constant_defined(byLamp_tmp) ? byLamp_tmp : false;
constant bool _1611 = (!byLamp);
constant bool hasOcclusion_tmp [[function_constant(5)]];
constant bool hasOcclusion = is_function_constant_defined(hasOcclusion_tmp) ? hasOcclusion_tmp : true;
constant bool _1645 = (!hasOcclusion);
constant bool onScreen_tmp [[function_constant(1)]];
constant bool onScreen = is_function_constant_defined(onScreen_tmp) ? onScreen_tmp : false;
constant bool _1647 = (_1645 || onScreen);
constant bool hasBounces_tmp [[function_constant(7)]];
constant bool hasBounces = is_function_constant_defined(hasBounces_tmp) ? hasBounces_tmp : false;

struct sMovement
{
packed_float4x4 toPicture;
packed_float4x4 toBefore;
packed_float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int iceLooks_tmp [[function_constant(11)]];
constant int iceLooks = is_function_constant_defined(iceLooks_tmp) ? iceLooks_tmp : 0;
constant bool _3353 = (iceLooks > 3);
constant int _3354 = _3353 ? 2 : 1;
constant int bumps_tmp [[function_constant(12)]];
constant int bumps = is_function_constant_defined(bumps_tmp) ? bumps_tmp : 0;
constant bool _3468 = (bumps == 1);
constant int wet_tmp [[function_constant(14)]];
constant int wet = is_function_constant_defined(wet_tmp) ? wet_tmp : 0;
constant bool _4599 = (wet == 1);
constant bool _4670 = (wet > 1);
constant bool _4728 = (wet == 1);
constant bool _4869 = (!hasOcclusion);

struct sMaterial
{
packed_float4 glow;
packed_float4 ambient;
packed_float4 diffuse;
packed_float4 specular;
packed_float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
uint layers[4];
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
packed_float4 polishes;
packed_float4 clears;
packed_float4 heights;
uint bumpPicture;
};

struct BoundMaterials
{
sMaterial _all[1];
};

constant float finer_tmp [[function_constant(6)]];
constant float finer = is_function_constant_defined(finer_tmp) ? finer_tmp : 0.0;
constant bool _5307 = (bumps > 0);
constant bool _5395 = (bumps > 1);
constant int effect_tmp [[function_constant(13)]];
constant int effect = is_function_constant_defined(effect_tmp) ? effect_tmp : 0;
constant bool _5592 = (effect == 2);
constant bool _5602 = (effect == 4);
constant bool _5661 = (effect == 3);
constant bool _5753 = (iceLooks > 0);
constant bool _5849 = (wet > 0);
constant bool _5867 = (!onScreen);
constant bool shines_tmp [[function_constant(2)]];
constant bool shines = is_function_constant_defined(shines_tmp) ? shines_tmp : false;
constant bool _5989 = (wet > 0);
constant bool mirrors_tmp [[function_constant(9)]];
constant bool mirrors = is_function_constant_defined(mirrors_tmp) ? mirrors_tmp : false;
constant bool _6382 = (wet > 0);
constant bool water_tmp [[function_constant(10)]];
constant bool water = is_function_constant_defined(water_tmp) ? water_tmp : false;
constant bool _6462 = (shown == 0);
constant bool _6463 = (water && _6462);
constant bool holes_tmp [[function_constant(0)]];
constant bool holes = is_function_constant_defined(holes_tmp) ? holes_tmp : false;
constant bool _6646 = (!onScreen);
constant bool _6647 = (shown != 0);
constant bool _6648 = (_6646 && _6647);
constant bool _6651 = (shown == 4);
constant bool _6681 = (shown != 4);
constant bool _6728 = (!onScreen);
constant bool _6729 = (shown == 0);
constant bool _6730 = (_6728 && _6729);
constant bool _6747 = (!onScreen);
constant bool _6816 = (effect == 1);
constant int halved_tmp [[function_constant(16)]];
constant int halved = is_function_constant_defined(halved_tmp) ? halved_tmp : 0;
constant bool oneHalved_tmp [[function_constant(17)]];
constant bool oneHalved = is_function_constant_defined(oneHalved_tmp) ? oneHalved_tmp : false;

struct BoundPoints
{
uint _all[1];
};

struct sMove
{
float4x3 world;
uint2 points;
uint isNew;
};

struct BoundMoves
{
sMove _all[1];
};

constant bool soft_tmp [[function_constant(3)]];
constant bool soft = is_function_constant_defined(soft_tmp) ? soft_tmp : true;

constant spvUnsafeArray<float2, 5> _6851 = spvUnsafeArray<float2, 5>({ float2(0.0), float2(0.89999997615814208984375, 0.4000000059604644775390625), float2(-0.4000000059604644775390625, 0.89999997615814208984375), float2(-0.89999997615814208984375, -0.4000000059604644775390625), float2(0.4000000059604644775390625, -0.89999997615814208984375) });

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
uint number [[user(locn4)]];
float3 facing [[user(locn5)]];
float3 seen [[user(locn6)]];
uint material [[user(locn8)]];
uint isLit [[user(locn9)]];
float open [[user(locn10)]];
float3 sun [[user(locn11)]];
float4 lamp [[user(locn12)]];
float4 haze [[user(locn13)]];
float3 toSun [[user(locn14), flat]];
float3 skyAlways [[user(locn15), flat]];
float3 skyX [[user(locn16), flat]];
float3 skyY [[user(locn17), flat]];
float3 skyZ [[user(locn18), flat]];
};

static inline __attribute__((always_inline))
float GetUnevenness(thread float3& facing)
{
float3 right = dfdx(facing);
float3 down = dfdy(facing);
return 0.25 * (dot(right, right) + dot(down, down));
}

static inline __attribute__((always_inline))
float3 ToLinear(thread const float3& seen)
{
return select(powr((seen + float3(0.054999999701976776123046875)) / float3(1.05499994754791259765625), float3(2.400000095367431640625)), seen / float3(12.9200000762939453125), seen <= float3(0.040449999272823333740234375));
}

static inline __attribute__((always_inline))
float3 FromVertex(thread const float3& seen)
{
float3 _5266;
if (onScreen)
{
_5266 = seen;
}
else
{
float3 param = seen;
_5266 = ToLinear(param);
}
return _5266;
}

static inline __attribute__((always_inline))
sLie FindLie(thread const float2& right, thread const float2& down, thread const float2& size, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen)
{
float3 x = dfdx(seen);
float3 y = dfdy(seen);
sLie lie;
if (_3468)
{
float3 wide = x * 100.0;
float3 high = y * 100.0;
float3 off = cross(wide, high);
float3 a = cross(high, off);
float3 b = cross(off, wide);
lie.off = off;
lie.right = fast::normalize(((a * right.x) + (b * down.x)) + float3(1.0000000458137049657431332655433e-18));
lie.down = fast::normalize(((a * right.y) + (b * down.y)) + float3(1.0000000458137049657431332655433e-18));
lie.unit = 0.0;
lie.away = sqrt(fast::max(dot(right * size, right * size), dot(down * size, down * size)));
return lie;
}
lie.off = fast::normalize(cross(x, y) + float3(0.0, 9.9999999600419720025001879548654e-13, 0.0));
lie.off *= ((dot(lie.off, float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].eye) - seen) < 0.0) ? (-1.0) : 1.0);
float3 a_1 = cross(y, lie.off);
float3 b_1 = cross(lie.off, x);
float whole = dot(x, a_1);
float3 u = ((a_1 * right.x) + (b_1 * down.x)) / float3((abs(whole) < 9.9999999600419720025001879548654e-13) ? 9.9999999600419720025001879548654e-13 : whole);
float3 v = ((a_1 * right.y) + (b_1 * down.y)) / float3((abs(whole) < 9.9999999600419720025001879548654e-13) ? 9.9999999600419720025001879548654e-13 : whole);
float across = fast::max(length(u), 9.9999999392252902907785028219223e-09);
float along = fast::max(length(v), 9.9999999392252902907785028219223e-09);
lie.right = u / float3(across);
lie.down = v / float3(along);
lie.unit = 1.0 / fast::max(across * size.x, 9.9999999392252902907785028219223e-09);
lie.away = fast::max(length(right * size), length(down * size));
return lie;
}

static inline __attribute__((always_inline))
float4 PictureAt(thread const uint& slot, thread const float2& at, thread const float2& right, thread const float2& down, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers)
{
float4 _359;
if (slot == 2u)
{
_359 = pictures[2].sample(samplers[9], at, gradient2d(right, down));
}
else
{
_359 = pictures[0].sample(samplers[9], at, gradient2d(right, down));
}
return _359;
}

static inline __attribute__((always_inline))
float GetHeight(thread const uint& picture, thread const uint& way, thread const float2& at, thread const float2& right, thread const float2& down, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers)
{
uint param = picture;
float2 param_1 = at;
float2 param_2 = right;
float2 param_3 = down;
return sqrt(dot(PictureAt(param, param_1, param_2, param_3, pictures, samplers).xyz, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)));
}

static inline __attribute__((always_inline))
float2 Shift(thread const sLie& lie, thread const float2& size, thread const float& here, thread const float& around, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen)
{
float3 toEye = fast::normalize(float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].eye) - seen);
float2 way = (float2(dot(lie.right, toEye), dot(lie.down, toEye)) / float2(fast::max(dot(lie.off, toEye), 0.300000011920928955078125))) * ((here - around) * 10.0);
return ((-way) * fast::min(1.0, 6.0 / fast::max(length(way), 9.9999999747524270787835121154785e-07))) / size;
}

static inline __attribute__((always_inline))
float3 ToSeenBeyond(thread const float3& light)
{
return select((powr(light, float3(0.4166666567325592041015625)) * 1.05499994754791259765625) - float3(0.054999999701976776123046875), light * 12.9200000762939453125, light <= float3(0.003130800090730190277099609375));
}

static inline __attribute__((always_inline))
float3 ToSeen(thread const float3& light)
{
float3 param = fast::clamp(light, float3(0.0), float3(1.0));
return ToSeenBeyond(param);
}

static inline __attribute__((always_inline))
float2 GetMapped(thread const uint& picture, thread const uint& way, thread const float2& at, thread const float2& right, thread const float2& down, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers)
{
uint param = picture;
float2 param_1 = at;
float2 param_2 = right;
float2 param_3 = down;
float3 param_4 = PictureAt(param, param_1, param_2, param_3, pictures, samplers).xyz;
float3 n = (ToSeen(param_4) * 2.0) - float3(1.0);
return float2(n.x, -n.y) / float2(fast::max(n.z, 0.20000000298023223876953125));
}

static inline __attribute__((always_inline))
float2 GetSlope(thread const uint& picture, thread const uint& way, thread const float2& at, thread const float2& right, thread const float2& down, thread const float2& size, thread const float& away, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers)
{
float wide = fast::max(away, 1.0);
uint param = picture;
uint param_1 = way;
float2 param_2 = at;
float2 param_3 = right;
float2 param_4 = down;
float here = GetHeight(param, param_1, param_2, param_3, param_4, pictures, samplers);
uint param_5 = picture;
uint param_6 = way;
float2 param_7 = at + float2(wide / size.x, 0.0);
float2 param_8 = right;
float2 param_9 = down;
uint param_10 = picture;
uint param_11 = way;
float2 param_12 = at + float2(0.0, wide / size.y);
float2 param_13 = right;
float2 param_14 = down;
return (float2(GetHeight(param_5, param_6, param_7, param_8, param_9, pictures, samplers), GetHeight(param_10, param_11, param_12, param_13, param_14, pictures, samplers)) / float2(wide)) - float2(here / wide);
}

static inline __attribute__((always_inline))
float3 Bend(thread const sLie& lie, thread const float3& normal, thread const float2& slope)
{
return fast::normalize((normal - (lie.right * slope.x)) - (lie.down * slope.y));
}

static inline __attribute__((always_inline))
float4 GetChange(thread const float3& normal, thread const float3& bent, thread float3& toSun, thread float3& skyAlways, thread float3& skyX, thread float3& skyY, thread float3& skyZ)
{
float _3823;
if (all(toSun == float3(0.0)))
{
_3823 = 1.0;
}
else
{
_3823 = fast::clamp(fast::max(dot(bent, toSun), 0.0) / fast::max(dot(normal, toSun), 0.20000000298023223876953125), 0.0, 2.0);
}
float change = _3823;
return float4(fast::clamp(((skyAlways + (skyX * bent.x)) + (skyY * bent.y)) + (skyZ * bent.z), float3(0.20000000298023223876953125), float3(2.0)) / fast::clamp(((skyAlways + (skyX * normal.x)) + (skyY * normal.y)) + (skyZ * normal.z), float3(0.20000000298023223876953125), float3(2.0)), change);
}

static inline __attribute__((always_inline))
float3 FromTexture(thread const float3& light)
{
float3 _5255;
if (onScreen)
{
float3 param = light;
_5255 = ToSeen(param);
}
else
{
_5255 = light;
}
return _5255;
}

static inline __attribute__((always_inline))
float Compare(thread const uint& map, thread const float2& at, thread const float& depth, thread const float2& across, texture2d<float> shadowMap, sampler shadowMapSmplr)
{
float3 _1055 = float3(at / across, depth);
return spvDepthCast(shadowMap).sample_compare(shadowMapSmplr, _1055.xy, _1055.z, level(0.0));
}

static inline __attribute__((always_inline))
float GetSunInAir(thread const uint& first, thread const uint& count, thread const uint& map, thread const float3& seen, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles)
{
float _1320;
for (uint i = first; i < (first + count); i++)
{
float3 there = float4x3(float3(boundTiles._all[i].toTile[0]), float3(boundTiles._all[i].toTile[1]), float3(boundTiles._all[i].toTile[2]), float3(boundTiles._all[i].toTile[3])) * float4(seen, 1.0);
float outside = fast::max(abs(there.x), abs(there.y));
bool _1273 = outside > (1.0 - boundTiles._all[i].edge);
bool _1280;
if (!_1273)
{
_1280 = there.z > 1.0;
}
else
{
_1280 = _1273;
}
if (_1280)
{
continue;
}
uint param = map;
float2 param_1 = float2(boundTiles._all[i].corner) + (((there.xy * 0.5) + float2(0.5)) * boundTiles._all[i].size);
float param_2 = there.z;
float2 param_3 = float2(int2(pictures[4].get_width(), pictures[4].get_height()));
float light = Compare(param, param_1, param_2, param_3, shadowMap, shadowMapSmplr);
if ((i + 1u) == (first + count))
{
_1320 = mix(light, 1.0, smoothstep(0.800000011920928955078125, 1.0 - boundTiles._all[i].edge, outside));
}
else
{
_1320 = light;
}
return _1320;
}
return 1.0;
}

static inline __attribute__((always_inline))
float3 ToLight(thread const float3& seen)
{
return seen * ((seen * ((seen * 0.305306017398834228515625) + float3(0.6821711063385009765625))) + float3(0.01252287812530994415283203125));
}

static inline __attribute__((always_inline))
bool Meet(thread const uint& light, thread const float3& seen, thread float3& toLight, thread float& strength, const device BoundLights& boundLights)
{
toLight = -boundLights._all[light].direction.xyz;
strength = 1.0;
if (((device float*)&boundLights._all[light].position)[3u] == 0.0)
{
return true;
}
toLight = boundLights._all[light].position.xyz - seen;
float squared = fast::max(dot(toLight, toLight), 9.9999999392252902907785028219223e-09);
float most = ((device float*)&boundLights._all[light].direction)[3u] * ((device float*)&boundLights._all[light].direction)[3u];
if (squared > most)
{
return false;
}
float _distance = sqrt(squared);
float far = squared / most;
float fade = 1.0 - (far * far);
toLight /= float3(_distance);
strength = (fade * fade) / (_distance * ((device float*)&boundLights._all[light].diffuse)[3u]);
if (((device float*)&boundLights._all[light].position)[3u] == 2.0)
{
float middle = dot(-toLight, boundLights._all[light].direction.xyz);
if (middle <= ((device float*)&boundLights._all[light].cone)[1u])
{
return false;
}
if (middle <= ((device float*)&boundLights._all[light].cone)[0u])
{
strength *= powr((middle - ((device float*)&boundLights._all[light].cone)[1u]) / (((device float*)&boundLights._all[light].cone)[0u] - ((device float*)&boundLights._all[light].cone)[1u]), ((device float*)&boundLights._all[light].cone)[2u]);
}
}
return true;
}

static inline __attribute__((always_inline))
sLit GetLight(thread const uint& first, thread const int& count, thread const float3& around, thread const float3& sky, thread const float3& own, thread const float& open, thread const bool& shaded, thread const bool& painted, thread const float& shadow, thread const float& lamp, thread const float& lampShadow, thread const float3& facing, thread const float3& seen, thread const float3& eye, thread const float3& base, thread const float& unevenness, thread const float& roughness, thread const float& metal, thread const bool& shiny, const device BoundLights& boundLights)
{
float reach = length(facing);
float size = probed ? 1.0 : reach;
float3 _613;
if (reach > 0.0)
{
_613 = facing / float3(reach);
}
else
{
_613 = float3(0.0);
}
float3 normal = _613;
float3 toEye = fast::normalize(eye - seen);
float3 param = around;
float3 _630 = ToLight(param);
sLit lit;
lit.around = _630;
lit.light = _630;
lit.lamp = float3(0.0);
lit.lamps = float3(0.0);
lit.shine = float3(0.0);
lit.sun = float3(0.0);
lit.faces = 0.0;
float3 everywhere = lit.around;
float left = 1.0;
float3 param_3;
float param_4;
float3 _786;
for (int i = 0; i < count; i++)
{
uint light = first + uint(i);
uint param_1 = light;
float3 param_2 = seen;
bool _666 = Meet(param_1, param_2, param_3, param_4, boundLights);
float3 toLight = param_3;
float strength = param_4;
if (!_666)
{
continue;
}
bool _679;
if (probed)
{
_679 = ((device float*)&boundLights._all[light].position)[3u] == 0.0;
}
else
{
_679 = probed;
}
bool _686;
if (_679)
{
_686 = ((device float*)&boundLights._all[light].cone)[3u] != 1.0;
}
else
{
_686 = _679;
}
if (_686)
{
continue;
}
float towards = dot(normal, toLight);
bool _702;
if (shaded)
{
_702 = ((device float*)&boundLights._all[light].cone)[3u] == 1.0;
}
else
{
_702 = shaded;
}
bool isSun = _702;
if (isSun && (!painted))
{
lit.faces = smoothstep(0.0, 0.4000000059604644775390625, towards);
}
if ((isSun && (!painted)) && _717)
{
lit.light -= (everywhere * 0.5);
left = 0.5;
lit.sun += ((everywhere * 0.5) * lit.faces);
}
if (towards <= 0.0)
{
continue;
}
if ((((device float*)&boundLights._all[light].position)[3u] == 0.0) && (!isSun))
{
strength *= open;
}
bool _756 = lamp != 0.0;
bool _764;
if (_756)
{
_764 = ((device float*)&boundLights._all[light].cone)[3u] == lamp;
}
else
{
_764 = _756;
}
bool isLamp = _764;
if (isLamp)
{
strength *= lampShadow;
}
float3 more = fast::clamp((own * boundLights._all[light].diffuse.xyz) * strength, float3(-1.5), float3(1.5));
if (probed)
{
float3 param_5 = fast::max(more, float3(0.0));
_786 = ToLight(param_5);
}
else
{
float3 param_6 = fast::max(around + more, float3(0.0));
_786 = ToLight(param_6) - everywhere;
}
float3 added = _786 * (towards * size);
if (isSun)
{
lit.sun += added;
}
else
{
lit.light += added;
}
if (((device float*)&boundLights._all[light].position)[3u] != 0.0)
{
lit.lamps += added;
}
if (isLamp)
{
lit.lamp = added;
}
if (shiny)
{
float3 between = fast::normalize(toLight + toEye);
float a = fast::clamp(roughness * roughness, 0.00999999977648258209228515625, 1.0);
if (isSun)
{
strength *= shadow;
}
float wide = fast::min((a * a) + fast::min(2.0 * unevenness, 0.180000007152557373046875), 1.0);
float nh = fast::max(dot(normal, between), 0.0);
float nv = fast::max(dot(normal, toEye), 0.001000000047497451305389404296875);
float bottom = ((nh * nh) * (wide - 1.0)) + 1.0;
float seenPart = 0.5 / mix((2.0 * towards) * nv, towards + nv, sqrt(wide));
float3 least = mix(float3(0.04500000178813934326171875), base, float3(metal));
float past = 1.0 - fast::max(dot(toEye, between), 0.0);
float past2 = past * past;
float3 mirrored = least + ((float3(1.0) - least) * ((past2 * past2) * past));
float3 param_7 = fast::clamp(boundLights._all[light].diffuse.xyz * strength, float3(0.0), float3(1.5));
lit.shine += ((ToLight(param_7) * mirrored) * (((wide / (bottom * bottom)) * seenPart) * towards));
}
}
lit.light += ((everywhere * left) * (sky - float3(1.0)));
lit.around *= sky;
lit.light = fast::max(lit.light, float3(0.0));
return lit;
}

static inline __attribute__((always_inline))
float4 GetMark(thread const float3& picture, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundLights& boundLights, texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen, thread float4& shade, const device BoundMaterials& boundMaterials, thread uint& material, thread float4& haze)
{
float3 param = picture;
float3 param_1 = float3(1.0) - fast::clamp(ToSeen(param) * shade.xyz, float3(0.0), float3(1.0));
float3 taken = float3(1.0) - ToLinear(param_1);
float dark = dot(taken, float3(0.3333333432674407958984375));
float3 across = cross(dfdx(seen), dfdy(seen));
float3 toEye = fast::normalize(float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].eye) - seen);
float3 off = fast::normalize((across * ((dot(across, toEye) < 0.0) ? (-1.0) : 1.0)) + float3(0.0, 9.9999999600419720025001879548654e-13, 0.0));
float _5068;
if (boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].numTiles == 0u)
{
_5068 = 1.0;
}
else
{
uint param_2 = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].firstTile;
uint param_3 = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].numTiles;
uint param_4 = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].shadowMap;
float3 param_5 = seen + (off * 0.100000001490116119384765625);
_5068 = GetSunInAir(param_2, param_3, param_4, param_5, pictures, samplers, shadowMap, shadowMapSmplr, boundTiles);
}
float shadow = _5068;
uint param_6 = boundObjects._all[min(number, _1551.lastObject)].firstLight;
int param_7 = boundObjects._all[min(number, _1551.lastObject)].numLights;
float3 param_8 = float3(0.0);
float3 param_9 = float3(1.0);
float3 param_10 = float3(0.0);
float param_11 = 1.0;
bool param_12 = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].numTiles != 0u;
bool param_13 = false;
float param_14 = shadow;
float param_15 = 0.0;
float param_16 = 1.0;
float3 param_17 = off;
float3 param_18 = seen;
float3 param_19 = float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].eye);
float3 param_20 = float3(0.0);
float param_21 = 0.0;
float param_22 = boundMaterials._all[min(material, _1551.lastMaterial)].roughness;
float param_23 = 0.0;
bool param_24 = true;
sLit lit = GetLight(param_6, param_7, param_8, param_9, param_10, param_11, param_12, param_13, param_14, param_15, param_16, param_17, param_18, param_19, param_20, param_21, param_22, param_23, param_24, boundLights);
float past = 1.0 - fast::max(dot(off, toEye), 0.0);
float past2 = past * past;
float3 sheen = lit.shine + (float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].horizon) * (((0.04500000178813934326171875 + (((0.954999983310699462890625 * past2) * past2) * past)) * (1.0 - boundMaterials._all[min(material, _1551.lastMaterial)].roughness)) * mix(0.4000000059604644775390625, 1.0, shadow)));
return float4(fast::min(sheen, float3(0.25)) * dark, dark) * haze.w;
}

static inline __attribute__((always_inline))
float GetThickness(thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float4& gl_FragCoord, thread float& open)
{
bool _4882;
if (!_4869)
{
_4882 = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].normal].occlusion == 4294967295u;
}
else
{
_4882 = _4869;
}
if (_4882)
{
return 1.0;
}
float2 nearness = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].normal].nearness;
float2 at = (gl_FragCoord.xy * 0.5) - float2(0.5);
float2 corner = floor(at);
float2 part = at - corner;
float2 place = (corner + float2(1.0)) / float2(int2(pictures[6].get_width(), pictures[6].get_height()));
float4 there = (pictures[6].gather(samplers[0], place, int2(0), component::x) * nearness.x) + float4(nearness.y);
float4 behind = (float4(1.0) / fast::max(there, float4(9.9999999747524270787835121154785e-07))) - float4(1.0 / fast::max((nearness.x * gl_FragCoord.z) + nearness.y, 9.9999999747524270787835121154785e-07));
float4 weights = float4((1.0 - part.x) * part.y, part.x * part.y, part.x * (1.0 - part.y), (1.0 - part.x) * (1.0 - part.y)) * step(float4(0.0), behind);
float _all = dot(weights, float4(1.0));
float _4989;
if (_all < 0.001000000047497451305389404296875)
{
_4989 = 1.0;
}
else
{
_4989 = dot(weights, smoothstep(float4(0.0), float4(1.0), behind / float4(fast::max(open, 9.9999999747524270787835121154785e-07)))) / _all;
}
return _4989;
}

static inline __attribute__((always_inline))
float3 GetIce(thread const float3& own, thread float& part, thread const float3& at, thread const float3& right, thread const float3& down, thread float3& off, thread const float3& toEye, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen)
{
float away = distance(seen, float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].eye));
part *= fast::clamp((150.0 - away) / 60.0, 0.0, 1.0);
if (part < 0.0199999995529651641845703125)
{
return own;
}
off *= ((dot(off, toEye) < 0.0) ? (-1.0) : 1.0);
float3 way = refract(-toEye, off, 0.763358771800994873046875);
float3 side = abs(off);
float3 inside = way / float3(fast::max(-dot(way, off), 0.300000011920928955078125));
float2 _3128;
if (side.y >= fast::max(side.x, side.z))
{
_3128 = at.xz;
}
else
{
float2 _3139;
if (side.x >= side.z)
{
_3139 = at.zy;
}
else
{
_3139 = at.xy;
}
_3128 = _3139;
}
float2 place = _3128 / float2(26.0);
float2 _3161;
if (side.y >= fast::max(side.x, side.z))
{
_3161 = inside.xz;
}
else
{
float2 _3172;
if (side.x >= side.z)
{
_3172 = inside.zy;
}
else
{
_3172 = inside.xy;
}
_3161 = _3172;
}
float2 slide = _3161 / float2(26.0);
float2 _3193;
if (side.y >= fast::max(side.x, side.z))
{
_3193 = right.xz;
}
else
{
float2 _3204;
if (side.x >= side.z)
{
_3204 = right.zy;
}
else
{
_3204 = right.xy;
}
_3193 = _3204;
}
float2 wide = _3193 / float2(26.0);
float2 _3225;
if (side.y >= fast::max(side.x, side.z))
{
_3225 = down.xz;
}
else
{
float2 _3236;
if (side.x >= side.z)
{
_3236 = down.zy;
}
else
{
_3236 = down.xy;
}
_3225 = _3236;
}
float2 high = _3225 / float2(26.0);
float step_ = 1.60000002384185791015625 / float(iceLooks);
float least = (length(slide) * step_) * 0.4000000059604644775390625;
float pixel = fast::max(length(wide), length(high));
float2 _3269;
if (pixel < least)
{
_3269 = float2(least, 0.0);
}
else
{
_3269 = wide;
}
float2 smearWide = _3269;
float2 _3281;
if (pixel < least)
{
_3281 = float2(0.0, least);
}
else
{
_3281 = high;
}
float2 smearHigh = _3281;
float left = 1.0;
float3 white = float3(0.0);
for (int i = 0; i < iceLooks; i++)
{
float depth = step_ * (float(i) + 0.5);
float hit = fast::min((pictures[5].sample(samplers[4], (place + (slide * depth)), gradient2d(smearWide, smearHigh)).x * (1.0 - (depth / 1.60000002384185791015625))) * 0.89999997615814208984375, 1.0);
white += (exp(float3(-0.60000002384185791015625, -0.17000000178813934326171875, -0.0500000007450580596923828125) * depth) * (left * hit));
left *= (1.0 - hit);
}
for (int i_1 = 0; i_1 < _3354; i_1++)
{
float depth_1 = 0.5 + (1.10000002384185791015625 * float(i_1));
float hit_1 = pictures[5].sample(samplers[4], (((place.yx + (slide.yx * depth_1)) * 1.7000000476837158203125) + float2(0.37000000476837158203125 * float(i_1))), gradient2d(wide.yx * 1.7000000476837158203125, high.yx * 1.7000000476837158203125)).y * (0.60000002384185791015625 - (0.25 * float(i_1)));
white += (exp(float3(-0.60000002384185791015625, -0.17000000178813934326171875, -0.0500000007450580596923828125) * depth_1) * (left * hit_1));
left *= (1.0 - hit_1);
}
float clouds = pictures[5].sample(samplers[4], ((place * 0.60000002384185791015625) + ((slide * 0.60000002384185791015625) * 1.60000002384185791015625)), gradient2d(wide * 0.60000002384185791015625, high * 0.60000002384185791015625)).z;
float3 crack = fast::min((own * 2.5) + float3(0.0199999995529651641845703125), float3(0.75, 0.87999999523162841796875, 0.949999988079071044921875));
return mix(own, ((own * exp(float3(-0.60000002384185791015625, -0.17000000178813934326171875, -0.0500000007450580596923828125) * fast::max((clouds * 3.2000000476837158203125) - 0.60000002384185791015625, 0.0))) * left) + (white * crack), float3(part));
}

static inline __attribute__((always_inline))
float GetChance(thread const float2& cell)
{
uint2 at = uint2(int2(cell));
uint mixed = (at.x * 2654435761u) + ((at.y ^ (at.x >> uint(15))) * 2246822519u);
mixed = (mixed ^ (mixed >> uint(15))) * 3266489917u;
return float((mixed >> uint(8)) & 65535u) / 65535.0;
}

static inline __attribute__((always_inline))
float3 GetHills(thread const float2& at)
{
float2 cell = floor(at);
float2 part = at - cell;
float2 smooth_ = ((part * part) * part) * ((part * ((part * 6.0) - float2(15.0))) + float2(10.0));
float2 steep = ((part * 30.0) * part) * ((part * (part - float2(2.0))) + float2(1.0));
float2 param = cell;
float a = GetChance(param);
float2 param_1 = cell + float2(1.0, 0.0);
float b = GetChance(param_1);
float2 param_2 = cell + float2(0.0, 1.0);
float c = GetChance(param_2);
float2 param_3 = cell + float2(1.0);
float d = GetChance(param_3);
float both = ((a - b) - c) + d;
return float3(((a + ((b - a) * smooth_.x)) + ((c - a) * smooth_.y)) + ((both * smooth_.x) * smooth_.y), steep * (float2(b - a, c - a) + (smooth_.yx * both)));
}

static inline __attribute__((always_inline))
float GetPuddle(thread const float3& normal, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen)
{
float level0 = smoothstep(0.930000007152557373046875, 0.98500001430511474609375, normal.y);
if (level0 <= 0.0)
{
return 0.0;
}
float2 param = seen.xz / float2(11.0);
float large = GetHills(param).x;
if (_4599)
{
return level0 * smoothstep(0.0, 0.0599999986588954925537109375, large - mix(0.87000000476837158203125, 0.62000000476837158203125, boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].puddles));
}
float2 param_1 = (seen.zx / float2(3.7000000476837158203125)) + float2(7.0);
return level0 * smoothstep(0.0, 0.0599999986588954925537109375, ((large * 0.699999988079071044921875) + (GetHills(param_1).x * 0.300000011920928955078125)) - mix(0.810000002384185791015625, 0.569999992847442626953125, boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].puddles));
}

static inline __attribute__((always_inline))
uint GetSunKind(thread const uint& sun)
{
return (probed && (sun < 3u)) ? 0u : sun;
}

static inline __attribute__((always_inline))
float GetSunShadow(thread const uint& first, thread const uint& count, thread const uint& map, thread const float3& seen, thread const float3& normal, texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles)
{
float3 there = float3(0.0);
float outside = 0.0;
uint i = first;
for (; i < (first + count); i++)
{
there = float4x3(float3(boundTiles._all[i].toTile[0]), float3(boundTiles._all[i].toTile[1]), float3(boundTiles._all[i].toTile[2]), float3(boundTiles._all[i].toTile[3])) * float4(seen + ((normal * boundTiles._all[i].pixel) * 1.5), 1.0);
outside = fast::max(abs(there.x), abs(there.y));
bool _1109 = outside <= (1.0 - boundTiles._all[i].edge);
bool _1115;
if (_1109)
{
_1115 = there.z <= 1.0;
}
else
{
_1115 = _1109;
}
if (_1115)
{
break;
}
}
if (i == (first + count))
{
return 1.0;
}
float2 across = float2(int2(shadowMap.get_width(), shadowMap.get_height()));
float2 at = float2(boundTiles._all[i].corner) + (((there.xy * 0.5) + float2(0.5)) * boundTiles._all[i].size);
uint param = map;
float2 param_1 = at - float2(0.5);
float param_2 = there.z;
float2 param_3 = across;
uint param_4 = map;
float2 param_5 = at + float2(0.5);
float param_6 = there.z;
float2 param_7 = across;
float light = 0.5 * (Compare(param, param_1, param_2, param_3, shadowMap, shadowMapSmplr) + Compare(param_4, param_5, param_6, param_7, shadowMap, shadowMapSmplr));
if ((light > 0.0) && (light < 1.0))
{
uint param_8 = map;
float2 param_9 = at + float2(0.5, -0.5);
float param_10 = there.z;
float2 param_11 = across;
uint param_12 = map;
float2 param_13 = at + float2(-0.5, 0.5);
float param_14 = there.z;
float2 param_15 = across;
light = (0.5 * light) + (0.25 * (Compare(param_8, param_9, param_10, param_11, shadowMap, shadowMapSmplr) + Compare(param_12, param_13, param_14, param_15, shadowMap, shadowMapSmplr)));
}
float _1221;
if ((i + 1u) == (first + count))
{
_1221 = mix(light, 1.0, smoothstep(0.800000011920928955078125, 1.0 - boundTiles._all[i].edge, outside));
}
else
{
_1221 = light;
}
return _1221;
}

static inline __attribute__((always_inline))
float GetShadow(texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles, thread float3& facing, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen)
{
if (boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].numTiles == 0u)
{
return 1.0;
}
float3 normal = fast::normalize(facing + float3(0.0, 9.9999997473787516355514526367188e-06, 0.0));
float3 place = seen;
uint param = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].firstTile;
uint param_1 = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].numTiles;
uint param_2 = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].shadowMap;
float3 param_3 = place;
float3 param_4 = normal;
return GetSunShadow(param, param_1, param_2, param_3, param_4, shadowMap, shadowMapSmplr, boundTiles);
}

static inline __attribute__((always_inline))
float GetSun(thread const uint& sun, thread const float& open, thread const float& shadow)
{
float _554;
if (sun == 1u)
{
_554 = fast::max(open * shadow, 0.3499999940395355224609375);
}
else
{
_554 = shadow;
}
return _554;
}

static inline __attribute__((always_inline))
float GetLampShadow(thread const uint& number, thread const uint& map, thread const float3& seen, thread const float3& normal, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles)
{
float away = dot(float4(boundTiles._all[number].away), float4(seen, 1.0));
bool _1350 = away <= 0.0;
bool _1359;
if (!_1350)
{
_1359 = away >= boundTiles._all[number].depth;
}
else
{
_1359 = _1350;
}
if (_1359)
{
return 1.0;
}
float4 off = float4(seen + (((normal * boundTiles._all[number].pixel) * away) * 2.0), 1.0);
float3 there = (float4x3(float3(boundTiles._all[number].toTile[0]), float3(boundTiles._all[number].toTile[1]), float3(boundTiles._all[number].toTile[2]), float3(boundTiles._all[number].toTile[3])) * off) / float3(dot(float4(boundTiles._all[number].away), off));
float outside = fast::max(abs(there.x), abs(there.y));
bool _1404 = outside > (1.0 - boundTiles._all[number].edge);
bool _1411;
if (!_1404)
{
_1411 = there.z <= 0.0;
}
else
{
_1411 = _1404;
}
if (_1411)
{
return 1.0;
}
float2 across = float2(int2(pictures[4].get_width(), pictures[4].get_height()));
float2 at = float2(boundTiles._all[number].corner) + (((there.xy * 0.5) + float2(0.5)) * boundTiles._all[number].size);
float light = 0.0;
for (int j = 0; j < 4; j++)
{
uint param = map;
float2 param_1 = at + ((float2(float(j & 1), float(j >> 1)) - float2(0.5)) * 1.5);
float param_2 = there.z;
float2 param_3 = across;
light += Compare(param, param_1, param_2, param_3, shadowMap, shadowMapSmplr);
}
return mix(light * 0.25, 1.0, smoothstep(0.800000011920928955078125, 1.0 - boundTiles._all[number].edge, outside));
}

static inline __attribute__((always_inline))
float GetLamp(thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles, thread float3& facing, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen)
{
float _1612;
if (_1611)
{
_1612 = 1.0;
}
else
{
uint param = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].lampTile;
uint param_1 = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].shadowMap;
float3 param_2 = seen;
float3 param_3 = fast::normalize(facing + float3(0.0, 9.9999997473787516355514526367188e-06, 0.0));
_1612 = GetLampShadow(param, param_1, param_2, param_3, pictures, samplers, shadowMap, shadowMapSmplr, boundTiles);
}
return _1612;
}

static inline __attribute__((always_inline))
float GetLampLoss(thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles, thread float3& facing, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen, thread float4& lamp)
{
bool _5245;
if (byLamp)
{
_5245 = fast::max(lamp.x, fast::max(lamp.y, lamp.z)) > 0.0040000001899898052215576171875;
}
else
{
_5245 = byLamp;
}
float _5246;
if (_5245)
{
_5246 = 1.0 - GetLamp(pictures, samplers, shadowMap, shadowMapSmplr, boundTiles, facing, boundCameras, boundObjects, number, _1551, seen);
}
else
{
_5246 = 0.0;
}
return _5246;
}

static inline __attribute__((always_inline))
float4 GetFree(thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float4& gl_FragCoord, thread float& depthSlope)
{
bool _1661;
if (!_1647)
{
_1661 = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].occlusion == 4294967295u;
}
else
{
_1661 = _1647;
}
if (_1661)
{
return float4(1.0, 0.0, 0.0, 0.0);
}
float2 nearness = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].nearness;
float2 at = (gl_FragCoord.xy * 0.5) - float2(0.5);
float2 corner = floor(at);
float2 part = at - corner;
float here = (nearness.x * gl_FragCoord.z) + nearness.y;
float slope = abs(nearness.x) * depthSlope;
float2 place = (corner + float2(1.0)) / float2(int2(pictures[6].get_width(), pictures[6].get_height()));
float4 free = pictures[7].gather(samplers[0], place, int2(0), component::x);
float4 there = (pictures[6].gather(samplers[0], place, int2(0), component::x) * nearness.x) + float4(nearness.y);
float4 near = float4((1.0 - part.x) * part.y, part.x * part.y, part.x * (1.0 - part.y), (1.0 - part.x) * (1.0 - part.y));
float4 weights = near * fast::max(float4(1.0) - (abs(there - float4(here)) / float4((abs(here) * 0.0199999995529651641845703125) + (slope * 3.0))), float4(0.0));
float _all = dot(weights, float4(1.0)) + 0.001000000047497451305389404296875;
float3 light = float3(0.0);
if (hasBounces)
{
light = float3(dot(pictures[7].gather(samplers[0], place, int2(0), component::y), weights), dot(pictures[7].gather(samplers[0], place, int2(0), component::z), weights), dot(pictures[7].gather(samplers[0], place, int2(0), component::w), weights));
}
return float4(dot(free, weights) + 0.001000000047497451305389404296875, light) / float4(_all);
}

static inline __attribute__((always_inline))
float3 GetBounced(thread const float& free, thread const float3& own)
{
if (hasBounces)
{
return float3(free);
}
return fast::max(float3(free), ((((((own * 2.040400028228759765625) - float3(0.3323999941349029541015625)) * free) + (float3(0.6417000293731689453125) - (own * 4.79510021209716796875))) * free) + ((own * 2.755199909210205078125) + float3(0.69029998779296875))) * free);
}

static inline __attribute__((always_inline))
float3 GetFrom(thread const sProbeLight& light, thread const float3& normal)
{
float3 result;
for (int i = 0; i < 3; i++)
{
float _all = light._all[i];
float3 way = float3(light.x[i], light.y[i], light.z[i]);
float size = length(way);
if ((_all <= 9.9999999747524270787835121154785e-07) || (size <= 9.9999999747524270787835121154785e-07))
{
result[i] = fast::max(_all, 0.0);
continue;
}
float part = fast::min(size / _all, 0.999000012874603271484375);
float q = 0.5 + (0.5 * dot(way / float3(size), normal));
float p = 1.0 + (2.0 * part);
float a = (1.0 - part) / (1.0 + part);
result[i] = _all * (a + (((1.0 - a) * (p + 1.0)) * powr(fast::max(q, 0.0), p)));
}
return result;
}

static inline __attribute__((always_inline))
float3 GetEverywhere(thread const float3& across, thread const float3& facing, thread sProbeLight& around_, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen)
{
float3 toEye = fast::normalize(float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].eye) - seen);
float3 off = fast::normalize((across * ((dot(across, toEye) < 0.0) ? (-1.0) : 1.0)) + (toEye * 9.999999717180685365747194737196e-10));
float3 _1998;
if (dot(facing, facing) > 9.9999997473787516355514526367188e-05)
{
_1998 = fast::normalize(facing) * ((dot(facing, off) < 0.0) ? (-1.0) : 1.0);
}
else
{
_1998 = off;
}
float3 normal = _1998;
sProbeLight param = around_;
float3 param_1 = normal;
return GetFrom(param, param_1);
}

static inline __attribute__((always_inline))
float3 GetSky(thread const float3& always, thread const float3& x, thread const float3& y, thread const float3& z, thread const float3& facing, thread const float& open)
{
float size = length(facing);
if (size == 0.0)
{
return float3(1.0);
}
return mix(float3(1.0), fast::clamp(always + ((((x * facing.x) + (y * facing.y)) + (z * facing.z)) / float3(size)), float3(0.20000000298023223876953125), float3(2.0)), float3(open));
}

static inline __attribute__((always_inline))
float3 GetDarkUncut(thread const sLit& lit)
{
float3 without = lit.light - lit.lamps;
float3 _all = fast::clamp(without + lit.sun, float3(0.0), float3(1.0));
float3 dark = fast::min(fast::clamp(without, float3(0.0), float3(1.0)), _all * mix(1.0, 0.449999988079071044921875, lit.faces));
if (_1008)
{
dark += (_all * fast::max(0.119999997317790985107421875 - (dot(dark, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / fast::max(dot(_all, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 9.9999997473787516355514526367188e-05)), 0.0));
}
return fast::max(dark + lit.lamps, float3(0.0));
}

static inline __attribute__((always_inline))
float3 GetDark(thread const sLit& lit)
{
sLit param = lit;
return fast::min(GetDarkUncut(param), float3(1.0));
}

static inline __attribute__((always_inline))
float3 GetMirrored(thread const float3& straight, thread const float& roughness, thread const float& up)
{
float4 r = (float4(-1.0, -0.0274999998509883880615234375, -0.572000026702880859375, 0.02199999988079071044921875) * roughness) + float4(1.0, 0.0425000004470348358154296875, 1.03999996185302734375, -0.039999999105930328369140625);
float2 parts = (float2(-1.03999996185302734375, 1.03999996185302734375) * ((fast::min(r.x * r.x, exp2((-9.27999973297119140625) * up)) * r.x) + r.y)) + r.zw;
return fast::clamp((straight * parts.x) + float3(parts.y), float3(0.0), float3(1.0));
}

static inline __attribute__((always_inline))
float GetSolidNearness(thread const float2& at, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551)
{
int2 pixel = int2(round((at - float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStart)) / float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStep)));
return (((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].nearness)[0u] * pictures[6].read(uint2(pixel), 0).x) + ((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].nearness)[1u];
}

static inline __attribute__((always_inline))
float4 FindOnPicture(thread const float3& way, thread const float& roughness, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float4& gl_FragCoord, const device BoundMovements& boundMovements)
{
if ((boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].last == 4294967295u) || (roughness > 0.60000002384185791015625))
{
return float4(0.0);
}
float3 start = float3(float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStart) + (float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStep) * ((gl_FragCoord.xy * 0.5) - float2(0.5))), gl_FragCoord.z);
float4 ahead = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].toPicture * float4(way, 0.0);
float3 along = ahead.xyz - (start * ahead.w);
float3 side = float3(along > float3(0.0));
float3 edges = (mix(float3(-1.0, -1.0, 0.0), float3(1.0), side) - start) / select(along, float3(9.999999717180685365747194737196e-10), abs(along) < float3(9.999999717180685365747194737196e-10));
float most = fast::max(fast::min(edges.x, fast::min(edges.y, edges.z)), 0.0);
if (ahead.w > 0.0)
{
most = fast::min(most, 1.0 / ahead.w);
}
float pixels = length((along.xy * most) / float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStep));
float looks = fast::clamp(ceil(pixels / 12.0), 6.0, 32.0);
if (pixels < 2.0)
{
return float4(0.0);
}
float before = 0.0;
float found = -1.0;
bool wasBehind = false;
float turn = fract(52.98291778564453125 * fract(dot(gl_FragCoord.xy + (fract(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].jitter * 5077.0) * 64.0), float2(0.067110560834407806396484375, 0.005837149918079376220703125))));
for (int i = 0; (i < int(looks)) && (found < 0.0); i++)
{
float part = (float(i) + turn) / looks;
float now = ((most * part) * part) * 0.999000012874603271484375;
float3 at = start + (along * now);
float2 param = at.xy;
bool isBehind = GetSolidNearness(param, pictures, samplers, boundCameras, boundObjects, number, _1551) > (((((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].nearness)[0u] * at.z) + ((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].nearness)[1u]) * 1.0030000209808349609375);
if (isBehind && (!wasBehind))
{
float front = before;
float behind = now;
for (int j = 0; j < 6; j++)
{
float middle = (front + behind) * 0.5;
float3 there = start + (along * middle);
float2 param_1 = there.xy;
if (GetSolidNearness(param_1, pictures, samplers, boundCameras, boundObjects, number, _1551) > (((((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].nearness)[0u] * there.z) + ((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].nearness)[1u]) * 1.0030000209808349609375))
{
behind = middle;
}
else
{
front = middle;
}
}
float3 there_1 = start + (along * behind);
float2 param_2 = there_1.xy;
if (GetSolidNearness(param_2, pictures, samplers, boundCameras, boundObjects, number, _1551) < (((((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].nearness)[0u] * there_1.z) + ((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].nearness)[1u]) * 1.03299999237060546875))
{
found = behind;
}
}
wasBehind = isBehind;
before = now;
}
if (found < 0.0)
{
return float4(0.0);
}
float3 hit = start + (along * found);
float4 old = float4x4(float4(boundMovements._all[boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].movement].toBefore[0]), float4(boundMovements._all[boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].movement].toBefore[1]), float4(boundMovements._all[boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].movement].toBefore[2]), float4(boundMovements._all[boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].movement].toBefore[3])) * float4(hit.xy, hit.z - 1.0, 1.0);
if (old.w <= 0.0)
{
return float4(0.0);
}
float2 there_2 = old.xy / float2(old.w);
float2 size = float2(int2(pictures[8].get_width(), pictures[8].get_height()));
float2 edge = float2(1.0) - fast::max(abs(hit.xy), abs(there_2));
float sure = fast::clamp(fast::min(edge.x, edge.y) * 8.0, 0.0, 1.0);
if (sure <= 0.0)
{
return float4(0.0);
}
float here = 1.0 / gl_FragCoord.w;
float _distance = (found * here) / fast::max(1.0 - (ahead.w * found), 9.9999999747524270787835121154785e-07);
float depth = here + (ahead.w * _distance);
float focal = length(float3(((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].toPicture[0])[0u], ((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].toPicture[1])[0u], ((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].toPicture[2])[0u]));
float wide = fast::min((((roughness * roughness) * _distance) * focal) / (fast::max(depth, 9.9999997473787516355514526367188e-05) * ((device float*)&boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStep)[0u]), 24.0) * 2.0;
float2 middle_1 = (((there_2 - float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStart)) / float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStep)) * 2.0) + float2(1.0);
float2 low = (((float2(-1.0) - float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStart)) / float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStep)) * 2.0) + float2(1.5);
float2 high = (((float2(1.0) - float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStart)) / float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStep)) * 2.0) + float2(0.5);
float3 light = float3(0.0);
float3 _2887;
for (int i_1 = 0; i_1 < 8; i_1++)
{
float around = float(i_1) * 2.3999631404876708984375;
float far = sqrt((float(i_1) + 0.5) / 8.0) * wide;
float3 one = pictures[8].sample(samplers[0], (fast::clamp(middle_1 + (float2(cos(around), sin(around)) * far), low, high) / size), level(0.0)).xyz;
if (any(isnan(one)))
{
_2887 = float3(0.0);
}
else
{
_2887 = fast::clamp(one, float3(0.0), float3(4.0));
}
light += _2887;
}
return float4(light / float3(8.0), sure);
}

static inline __attribute__((always_inline))
float3 GetSurroundings(thread const float3& way, thread const float& roughness, thread const float3& everywhere, thread sProbeLight& around_, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread const array<texturecube<float>, 24>& cubes, thread float& open)
{
float3 _2068;
if (probed)
{
sProbeLight param = around_;
float3 param_1 = way;
_2068 = GetFrom(param, param_1);
}
else
{
float3 param_2 = float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].sky[0]);
float3 param_3 = float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].sky[1]);
float3 param_4 = float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].sky[2]);
float3 param_5 = float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].sky[3]);
float3 param_6 = way;
float param_7 = 1.0;
_2068 = everywhere * GetSky(param_2, param_3, param_4, param_5, param_6, param_7);
}
float3 comes = _2068;
float3 sky = comes;
bool _2131 = boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].skyCube != 4294967295u;
bool _2138;
if (_2131)
{
_2138 = way.y > (-0.1500000059604644775390625);
}
else
{
_2138 = _2131;
}
if (_2138)
{
float size = float(int2(cubes[1].get_width(), cubes[1].get_height()).x);
float level0 = log2(fast::max(((roughness * roughness) * size) * 1.2999999523162841796875, 1.0));
float3 side = float3(-way.z, -way.y, way.x);
float3 there = cubes[1].sample(samplers[0], side, level(level0)).xyz;
if (probed)
{
float3 whole = cubes[1].sample(samplers[0], side, level(fast::max(level0, log2(size) - 1.0))).xyz;
there *= fast::min(dot(comes, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / fast::max(dot(whole, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 9.9999997473787516355514526367188e-05), 1.0);
}
sky = mix(sky, there, float3(smoothstep(-0.1500000059604644775390625, 0.0500000007450580596923828125, way.y)));
}
float3 _2220;
if (probed)
{
_2220 = sky;
}
else
{
_2220 = mix(everywhere, sky, float3(open));
}
return _2220;
}

static inline __attribute__((always_inline))
float3 GetReflected(thread float3& flatNormal, thread const float3& straight, thread const float& roughness, thread const float& free, thread const float3& everywhere, thread float3& part, thread sProbeLight& around_, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, thread float3& facing, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen, thread float4& gl_FragCoord, thread const array<texturecube<float>, 24>& cubes, thread float& open, const device BoundMovements& boundMovements)
{
float3 toEye = fast::normalize(float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].eye) - seen);
flatNormal *= ((dot(flatNormal, toEye) < 0.0) ? (-1.0) : 1.0);
float3 _2935;
if (dot(facing, facing) > 9.9999997473787516355514526367188e-05)
{
_2935 = fast::normalize(facing) * ((dot(facing, flatNormal) < 0.0) ? (-1.0) : 1.0);
}
else
{
_2935 = fast::normalize(flatNormal + (toEye * 9.999999717180685365747194737196e-10));
}
float3 normal = _2935;
float up = dot(normal, toEye);
if (up < 0.00200000009499490261077880859375)
{
normal = fast::normalize(normal + (toEye * (0.00200000009499490261077880859375 - up)));
up = fast::max(dot(normal, toEye), 0.00200000009499490261077880859375);
}
float3 param = straight;
float param_1 = roughness;
float param_2 = up;
part = GetMirrored(param, param_1, param_2);
float3 way = reflect(-toEye, normal);
float _2988;
if (roughness < 0.20000000298023223876953125)
{
_2988 = 1.0;
}
else
{
_2988 = smoothstep(0.0599999986588954925537109375, 0.100000001490116119384765625, fast::max(part.x, fast::max(part.y, part.z)));
}
float worth = _2988;
float4 _3007;
if (worth > 0.0)
{
float3 param_3 = way;
float param_4 = roughness;
_3007 = FindOnPicture(param_3, param_4, pictures, samplers, boundCameras, boundObjects, number, _1551, gl_FragCoord, boundMovements);
}
else
{
_3007 = float4(0.0);
}
float4 shown_1 = _3007;
shown_1.w *= worth;
float open_ = fast::clamp((powr(up + free, exp2((((-16.0) * roughness) * roughness) - 1.0)) - 1.0) + free, 0.0, 1.0);
float3 light = shown_1.xyz;
if (shown_1.w < 1.0)
{
float3 param_5 = way;
float param_6 = roughness;
float3 param_7 = everywhere;
)metal",
R"metal(float3 rest = GetSurroundings(param_5, param_6, param_7, around_, samplers, boundCameras, boundObjects, number, _1551, cubes, open) * open_;
light = mix(rest, shown_1.xyz, float3(shown_1.w));
}
return light * part;
}

static inline __attribute__((always_inline))
float2 GetRings(thread const float2& at, thread const float& pixel, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551)
{
float seen_ = 1.0 - smoothstep(0.01200000010430812835693359375, 0.0599999986588954925537109375, pixel);
float2 _all = float2(0.0);
if (seen_ <= 0.0)
{
return _all;
}
for (int i = 0; i < 3; i++)
{
float2 grid = (at / float2(0.89999997615814208984375)) + (float2(0.37000000476837158203125, 0.61000001430511474609375) * float(i));
float2 cell = floor(grid);
float2 own = cell + (float2(57.0, 131.0) * float(i));
float2 param = own;
float now = (boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].time * 1.5) + (GetChance(param) * 7.0);
float turn = floor(now);
float age = now - turn;
float2 param_1 = own + (float2(13.0, 7.0) * turn);
float2 param_2 = (own + (float2(5.0, 17.0) * turn)) + float2(3.0);
float2 middle = float2(0.3499999940395355224609375) + (float2(GetChance(param_1), GetChance(param_2)) * 0.300000011920928955078125);
float2 way = (grid - cell) - middle;
float far = length(way);
float wave = far - (age * 0.300000011920928955078125);
_all += ((way / float2(fast::max(far, 0.001000000047497451305389404296875))) * ((sin(wave * 80.0) * exp(((-wave) * wave) * 700.0)) * (1.0 - age)));
}
return _all * (seen_ * 0.180000007152557373046875);
}

static inline __attribute__((always_inline))
float3 GetWetShine(thread const float3& normal, thread const float& puddle, thread const float& pixel, thread const float& free, thread const float3& everywhere, thread float& part, thread sProbeLight& around_, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen, thread float4& gl_FragCoord, thread const array<texturecube<float>, 24>& cubes, thread float& open, const device BoundMovements& boundMovements)
{
float3 toEye = fast::normalize(float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].eye) - seen);
float3 off = normal;
if (puddle > 0.0)
{
float2 _4671;
if (_4670)
{
float2 param = seen.xz;
float param_1 = pixel;
_4671 = GetRings(param, param_1, boundCameras, boundObjects, number, _1551);
}
else
{
_4671 = float2(0.0);
}
float2 rings = _4671;
off = fast::normalize(mix(normal, float3(-rings.x, 1.0, -rings.y), float3(puddle)));
}
float up = fast::max(dot(off, toEye), 0.00200000009499490261077880859375);
float roughness = mix(0.4000000059604644775390625, 0.0500000007450580596923828125, puddle);
float3 param_2 = float3(0.0199999995529651641845703125);
float param_3 = roughness;
float param_4 = up;
part = GetMirrored(param_2, param_3, param_4).x * mix(0.550000011920928955078125, 1.0, puddle);
float3 way = reflect(-toEye, off);
way = fast::normalize(float3(way.x, fast::max(way.y, 0.0199999995529651641845703125), way.z));
if (_4728)
{
float3 _4733;
if (puddle > 0.300000011920928955078125)
{
float3 param_5 = way;
float param_6 = roughness;
float3 param_7 = everywhere;
_4733 = GetSurroundings(param_5, param_6, param_7, around_, samplers, boundCameras, boundObjects, number, _1551, cubes, open);
}
else
{
float3 param_8 = float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].sky[0]);
float3 param_9 = float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].sky[1]);
float3 param_10 = float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].sky[2]);
float3 param_11 = float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].sky[3]);
float3 param_12 = way;
float param_13 = 1.0;
_4733 = everywhere * GetSky(param_8, param_9, param_10, param_11, param_12, param_13);
}
return _4733 * (free * part);
}
bool _4794 = puddle > 0.300000011920928955078125;
bool _4800;
if (_4794)
{
_4800 = part > 0.02999999932944774627685546875;
}
else
{
_4800 = _4794;
}
float4 _4801;
if (_4800)
{
float3 param_14 = way;
float param_15 = roughness;
_4801 = FindOnPicture(param_14, param_15, pictures, samplers, boundCameras, boundObjects, number, _1551, gl_FragCoord, boundMovements);
}
else
{
_4801 = float4(0.0);
}
float4 shown_ = _4801;
float _4812 = shown_.w;
float4 _4813 = shown_;
float3 _4815 = _4813.xyz * _4812;
shown_.x = _4815.x;
shown_.y = _4815.y;
shown_.z = _4815.z;
float2 side = float2(0.5) - float2(int2(gl_FragCoord.xy) & int2(1));
shown_ += (dfdx(shown_) * side.x);
shown_ += (dfdy(shown_) * side.y);
shown_ = fast::max(shown_, float4(0.0));
float3 param_16 = way;
float param_17 = roughness;
float3 param_18 = everywhere;
return (((GetSurroundings(param_16, param_17, param_18, around_, samplers, boundCameras, boundObjects, number, _1551, cubes, open) * free) * (1.0 - fast::min(shown_.w, 1.0))) + shown_.xyz) * part;
}

static inline __attribute__((always_inline))
float2 GetWaves(thread const float2& at, thread const float& pixel, thread float& left, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551)
{
float2 _all = float2(0.0);
float2x2 way = float2x2(float2(1.0, 0.0), float2(0.0, 1.0));
float size = 16.0;
left = 0.0;
for (int i = 0; i < 5; i++)
{
float seen_ = 1.0 - smoothstep(0.25, 1.0, pixel / size);
float2 moved = ((float2(0.310000002384185791015625, 0.17000000178813934326171875) * boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].time) * sqrt(size)) * ((spvSMod(i, 2) == 0) ? 1.0 : (-1.2999999523162841796875));
if (seen_ > 0.0)
{
float2 param = ((way * at) + moved) / float2(size);
_all += (((transpose(way) * GetHills(param).yz) * seen_) * ((i == 0) ? 0.5 : 1.0));
}
left += (1.0 - seen_);
way = float2x2(float2(0.800000011920928955078125, 0.60000002384185791015625), float2(-0.60000002384185791015625, 0.800000011920928955078125)) * way;
size *= 0.4699999988079071044921875;
}
left *= 0.20000000298023223876953125;
return _all * 0.1599999964237213134765625;
}

static inline __attribute__((always_inline))
float4 GetWater(thread const float3& body, thread float& alpha, thread const bool& ends, thread const float3& everywhere, thread const float3& white, thread sProbeLight& around_, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, thread float3& facing, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _1551, thread float3& seen, thread float4& gl_FragCoord, thread const array<texturecube<float>, 24>& cubes, thread float& open, const device BoundMovements& boundMovements)
{
float3 toEye = fast::normalize(float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].eye) - seen);
float3 _4138;
if (dot(facing, facing) > 9.9999997473787516355514526367188e-05)
{
_4138 = fast::normalize(facing);
}
else
{
_4138 = float3(0.0, 1.0, 0.0);
}
float3 plane = _4138;
plane *= ((dot(plane, toEye) < 0.0) ? (-1.0) : 1.0);
float pixel = fast::max(length(dfdx(seen.xz)), length(dfdy(seen.xz)));
float2 param = seen.xz;
float param_1 = pixel;
float param_2;
float2 _4171 = GetWaves(param, param_1, param_2, boundCameras, boundObjects, number, _1551);
float left = param_2;
float2 waves = _4171;
float3 normal = fast::normalize(plane - float3(waves.x, 0.0, waves.y));
float up = fast::clamp(fast::max(dot(normal, toEye), 0.0) + 0.1599999964237213134765625, 0.0, 1.0);
float3 way = reflect(-toEye, normal);
way = fast::normalize(float3(way.x, abs(way.y) + 0.07999999821186065673828125, way.z));
float roughness = 0.0500000007450580596923828125 + (left * 0.1500000059604644775390625);
float3 param_3 = way;
float param_4 = roughness;
float4 shown_ = FindOnPicture(param_3, param_4, pictures, samplers, boundCameras, boundObjects, number, _1551, gl_FragCoord, boundMovements);
float3 param_5 = way;
float param_6 = roughness;
float3 param_7 = everywhere;
float3 there = mix(GetSurroundings(param_5, param_6, param_7, around_, samplers, boundCameras, boundObjects, number, _1551, cubes, open), shown_.xyz, float3(shown_.w));
float mirrored = 0.0199999995529651641845703125 + (0.980000019073486328125 * powr(1.0 - up, 5.0));
float foam = 0.0;
float _4241;
if (ends)
{
_4241 = smoothstep(0.0, 1.0, alpha);
}
else
{
_4241 = 1.0;
}
float there_ = _4241;
if (boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].occlusion != 4294967295u)
{
float here = 1.0 / gl_FragCoord.w;
float2 param_8 = float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStart) + (float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].smallStep) * ((gl_FragCoord.xy * 0.5) - float2(0.5)));
float ground = 1.0 / fast::max(GetSolidNearness(param_8, pictures, samplers, boundCameras, boundObjects, number, _1551), 9.9999999747524270787835121154785e-07);
float through = fast::max((ground / here) - 1.0, 0.0) * distance(float3(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].eye), seen);
float deep = through * abs(toEye.y);
there_ = mix(1.0, there_, smoothstep(0.5, 2.0, deep));
alpha = mix(alpha, 1.0, 0.5) * (1.0 - exp((-through) / 2.5));
float2 param_9 = (seen.xz * 2.2999999523162841796875) + float2(boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].time * 0.3499999940395355224609375, 0.0);
float2 param_10 = (seen.zx * 5.099999904632568359375) - float2(0.0, boundCameras._all[boundObjects._all[min(number, _1551.lastObject)].camera].time * 0.5);
float edge = (GetHills(param_9).x * 0.60000002384185791015625) + (GetHills(param_10).x * 0.4000000059604644775390625);
foam = (smoothstep(0.0, 0.25, edge - (deep / 0.699999988079071044921875)) * smoothstep(0.0, 0.039999999105930328369140625, deep)) * 0.800000011920928955078125;
}
float _all = 1.0 - ((1.0 - alpha) * (1.0 - mirrored));
float4 colour_ = float4((((body * alpha) * (1.0 - mirrored)) + (there * mirrored)) / float3(fast::max(_all, 0.001000000047497451305389404296875)), _all);
float4 _4404 = colour_;
float _4407 = colour_.w;
float3 _4412 = mix(_4404.xyz * _4407, white, float3(foam));
colour_.x = _4412.x;
colour_.y = _4412.y;
colour_.z = _4412.z;
colour_.w = mix(colour_.w, 1.0, foam);
float _4425 = colour_.w;
float4 _4427 = colour_;
float3 _4430 = _4427.xyz / float3(fast::max(_4425, 0.001000000047497451305389404296875));
colour_.x = _4430.x;
colour_.y = _4430.y;
colour_.z = _4430.z;
colour_.w *= there_;
return colour_;
}

static inline __attribute__((always_inline))
float3 ShowSurface(thread const float3& picture, thread const float3& facing, thread const uint& number)
{
if (_1484)
{
return (facing * 0.5) + float3(0.5);
}
if (_1492)
{
float3 _1498;
if (number == 4294967295u)
{
_1498 = float3(0.5);
}
else
{
_1498 = unpack_unorm4x8_to_float((number + 1u) * 2654435761u).xyz;
}
return _1498;
}
return picture;
}

fragment main0_out main0(main0_in in [[stage_in]], const device BoundLights& boundLights [[buffer(4)]], const device BoundTiles& boundTiles [[buffer(6)]], const device BoundCameras& boundCameras [[buffer(1)]], const device BoundObjects& boundObjects [[buffer(2)]], constant Places& _1551 [[buffer(0)]], const device BoundMovements& boundMovements [[buffer(8)]], const device BoundMaterials& boundMaterials [[buffer(3)]], array<texture2d<float>, 24> pictures [[texture(0)]], texture2d<float> shadowMap [[texture(48)]], array<texturecube<float>, 24> cubes [[texture(24)]], array<sampler, 11> samplers [[sampler(0)]], sampler shadowMapSmplr [[sampler(11)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
sProbeLight around_ = sProbeLight{ float3(0.0), float3(0.0), float3(0.0), float3(0.0), 0.0 };
float depthSlope = fwidth(gl_FragCoord.z);
float unevenness = GetUnevenness(in.facing);
float3 param = in.shade.xyz;
float4 light = float4(FromVertex(param), in.shade.w);
float4 plain = pictures[0].sample(samplers[9], in.place, bias(finer));
float3 facing = in.facing;
float4 change = float4(1.0);
if (_5307)
{
float2 right = dfdx(in.place) * exp2(finer);
float2 down = dfdy(in.place) * exp2(finer);
bool isMapped = boundMaterials._all[min(in.material, _1551.lastMaterial)].bumpPicture != 4294967295u;
uint _5331;
if (isMapped)
{
_5331 = boundMaterials._all[min(in.material, _1551.lastMaterial)].bumpPicture;
}
else
{
_5331 = boundMaterials._all[min(in.material, _1551.lastMaterial)].picture;
}
uint from = _5331;
int2 _5351;
if (from == 2u)
{
_5351 = int2(pictures[2].get_width(), pictures[2].get_height());
}
else
{
_5351 = int2(pictures[0].get_width(), pictures[0].get_height());
}
float2 size = float2(_5351);
float2 param_1 = right;
float2 param_2 = down;
float2 param_3 = size;
sLie lie = FindLie(param_1, param_2, param_3, boundCameras, boundObjects, in.number, _1551, in.seen);
float fade = fast::clamp(1.5 - (lie.away * 0.4000000059604644775390625), 0.0, 1.0);
float high = ((device float*)&boundMaterials._all[min(in.material, _1551.lastMaterial)].heights)[0u];
float2 at = in.place;
if (_5395 && (fade > 0.0))
{
float wide = fast::max(4.0 / fast::max(lie.away, 0.001000000047497451305389404296875), 1.0);
uint param_4 = 0u;
uint param_5 = boundMaterials._all[min(in.material, _1551.lastMaterial)].pictureSampler;
float2 param_6 = in.place;
float2 param_7 = right * wide;
float2 param_8 = down * wide;
uint param_9 = 0u;
uint param_10 = boundMaterials._all[min(in.material, _1551.lastMaterial)].pictureSampler;
float2 param_11 = in.place;
float2 param_12 = float2(1.0, 0.0);
float2 param_13 = float2(0.0, 1.0);
sLie param_14 = lie;
float2 param_15 = size;
float param_16 = GetHeight(param_4, param_5, param_6, param_7, param_8, pictures, samplers) * high;
float param_17 = GetHeight(param_9, param_10, param_11, param_12, param_13, pictures, samplers) * high;
at += (Shift(param_14, param_15, param_16, param_17, boundCameras, boundObjects, in.number, _1551, in.seen) * fade);
plain = pictures[0].sample(samplers[9], at, gradient2d(right, down));
}
bool _5464 = fade > 0.0;
bool _5471;
if (_5464)
{
_5471 = dot(facing, facing) > 9.9999997473787516355514526367188e-05;
}
else
{
_5471 = _5464;
}
if (_5471)
{
float2 _5476;
if (isMapped)
{
uint param_18 = 2u;
uint param_19 = boundMaterials._all[min(in.material, _1551.lastMaterial)].pictureSampler;
float2 param_20 = at;
float2 param_21 = right;
float2 param_22 = down;
_5476 = GetMapped(param_18, param_19, param_20, param_21, param_22, pictures, samplers) * 0.4000000059604644775390625;
}
else
{
uint param_23 = 0u;
uint param_24 = boundMaterials._all[min(in.material, _1551.lastMaterial)].pictureSampler;
float2 param_25 = at;
float2 param_26 = right;
float2 param_27 = down;
float2 param_28 = size;
float param_29 = lie.away;
_5476 = GetSlope(param_23, param_24, param_25, param_26, param_27, param_28, param_29, pictures, samplers) * 10.0;
}
float2 slope = _5476;
float3 normal = fast::normalize(facing);
sLie param_30 = lie;
float3 param_31 = normal;
float2 param_32 = (slope * high) * fade;
float3 bent = Bend(param_30, param_31, param_32);
float3 param_33 = normal;
float3 param_34 = bent;
change = GetChange(param_33, param_34, in.toSun, in.skyAlways, in.skyX, in.skyY, in.skyZ);
facing = bent * length(facing);
}
}
float4 flatSecond = pictures[1].sample(samplers[10], in.secondPlace.xy);
float4 cubeSecond = cubes[0].sample(samplers[10], in.secondPlace);
float4 around = (boundMaterials._all[min(in.material, _1551.lastMaterial)].secondIsCube != 0u) ? cubeSecond : flatSecond;
float3 param_35 = plain.xyz;
float3 _5574 = FromTexture(param_35);
plain.x = _5574.x;
plain.y = _5574.y;
plain.z = _5574.z;
float3 param_36 = around.xyz;
float3 _5584 = FromTexture(param_36);
around.x = _5584.x;
around.y = _5584.y;
around.z = _5584.z;
if (_5592)
{
float3 param_37 = plain.xyz;
out.colour = GetMark(param_37, pictures, samplers, boundLights, shadowMap, shadowMapSmplr, boundTiles, boundCameras, boundObjects, in.number, _1551, in.seen, in.shade, boundMaterials, in.material, in.haze);
return out;
}
if (_5602)
{
uint _5609 = min(in.material, _1551.lastMaterial);
float3 param_38 = plain.xyz;
float3 strong = fast::clamp(float3(boundMaterials._all[_5609].glow[0], boundMaterials._all[_5609].glow[1], boundMaterials._all[_5609].glow[2]) * ToSeen(param_38), float3(0.0), float3(1.0));
float part = fast::max(strong.x, fast::max(strong.y, strong.z)) * in.haze.w;
out.colour = float4(mix(float3(boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].camera].horizon), float3(dot(float3(boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].camera].horizon), float3(0.3333333432674407958984375))), float3(0.5)) * part, part);
return out;
}
if (_5661)
{
float3 own = fast::clamp(plain.xyz * light.xyz, float3(0.0), float3(1.0));
float part_1 = fast::max(own.x, fast::max(own.y, own.z));
float3 _5695;
if (boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].normal].numTiles == 0u)
{
_5695 = in.sun;
}
else
{
uint param_39 = boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].normal].firstTile;
uint param_40 = boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].normal].numTiles;
uint param_41 = boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].normal].shadowMap;
float3 param_42 = in.seen;
_5695 = in.sun * GetSunInAir(param_39, param_40, param_41, param_42, pictures, samplers, shadowMap, shadowMapSmplr, boundTiles);
}
float3 lit = own * (in.gloss + _5695);
out.colour = float4((lit * in.haze.w) + (in.haze.xyz * part_1), part_1) * GetThickness(pictures, samplers, boundCameras, boundObjects, in.number, _1551, gl_FragCoord, in.open);
return out;
}
if (_5753)
{
uint _5761 = min(in.number, _1551.lastObject);
float3x3 turned = float3x3(float3(boundObjects._all[_5761].world[0]), float3(boundObjects._all[_5761].world[1]), float3(boundObjects._all[_5761].world[2]));
float size_1 = fast::max(length(turned[0]), 9.9999999747524270787835121154785e-07);
float3x3 back = transpose(turned) * (1.0 / (size_1 * size_1));
float3 right_1 = dfdx(in.seen);
float3 down_1 = dfdy(in.seen);
float3 param_43 = plain.xyz;
float param_44 = 0.75;
float3 param_45 = (back * (in.seen - float3(boundObjects._all[min(in.number, _1551.lastObject)].world[3]))) * size_1;
float3 param_46 = (back * right_1) * size_1;
float3 param_47 = (back * down_1) * size_1;
float3 param_48 = fast::normalize((back * cross(right_1, down_1)) + float3(0.0, 9.9999999600419720025001879548654e-13, 0.0));
float3 param_49 = fast::normalize(back * (float3(boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].camera].eye) - in.seen));
float3 _5838 = GetIce(param_43, param_44, param_45, param_46, param_47, param_48, param_49, pictures, samplers, boundCameras, boundObjects, in.number, _1551, in.seen);
plain.x = _5838.x;
plain.y = _5838.y;
plain.z = _5838.z;
}
float3 shine = float3(0.0);
float3 level0 = float3(0.0, 1.0, 0.0);
float puddle = 0.0;
float pixel = 0.0;
if (_5849)
{
pixel = fast::max(length(dfdx(in.seen.xz)), length(dfdy(in.seen.xz)));
level0 = fast::normalize(facing + float3(0.0, 9.9999997473787516355514526367188e-06, 0.0));
float3 param_50 = level0;
puddle = GetPuddle(param_50, boundCameras, boundObjects, in.number, _1551, in.seen);
}
bool _5873;
if (_5867)
{
_5873 = in.isLit != 0u;
}
else
{
_5873 = _5867;
}
if (_5873)
{
uint param_51 = boundMaterials._all[min(in.material, _1551.lastMaterial)].sun;
uint kind = GetSunKind(param_51);
float4 own_1 = mix(float4(boundMaterials._all[min(in.material, _1551.lastMaterial)].diffuse), in.shade, float4(((device float*)&boundMaterials._all[min(in.material, _1551.lastMaterial)].ambient)[3u]));
bool _5922;
if (probed)
{
bool _5910 = boundMaterials._all[min(in.material, _1551.lastMaterial)].sun == 1u;
bool _5921;
if (!_5910)
{
_5921 = boundMaterials._all[min(in.material, _1551.lastMaterial)].sun == 2u;
}
else
{
_5921 = _5910;
}
_5922 = _5921;
}
else
{
_5922 = probed;
}
if (_5922)
{
uint _5928 = min(in.material, _1551.lastMaterial);
own_1.x = float3(boundMaterials._all[_5928].diffuse[0], boundMaterials._all[_5928].diffuse[1], boundMaterials._all[_5928].diffuse[2]).x;
own_1.y = float3(boundMaterials._all[_5928].diffuse[0], boundMaterials._all[_5928].diffuse[1], boundMaterials._all[_5928].diffuse[2]).y;
own_1.z = float3(boundMaterials._all[_5928].diffuse[0], boundMaterials._all[_5928].diffuse[1], boundMaterials._all[_5928].diffuse[2]).z;
}
bool shaded = (boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].camera].numTiles != 0u) && (kind < 2u);
float shadow = 1.0;
bool _5953;
if (shines)
{
_5953 = shaded;
}
else
{
_5953 = fast::max(in.sun.x, fast::max(in.sun.y, in.sun.z)) > 0.00200000009499490261077880859375;
}
if (_5953)
{
uint param_52 = kind;
float param_53 = in.open;
float param_54 = GetShadow(shadowMap, shadowMapSmplr, boundTiles, in.facing, boundCameras, boundObjects, in.number, _1551, in.seen);
shadow = GetSun(param_52, param_53, param_54);
}
float3 _5978;
if (shines)
{
_5978 = float3(0.0);
}
else
{
_5978 = in.lamp.xyz * GetLampLoss(pictures, samplers, shadowMap, shadowMapSmplr, boundTiles, in.facing, boundCameras, boundObjects, in.number, _1551, in.seen, in.lamp);
}
float3 lost = _5978;
float4 around_1 = GetFree(pictures, samplers, boundCameras, boundObjects, in.number, _1551, gl_FragCoord, depthSlope);
if (_5989)
{
float4 _5995 = plain;
float3 _5997 = _5995.xyz * mix(0.7200000286102294921875, 0.5, puddle);
plain.x = _5997.x;
plain.y = _5997.y;
plain.z = _5997.z;
}
float param_55 = around_1.x;
float3 param_56 = fast::clamp(plain.xyz, float3(0.0), float3(1.0));
float3 free = GetBounced(param_55, param_56);
float3 param_57 = in.gloss;
float3 everywhere = ToLight(param_57);
if (probed)
{
float3 param_58 = cross(dfdx(in.seen), dfdy(in.seen));
float3 param_59 = facing;
everywhere = GetEverywhere(param_58, param_59, around_, boundCameras, boundObjects, in.number, _1551, in.seen) * free;
float4 _6033 = around_1;
float3 param_60 = fast::clamp(own_1.xyz, float3(0.0), float3(1.0));
float3 _6043 = (everywhere + _6033.yzw) * ToLight(param_60);
around_1.y = _6043.x;
around_1.z = _6043.y;
around_1.w = _6043.z;
free = float3(1.0);
}
float3 _6051;
if (shines)
{
_6051 = float3(0.0);
}
else
{
_6051 = (in.gloss - in.lamp.xyz) * (float3(1.0) - free);
}
float3 _6065;
if (shines)
{
_6065 = float3(1.0);
}
else
{
_6065 = change.xyz;
}
float3 _6073;
if (shines)
{
_6073 = float3(0.0);
}
else
{
_6073 = around_1.yzw;
}
light = float4(((((in.gloss - _6051) * _6065) + _6073) - lost) + (((in.sun + (lost * in.lamp.w)) * shadow) * change.w), fast::clamp(own_1.w, 0.0, 1.0));
if (shines)
{
float _6106;
if (mirrors)
{
_6106 = 1.0 - boundMaterials._all[min(in.material, _1551.lastMaterial)].polish;
}
else
{
_6106 = boundMaterials._all[min(in.material, _1551.lastMaterial)].roughness;
}
float roughness = _6106;
float3 _6137;
if (probed || (kind > 1u))
{
_6137 = float3(1.0);
}
else
{
float3 param_61 = float3(boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].camera].sky[0]);
float3 param_62 = float3(boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].camera].sky[1]);
float3 param_63 = float3(boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].camera].sky[2]);
float3 param_64 = float3(boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].camera].sky[3]);
float3 param_65 = facing;
float param_66 = in.open;
_6137 = GetSky(param_61, param_62, param_63, param_64, param_65, param_66);
}
float _6187;
if (byLamp)
{
_6187 = boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].camera].lamp;
}
else
{
_6187 = 0.0;
}
float _6199;
if (shines)
{
_6199 = GetLamp(pictures, samplers, shadowMap, shadowMapSmplr, boundTiles, in.facing, boundCameras, boundObjects, in.number, _1551, in.seen);
}
else
{
_6199 = 1.0;
}
uint param_67 = boundObjects._all[min(in.number, _1551.lastObject)].firstLight;
int param_68 = boundObjects._all[min(in.number, _1551.lastObject)].numLights;
float3 param_69 = in.gloss;
float3 param_70 = _6137 * free;
float3 param_71 = own_1.xyz;
float param_72 = in.open;
bool param_73 = shaded;
bool param_74 = kind == 1u;
float param_75 = shadow;
float param_76 = _6187;
float param_77 = _6199;
float3 param_78 = facing;
float3 param_79 = in.seen;
float3 param_80 = float3(boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].camera].eye);
float3 param_81 = plain.xyz;
float param_82 = unevenness;
float param_83 = roughness;
float param_84 = boundMaterials._all[min(in.material, _1551.lastMaterial)].metal;
bool param_85 = true;
sLit lit_1 = GetLight(param_67, param_68, param_69, param_70, param_71, param_72, param_73, param_74, param_75, param_76, param_77, param_78, param_79, param_80, param_81, param_82, param_83, param_84, param_85, boundLights);
sLit param_86 = lit_1;
float3 dark = GetDark(param_86);
float3 bright = fast::clamp(lit_1.light + lit_1.sun, float3(0.0), float3(1.0));
float3 through = around_1.yzw + in.sun;
float3 _6296 = fast::clamp(mix(mix(dark, bright, float3(shadow)), lit_1.around * mix(0.5, 1.0, shadow), float3(boundMaterials._all[min(in.material, _1551.lastMaterial)].metal)) + through, float3(0.0), float3(1.0));
light.x = _6296.x;
light.y = _6296.y;
light.z = _6296.z;
shine = lit_1.shine;
if (mirrors)
{
float3 param_87 = cross(dfdx(in.seen), dfdy(in.seen));
float3 param_88 = mix(float3(boundMaterials._all[min(in.material, _1551.lastMaterial)].straight), fast::clamp(plain.xyz, float3(0.0), float3(1.0)), float3(boundMaterials._all[min(in.material, _1551.lastMaterial)].metal));
float param_89 = roughness;
float param_90 = around_1.x;
float3 param_91 = everywhere;
float3 param_92;
float3 _6344 = GetReflected(param_87, param_88, param_89, param_90, param_91, param_92, around_, pictures, samplers, in.facing, boundCameras, boundObjects, in.number, _1551, in.seen, gl_FragCoord, cubes, in.open, boundMovements);
float3 part_2 = param_92;
shine += _6344;
float3 _6375 = (fast::clamp(mix(dark, bright, float3(shadow)) + through, float3(0.0), float3(1.0)) * (1.0 - boundMaterials._all[min(in.material, _1551.lastMaterial)].metal)) * (1.0 - fast::max(part_2.x, fast::max(part_2.y, part_2.z)));
light.x = _6375.x;
light.y = _6375.y;
light.z = _6375.z;
}
}
}
bool _6387;
if (_6382)
{
_6387 = in.isLit != 0u;
}
else
{
_6387 = _6382;
}
if (_6387)
{
float3 param_93 = in.gloss;
float3 param_94 = level0;
float param_95 = puddle;
float param_96 = pixel;
float param_97 = in.open;
float3 param_98 = ToLight(param_93);
float param_99;
float3 _6404 = GetWetShine(param_94, param_95, param_96, param_97, param_98, param_99, around_, pictures, samplers, boundCameras, boundObjects, in.number, _1551, in.seen, gl_FragCoord, cubes, in.open, boundMovements);
float part_3 = param_99;
shine += _6404;
float4 _6410 = light;
float3 _6412 = _6410.xyz * (1.0 - part_3);
light.x = _6412.x;
light.y = _6412.y;
light.z = _6412.z;
}
if (boundMaterials._all[min(in.material, _1551.lastMaterial)].shines < 0.0)
{
float4 _6435 = light;
float3 _6437 = _6435.xyz * (1.0 - boundMaterials._all[min(in.material, _1551.lastMaterial)].shines);
light.x = _6437.x;
light.y = _6437.y;
light.z = _6437.z;
}
else
{
float4 _6451 = light;
float3 _6454 = _6451.xyz + float3(boundMaterials._all[min(in.material, _1551.lastMaterial)].shines);
light.x = _6454.x;
light.y = _6454.y;
light.z = _6454.z;
}
if (_6463)
{
float _6479;
if (boundMaterials._all[min(in.material, _1551.lastMaterial)].combine == 5u)
{
_6479 = boundMaterials._all[min(in.material, _1551.lastMaterial)].alpha;
}
else
{
_6479 = plain.w * light.w;
}
float3 _6503;
if (in.isLit != 0u)
{
float3 param_100 = in.gloss;
_6503 = ToLight(param_100);
}
else
{
_6503 = float3(boundCameras._all[boundObjects._all[min(in.number, _1551.lastObject)].camera].horizon);
}
float3 param_101 = float3(0.75);
float3 _6523;
if (in.isLit != 0u)
{
_6523 = light.xyz;
}
else
{
_6523 = float3(1.0);
}
float3 param_102 = plain.xyz * light.xyz;
float param_103 = _6479;
bool param_104 = boundMaterials._all[min(in.material, _1551.lastMaterial)].combine != 5u;
float3 param_105 = _6503;
float3 param_106 = ToLinear(param_101) * _6523;
float4 _6538 = GetWater(param_102, param_103, param_104, param_105, param_106, around_, pictures, samplers, in.facing, boundCameras, boundObjects, in.number, _1551, in.seen, gl_FragCoord, cubes, in.open, boundMovements);
out.colour = _6538;
float4 _6539 = out.colour;
float3 _6546 = (_6539.xyz * in.haze.w) + in.haze.xyz;
out.colour.x = _6546.x;
out.colour.y = _6546.y;
out.colour.z = _6546.z;
return out;
}
switch (boundMaterials._all[min(in.material, _1551.lastMaterial)].combine)
{
case 0u:
{
out.colour = plain * light;
break;
}
case 1u:
{
out.colour = float4(plain.xyz * light.xyz, plain.w);
break;
}
case 3u:
{
out.colour = around * light;
break;
}
case 4u:
{
out.colour = float4(around.xyz + ((plain.xyz * around.w) * light.xyz), plain.w);
break;
}
case 5u:
{
out.colour = float4(mix(plain.xyz * light.xyz, around.xyz, float3(light.w)), boundMaterials._all[min(in.material, _1551.lastMaterial)].alpha);
break;
}
default:
{
out.colour = plain;
break;
}
}
bool _6643;
if (holes)
{
_6643 = out.colour.w < boundMaterials._all[min(in.material, _1551.lastMaterial)].leastAlpha;
}
else
{
_6643 = holes;
}
if (_6643)
{
discard_fragment();
}
if (_6648)
{
bool _6656;
if (_6651)
{
_6656 = in.isLit == 0u;
}
else
{
_6656 = _6651;
}
float3 _6657;
if (_6656)
{
_6657 = plain.xyz * light.xyz;
}
else
{
_6657 = plain.xyz;
}
float3 param_107 = _6657;
float3 param_108 = facing;
uint param_109 = in.number;
float3 _6674 = ShowSurface(param_107, param_108, param_109);
out.colour.x = _6674.x;
out.colour.y = _6674.y;
out.colour.z = _6674.z;
if (_6681)
{
return out;
}
}
else
{
if (onScreen)
{
float4 _6689 = out.colour;
float3 _6691 = _6689.xyz + in.gloss;
out.colour.x = _6691.x;
out.colour.y = _6691.y;
out.colour.z = _6691.z;
}
else
{
float3 _6707;
if (boundMaterials._all[min(in.material, _1551.lastMaterial)].isClear != 0u)
{
_6707 = shine / float3(fast::max(out.colour.w, 0.0500000007450580596923828125));
}
else
{
_6707 = shine;
}
float4 _6719 = out.colour;
float3 _6721 = _6719.xyz + _6707;
out.colour.x = _6721.x;
out.colour.y = _6721.y;
out.colour.z = _6721.z;
}
}
if (_6730)
{
float4 _6733 = out.colour;
float3 _6740 = (_6733.xyz * in.haze.w) + in.haze.xyz;
out.colour.x = _6740.x;
out.colour.y = _6740.y;
out.colour.z = _6740.z;
}
bool _6757;
if (_6747)
{
_6757 = boundMaterials._all[min(in.material, _1551.lastMaterial)].darkens != 0u;
}
else
{
_6757 = _6747;
}
if (_6757)
{
float3 param_110 = float3(1.0 - fast::clamp(out.colour.w, 0.0, 1.0));
float dark_1 = 1.0 - ToLinear(param_110).x;
float _6778;
if (boundMaterials._all[min(in.material, _1551.lastMaterial)].darkens == 2u)
{
_6778 = 0.0;
}
else
{
float3 param_111 = float3(fast::max(out.colour.x, fast::max(out.colour.y, out.colour.z)));
_6778 = ToSeen(param_111).x;
}
float own_2 = _6778;
out.colour.w = mix(dark_1, out.colour.w, own_2);
if (boundMaterials._all[min(in.material, _1551.lastMaterial)].darkens == 2u)
{
out.colour.w *= in.haze.w;
}
}
if (_6816)
{
float4 _6819 = out.colour;
float3 _6823 = fast::clamp(_6819.xyz, float3(0.0), float3(1.0));
out.colour.x = _6823.x;
out.colour.y = _6823.y;
out.colour.z = _6823.z;
}
return out;
}
)metal",
0 };

// object.vert -DTERRAIN=1 -DONLY_DEPTH=0
static const char *const sGroundVertexText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wmissing-braces"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float3 packed_float4x3[4];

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

struct sObject
{
float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct sMaterial
{
float4 glow;
float4 ambient;
float4 diffuse;
float4 specular;
float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
spvUnsafeArray<uint, 4> layers;
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
float4 polishes;
float4 clears;
float4 heights;
uint bumpPicture;
};

struct sLit
{
float3 light;
float3 around;
float3 sun;
float3 shine;
float faces;
float3 lamps;
float3 lamp;
};

struct Points
{
uint2 slot;
};

struct sLight
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct BoundLights
{
sLight _all[1];
};

constant bool probed_tmp [[function_constant(15)]];
constant bool probed = is_function_constant_defined(probed_tmp) ? probed_tmp : false;
constant bool _311 = (!probed);
constant bool _511 = (!probed);
constant bool _879 = (!probed);

struct BoundPoints
{
uint _all[1];
};

struct sObject_1
{
packed_float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct BoundObjects
{
sObject_1 _all[1];
};

struct sMaterial_1
{
packed_float4 glow;
packed_float4 ambient;
packed_float4 diffuse;
packed_float4 specular;
packed_float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
uint layers[4];
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
packed_float4 polishes;
packed_float4 clears;
packed_float4 heights;
uint bumpPicture;
};

struct BoundMaterials
{
sMaterial_1 _all[1];
};

struct sCamera
{
float4x4 toPicture;
float4x3 view;
float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
spvUnsafeArray<float3, 4> sky;
float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
float2 smallStart;
float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

struct sCamera_1
{
float4x4 toPicture;
packed_float4x3 view;
packed_float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
packed_float3 sky[4];
packed_float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
packed_float2 smallStart;
packed_float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

struct BoundCameras
{
sCamera_1 _all[1];
};

constant int effect_tmp [[function_constant(13)]];
constant int effect = is_function_constant_defined(effect_tmp) ? effect_tmp : 0;
constant bool _1047 = (effect == 1);
constant bool _1049 = (effect == 3);
constant bool onScreen_tmp [[function_constant(1)]];
constant bool onScreen = is_function_constant_defined(onScreen_tmp) ? onScreen_tmp : false;
constant bool _1152 = (!onScreen);
constant bool _1370 = (!onScreen);
constant bool shines_tmp [[function_constant(2)]];
constant bool shines = is_function_constant_defined(shines_tmp) ? shines_tmp : false;
constant bool byLamp_tmp [[function_constant(4)]];
constant bool byLamp = is_function_constant_defined(byLamp_tmp) ? byLamp_tmp : false;

struct sLight_1
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct sMovement
{
float4x4 toPicture;
float4x4 toBefore;
float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int halved_tmp [[function_constant(16)]];
constant int halved = is_function_constant_defined(halved_tmp) ? halved_tmp : 0;
constant bool oneHalved_tmp [[function_constant(17)]];
constant bool oneHalved = is_function_constant_defined(oneHalved_tmp) ? oneHalved_tmp : false;

struct sTile
{
float4x3 toTile;
float4 away;
float2 corner;
float size;
float edge;
float pixel;
float depth;
};

struct BoundTiles
{
sTile _all[1];
};

struct sMove
{
float4x3 world;
uint2 points;
uint isNew;
};

struct BoundMoves
{
sMove _all[1];
};

struct Places
{
uint2 cameras;
uint2 objects;
uint2 materials;
uint2 lights;
uint2 shadows;
uint2 moves;
uint2 movements;
uint lastObject;
uint lastMaterial;
uint tile;
};

struct main0_out
{
float4 shade [[user(locn0)]];
float3 gloss [[user(locn1)]];
float2 place [[user(locn2)]];
float3 secondPlace [[user(locn3)]];
uint number [[user(locn4)]];
float3 facing [[user(locn5)]];
float3 seen [[user(locn6)]];
float4 weights [[user(locn7)]];
uint material [[user(locn8)]];
uint isLit [[user(locn9)]];
float open [[user(locn10)]];
float3 sun [[user(locn11)]];
float4 lamp [[user(locn12)]];
float4 haze [[user(locn13)]];
float3 toSun [[user(locn14)]];
float3 skyAlways [[user(locn15)]];
float3 skyX [[user(locn16)]];
float3 skyY [[user(locn17)]];
float3 skyZ [[user(locn18)]];
float4 gl_Position [[position, invariant]];
float gl_PointSize [[point_size]];
};

static inline __attribute__((always_inline))
float3 ReadVector(thread const Points& points, thread const uint& at, const device BoundPoints& boundPoints)
{
return as_type<float3>(uint3(boundPoints._all[at], boundPoints._all[at + 1u], boundPoints._all[at + 2u]));
}

static inline __attribute__((always_inline))
float GetOpen(thread const uint& sun, thread const float3& painted)
{
float _264;
if ((sun == 0u) || (sun == 3u))
{
_264 = 1.0;
}
else
{
float _270;
if (sun == 2u)
{
_270 = 0.0;
}
else
{
_270 = mix(0.3499999940395355224609375, 1.0, smoothstep(0.0, 0.5, fast::max(painted.x, fast::max(painted.y, painted.z))));
}
_264 = _270;
}
return _264;
}

static inline __attribute__((always_inline))
float4 GetHaze(thread const uint& kind, thread const float3& way, thread const float& thick, thread const float3& horizon, thread const float& open)
{
if (kind == 0u)
{
return float4(0.0, 0.0, 0.0, 1.0);
}
float left = 1.0 / (1.0 + ((((dot(way, way) * thick) * thick) * open) / (1.0 + (fast::max(way.y, 0.0) / 500.0))));
float3 _956;
if (kind == 1u)
{
_956 = horizon;
}
else
{
_956 = float3(float(kind == 4u));
}
return float4(_956 * (1.0 - left), left);
}

static inline __attribute__((always_inline))
uint GetSunKind(thread const uint& sun)
{
return (probed && (sun < 3u)) ? 0u : sun;
}

static inline __attribute__((always_inline))
bool Meet(thread const uint& light, thread const float3& seen, thread float3& toLight, thread float& strength, const device BoundLights& boundLights)
{
toLight = -boundLights._all[light].direction.xyz;
strength = 1.0;
if (((device float*)&boundLights._all[light].position)[3u] == 0.0)
{
return true;
}
toLight = boundLights._all[light].position.xyz - seen;
float squared = fast::max(dot(toLight, toLight), 9.9999999392252902907785028219223e-09);
float most = ((device float*)&boundLights._all[light].direction)[3u] * ((device float*)&boundLights._all[light].direction)[3u];
if (squared > most)
{
return false;
}
float _distance = sqrt(squared);
float far = squared / most;
float fade = 1.0 - (far * far);
toLight /= float3(_distance);
strength = (fade * fade) / (_distance * ((device float*)&boundLights._all[light].diffuse)[3u]);
if (((device float*)&boundLights._all[light].position)[3u] == 2.0)
{
float middle = dot(-toLight, boundLights._all[light].direction.xyz);
if (middle <= ((device float*)&boundLights._all[light].cone)[1u])
{
return false;
}
if (middle <= ((device float*)&boundLights._all[light].cone)[0u])
{
strength *= powr((middle - ((device float*)&boundLights._all[light].cone)[1u]) / (((device float*)&boundLights._all[light].cone)[0u] - ((device float*)&boundLights._all[light].cone)[1u]), ((device float*)&boundLights._all[light].cone)[2u]);
}
}
return true;
}

static inline __attribute__((always_inline))
float3 GetAround(thread const sObject& object, thread const sMaterial& surface, thread const float3& glow, thread const float3& seen, const device BoundLights& boundLights)
{
float3 around = glow;
float3 param_2;
float param_3;
for (int i = 0; (i < object.numLights) && _311; i++)
{
uint light = object.firstLight + uint(i);
uint param = light;
float3 param_1 = seen;
bool _328 = Meet(param, param_1, param_2, param_3, boundLights);
float3 toLight = param_2;
float strength = param_3;
if (_328)
{
around += fast::clamp((surface.ambient.xyz * boundLights._all[light].ambient.xyz) * strength, float3(-1.5), float3(1.5));
}
}
return fast::clamp(around, float3(0.0), float3(1.5));
}

static inline __attribute__((always_inline))
float3 ToLight(thread const float3& seen)
{
return seen * ((seen * ((seen * 0.305306017398834228515625) + float3(0.6821711063385009765625))) + float3(0.01252287812530994415283203125));
}

static inline __attribute__((always_inline))
float3 GetThrough(thread const uint& first, thread const int& count, thread const float3& facing, thread const float& clear, const device BoundLights& boundLights)
{
float3 through = float3(0.0);
bool _775 = clear <= 0.0;
bool _783;
if (!_775)
{
_783 = dot(facing, facing) == 0.0;
}
else
{
_783 = _775;
}
if (_783)
{
return through;
}
for (int i = 0; i < count; i++)
{
uint light = first + uint(i);
if (((device float*)&boundLights._all[light].position)[3u] != 0.0)
{
continue;
}
float towards = -dot(fast::normalize(facing), boundLights._all[light].direction.xyz);
float3 param = fast::clamp(boundLights._all[light].diffuse.xyz, float3(0.0), float3(1.0));
through += (ToLight(param) * ((fast::max((towards + 0.800000011920928955078125) / 1.7999999523162841796875, 0.0) - fast::max(towards, 0.0)) + 0.2199999988079071044921875));
}
return (through * float3(0.300000011920928955078125, 0.64999997615814208984375, 0.89999997615814208984375)) * clear;
}

static inline __attribute__((always_inline))
float3 GetSky(thread const float3& always, thread const float3& x, thread const float3& y, thread const float3& z, thread const float3& facing, thread const float& open)
{
float size = length(facing);
if (size == 0.0)
{
return float3(1.0);
}
return mix(float3(1.0), fast::clamp(always + ((((x * facing.x) + (y * facing.y)) + (z * facing.z)) / float3(size)), float3(0.20000000298023223876953125), float3(2.0)), float3(open));
}

static inline __attribute__((always_inline))
sLit GetLight(thread const uint& first, thread const int& count, thread const float3& around, thread const float3& sky, thread const float3& own, thread const float& open, thread const bool& shaded, thread const bool& painted, thread const float& shadow, thread const float& lamp, thread const float& lampShadow, thread const float3& facing, thread const float3& seen, thread const float3& eye, thread const float3& base, thread const float& unevenness, thread const float& roughness, thread const float& metal, thread const bool& shiny, const device BoundLights& boundLights)
{
float reach = length(facing);
float size = probed ? 1.0 : reach;
float3 _406;
if (reach > 0.0)
{
_406 = facing / float3(reach);
}
else
{
_406 = float3(0.0);
}
float3 normal = _406;
float3 toEye = fast::normalize(eye - seen);
float3 param = around;
float3 _424 = ToLight(param);
sLit lit;
lit.around = _424;
lit.light = _424;
lit.lamp = float3(0.0);
lit.lamps = float3(0.0);
lit.shine = float3(0.0);
lit.sun = float3(0.0);
lit.faces = 0.0;
float3 everywhere = lit.around;
float left = 1.0;
float3 param_3;
float param_4;
float3 _577;
for (int i = 0; i < count; i++)
{
uint light = first + uint(i);
uint param_1 = light;
float3 param_2 = seen;
bool _460 = Meet(param_1, param_2, param_3, param_4, boundLights);
float3 toLight = param_3;
float strength = param_4;
if (!_460)
{
continue;
}
bool _473;
if (probed)
{
_473 = ((device float*)&boundLights._all[light].position)[3u] == 0.0;
}
else
{
_473 = probed;
}
bool _480;
if (_473)
{
_480 = ((device float*)&boundLights._all[light].cone)[3u] != 1.0;
}
else
{
_480 = _473;
}
if (_480)
{
continue;
}
float towards = dot(normal, toLight);
bool _496;
if (shaded)
{
_496 = ((device float*)&boundLights._all[light].cone)[3u] == 1.0;
}
else
{
_496 = shaded;
}
bool isSun = _496;
if (isSun && (!painted))
{
lit.faces = smoothstep(0.0, 0.4000000059604644775390625, towards);
}
if ((isSun && (!painted)) && _511)
{
lit.light -= (everywhere * 0.5);
left = 0.5;
lit.sun += ((everywhere * 0.5) * lit.faces);
}
if (towards <= 0.0)
{
continue;
}
if ((((device float*)&boundLights._all[light].position)[3u] == 0.0) && (!isSun))
{
strength *= open;
}
bool _549 = lamp != 0.0;
bool _557;
if (_549)
{
_557 = ((device float*)&boundLights._all[light].cone)[3u] == lamp;
}
else
{
_557 = _549;
}
bool isLamp = _557;
if (isLamp)
{
strength *= lampShadow;
}
float3 more = fast::clamp((own * boundLights._all[light].diffuse.xyz) * strength, float3(-1.5), float3(1.5));
if (probed)
{
float3 param_5 = fast::max(more, float3(0.0));
_577 = ToLight(param_5);
}
else
{
float3 param_6 = fast::max(around + more, float3(0.0));
_577 = ToLight(param_6) - everywhere;
}
float3 added = _577 * (towards * size);
if (isSun)
{
lit.sun += added;
}
else
{
lit.light += added;
}
if (((device float*)&boundLights._all[light].position)[3u] != 0.0)
{
lit.lamps += added;
}
if (isLamp)
{
lit.lamp = added;
}
if (shiny)
{
float3 between = fast::normalize(toLight + toEye);
float a = fast::clamp(roughness * roughness, 0.00999999977648258209228515625, 1.0);
if (isSun)
{
strength *= shadow;
}
float wide = fast::min((a * a) + fast::min(2.0 * unevenness, 0.180000007152557373046875), 1.0);
float nh = fast::max(dot(normal, between), 0.0);
float nv = fast::max(dot(normal, toEye), 0.001000000047497451305389404296875);
float bottom = ((nh * nh) * (wide - 1.0)) + 1.0;
float seenPart = 0.5 / mix((2.0 * towards) * nv, towards + nv, sqrt(wide));
float3 least = mix(float3(0.04500000178813934326171875), base, float3(metal));
float past = 1.0 - fast::max(dot(toEye, between), 0.0);
float past2 = past * past;
float3 mirrored = least + ((float3(1.0) - least) * ((past2 * past2) * past));
float3 param_7 = fast::clamp(boundLights._all[light].diffuse.xyz * strength, float3(0.0), float3(1.5));
lit.shine += ((ToLight(param_7) * mirrored) * (((wide / (bottom * bottom)) * seenPart) * towards));
}
}
lit.light += ((everywhere * left) * (sky - float3(1.0)));
lit.around *= sky;
lit.light = fast::max(lit.light, float3(0.0));
return lit;
}

static inline __attribute__((always_inline))
float3 GetDarkUncut(thread const sLit& lit)
{
float3 without = lit.light - lit.lamps;
float3 _all = fast::clamp(without + lit.sun, float3(0.0), float3(1.0));
float3 dark = fast::min(fast::clamp(without, float3(0.0), float3(1.0)), _all * mix(1.0, 0.449999988079071044921875, lit.faces));
if (_879)
{
dark += (_all * fast::max(0.119999997317790985107421875 - (dot(dark, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / fast::max(dot(_all, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 9.9999997473787516355514526367188e-05)), 0.0));
}
return fast::max(dark + lit.lamps, float3(0.0));
}

vertex main0_out main0(const device BoundLights& boundLights [[buffer(4)]], const device BoundPoints& boundPoints [[buffer(5)]], const device BoundObjects& boundObjects [[buffer(2)]], const device BoundMaterials& boundMaterials [[buffer(3)]], const device BoundCameras& boundCameras [[buffer(1)]], uint gl_InstanceIndex [[instance_id]], uint gl_VertexIndex [[vertex_id]])
{
main0_out out = {};
sObject _988;
_988.world = float4x3(float3(boundObjects._all[int(gl_InstanceIndex)].world[0]), float3(boundObjects._all[int(gl_InstanceIndex)].world[1]), float3(boundObjects._all[int(gl_InstanceIndex)].world[2]), float3(boundObjects._all[int(gl_InstanceIndex)].world[3]));
_988.points = boundObjects._all[int(gl_InstanceIndex)].points;
_988.size = boundObjects._all[int(gl_InstanceIndex)].size;
_988.position = boundObjects._all[int(gl_InstanceIndex)].position;
_988.normal = boundObjects._all[int(gl_InstanceIndex)].normal;
_988.colour = boundObjects._all[int(gl_InstanceIndex)].colour;
_988.place = boundObjects._all[int(gl_InstanceIndex)].place;
_988.material = boundObjects._all[int(gl_InstanceIndex)].material;
_988.camera = boundObjects._all[int(gl_InstanceIndex)].camera;
_988.firstLight = boundObjects._all[int(gl_InstanceIndex)].firstLight;
_988.numLights = boundObjects._all[int(gl_InstanceIndex)].numLights;
_988.moved = boundObjects._all[int(gl_InstanceIndex)].moved;
sObject object = _988;
sMaterial _1002;
_1002.glow = float4(boundMaterials._all[object.material].glow);
_1002.ambient = float4(boundMaterials._all[object.material].ambient);
_1002.diffuse = float4(boundMaterials._all[object.material].diffuse);
_1002.specular = float4(boundMaterials._all[object.material].specular);
_1002.secondTransform = float4x3(float3(boundMaterials._all[object.material].secondTransform[0]), float3(boundMaterials._all[object.material].secondTransform[1]), float3(boundMaterials._all[object.material].secondTransform[2]), float3(boundMaterials._all[object.material].secondTransform[3]));
_1002.alpha = boundMaterials._all[object.material].alpha;
_1002.leastAlpha = boundMaterials._all[object.material].leastAlpha;
_1002.combine = boundMaterials._all[object.material].combine;
_1002.secondFrom = boundMaterials._all[object.material].secondFrom;
_1002.secondIsCube = boundMaterials._all[object.material].secondIsCube;
_1002.picture = boundMaterials._all[object.material].picture;
_1002.pictureSampler = boundMaterials._all[object.material].pictureSampler;
_1002.second = boundMaterials._all[object.material].second;
_1002.secondSampler = boundMaterials._all[object.material].secondSampler;
_1002.darkens = boundMaterials._all[object.material].darkens;
_1002.haze = boundMaterials._all[object.material].haze;
_1002.numLayers = boundMaterials._all[object.material].numLayers;
_1002.layers[0] = boundMaterials._all[object.material].layers[0];
_1002.layers[1] = boundMaterials._all[object.material].layers[1];
_1002.layers[2] = boundMaterials._all[object.material].layers[2];
_1002.layers[3] = boundMaterials._all[object.material].layers[3];
_1002.roughness = boundMaterials._all[object.material].roughness;
_1002.metal = boundMaterials._all[object.material].metal;
_1002.shines = boundMaterials._all[object.material].shines;
_1002.isClear = boundMaterials._all[object.material].isClear;
_1002.sun = boundMaterials._all[object.material].sun;
_1002.blend = boundMaterials._all[object.material].blend;
_1002.bias0 = boundMaterials._all[object.material].bias0;
_1002.polish = boundMaterials._all[object.material].polish;
_1002.straight = boundMaterials._all[object.material].straight;
_1002.polishes = float4(boundMaterials._all[object.material].polishes);
_1002.clears = float4(boundMaterials._all[object.material].clears);
_1002.heights = float4(boundMaterials._all[object.material].heights);
_1002.bumpPicture = boundMaterials._all[object.material].bumpPicture;
sMaterial surface = _1002;
sCamera _1021;
_1021.toPicture = boundCameras._all[object.camera].toPicture;
_1021.view = float4x3(float3(boundCameras._all[object.camera].view[0]), float3(boundCameras._all[object.camera].view[1]), float3(boundCameras._all[object.camera].view[2]), float3(boundCameras._all[object.camera].view[3]));
_1021.eye = float3(boundCameras._all[object.camera].eye);
_1021.firstTile = boundCameras._all[object.camera].firstTile;
_1021.numTiles = boundCameras._all[object.camera].numTiles;
_1021.shadowMap = boundCameras._all[object.camera].shadowMap;
_1021.lamp = boundCameras._all[object.camera].lamp;
_1021.lampTile = boundCameras._all[object.camera].lampTile;
_1021.sky[0] = float3(boundCameras._all[object.camera].sky[0]);
_1021.sky[1] = float3(boundCameras._all[object.camera].sky[1]);
_1021.sky[2] = float3(boundCameras._all[object.camera].sky[2]);
_1021.sky[3] = float3(boundCameras._all[object.camera].sky[3]);
_1021.horizon = float3(boundCameras._all[object.camera].horizon);
_1021.haze = boundCameras._all[object.camera].haze;
_1021.occlusion = boundCameras._all[object.camera].occlusion;
_1021.solid = boundCameras._all[object.camera].solid;
_1021.nearness = boundCameras._all[object.camera].nearness;
_1021.jitter = boundCameras._all[object.camera].jitter;
_1021.movement = boundCameras._all[object.camera].movement;
_1021.smallStart = float2(boundCameras._all[object.camera].smallStart);
_1021.smallStep = float2(boundCameras._all[object.camera].smallStep);
_1021.last = boundCameras._all[object.camera].last;
_1021.skyCube = boundCameras._all[object.camera].skyCube;
_1021.time = boundCameras._all[object.camera].time;
_1021.rayScene = boundCameras._all[object.camera].rayScene;
_1021.things = boundCameras._all[object.camera].things;
_1021.ice = boundCameras._all[object.camera].ice;
_1021.puddles = boundCameras._all[object.camera].puddles;
_1021.probes = boundCameras._all[object.camera].probes;
_1021.probeLights = boundCameras._all[object.camera].probeLights;
sCamera camera = _1021;
Points points = Points{ uint2(0u) };
uint first = uint(int(gl_VertexIndex)) * object.size;
Points param = points;
uint param_1 = first + object.position;
float3 position = ReadVector(param, param_1, boundPoints);
float3 _1051;
if (((object.normal == 4294967295u) || _1047) || _1049)
{
_1051 = float3(0.0);
}
else
{
Points param_2 = points;
uint param_3 = first + object.normal;
_1051 = ReadVector(param_2, param_3, boundPoints);
}
float3 normal = _1051;
float4 _1068;
if (object.colour == 4294967295u)
{
_1068 = float4(1.0);
}
else
{
_1068 = unpack_unorm4x8_to_float(boundPoints._all[first + object.colour]).zyxw;
}
float4 colour = _1068;
float2 _1088;
if (object.place == 4294967295u)
{
_1088 = float2(0.0);
}
else
{
_1088 = as_type<float2>(uint2(boundPoints._all[first + object.place], boundPoints._all[(first + object.place) + 1u]));
}
out.place = _1088;
out.number = uint(int(gl_InstanceIndex));
out.material = object.material;
out.isLit = uint((object.numLights < 0) ? 0 : 1);
out.weights = colour.zyxw;
colour = float4(1.0);
out.seen = object.world * float4(position, 1.0);
float4 _1148 = float4(out.seen, 1.0);
float4 _1149 = camera.toPicture * _1148;
out.gl_Position = _1149;
if (_1152)
{
float _1160 = out.gl_Position.w;
float2 _1161 = camera.jitter * _1160;
float4 _1163 = out.gl_Position;
float2 _1165 = _1163.xy + _1161;
float _1167 = _1165.x;
out.gl_Position.x = _1167;
float _1169 = _1165.y;
out.gl_Position.y = _1169;
}
out.gl_PointSize = 1.0;
float3x3 turn = float3x3(object.world[0], object.world[1], object.world[2]);
float3x3 across = float3x3(float3(cross(turn[1], turn[2])), float3(cross(turn[2], turn[0])), float3(cross(turn[0], turn[1])));
float size = dot(turn[0], across[0]);
out.facing = (across * normal) / float3((size == 0.0) ? 1.0 : size);
float3 fromEye = fast::normalize(out.seen - camera.eye);
out.toSun = float3(0.0);
for (int i = 0; i < object.numLights; i++)
{
uint light = object.firstLight + uint(i);
if (((device float*)&boundLights._all[light].position)[3u] != 0.0)
{
continue;
}
out.toSun = -boundLights._all[light].direction.xyz;
if (((device float*)&boundLights._all[light].cone)[3u] == 1.0)
{
break;
}
}
out.skyAlways = camera.sky[0];
out.skyX = camera.sky[1];
out.skyY = camera.sky[2];
out.skyZ = camera.sky[3];
out.secondPlace = float3(0.0);
if (surface.secondFrom != 0u)
{
float3 direction = out.facing;
if (surface.secondFrom == 2u)
{
direction = (out.facing * (2.0 * dot(-fromEye, out.facing))) + fromEye;
}
out.secondPlace = surface.secondTransform * float4(float3x3(camera.view[0], camera.view[1], camera.view[2]) * direction, 1.0);
}
out.gloss = float3(0.0);
out.open = 1.0;
out.sun = float3(0.0);
out.lamp = float4(0.0);
out.shade = colour;
float4 _1326;
if (onScreen)
{
_1326 = float4(0.0, 0.0, 0.0, 1.0);
}
else
{
uint _1339;
if (surface.sun == 2u)
{
_1339 = 1u;
}
else
{
_1339 = surface.sun;
}
uint param_4 = _1339;
float3 param_5 = colour.xyz;
uint param_6 = surface.haze;
float3 param_7 = out.seen - camera.eye;
float param_8 = camera.haze;
float3 param_9 = camera.horizon;
float param_10 = GetOpen(param_4, param_5);
_1326 = GetHaze(param_6, param_7, param_8, param_9, param_10);
}
out.haze = _1326;
if (object.numLights < 0)
{
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
if (_1370)
{
uint param_11 = surface.sun;
uint kind = GetSunKind(param_11);
uint param_12 = kind;
float3 param_13 = colour.xyz;
out.open = GetOpen(param_12, param_13);
float3 _1384;
if (probed)
{
_1384 = float3(0.0);
}
else
{
sObject param_14 = object;
sMaterial param_15 = surface;
float3 param_16 = surface.glow.xyz + (colour.xyz * surface.glow.w);
float3 param_17 = out.seen;
_1384 = GetAround(param_14, param_15, param_16, param_17, boundLights);
}
out.gloss = _1384;
uint param_18 = object.firstLight;
int param_19 = object.numLights;
float3 param_20 = out.facing;
float param_21 = dot(out.weights, surface.clears);
float3 through = GetThrough(param_18, param_19, param_20, param_21, boundLights);
if (shines)
{
out.sun = through;
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
float3 _1428;
if (probed)
{
_1428 = float3(1.0);
}
else
{
_1428 = mix(surface.diffuse, colour, float4(surface.ambient.w)).xyz;
}
float3 own = _1428;
float3 _1445;
if (probed || (kind > 1u))
{
_1445 = float3(1.0);
}
else
{
float3 param_22 = camera.sky[0];
float3 param_23 = camera.sky[1];
float3 param_24 = camera.sky[2];
float3 param_25 = camera.sky[3];
float3 param_26 = out.facing;
float param_27 = out.open;
_1445 = GetSky(param_22, param_23, param_24, param_25, param_26, param_27);
}
float _1475;
if (byLamp)
{
_1475 = camera.lamp;
}
else
{
_1475 = 0.0;
}
uint param_28 = object.firstLight;
int param_29 = object.numLights;
float3 param_30 = out.gloss;
float3 param_31 = _1445;
float3 param_32 = own;
float param_33 = out.open;
bool param_34 = (camera.numTiles != 0u) && (kind < 2u);
bool param_35 = kind == 1u;
float param_36 = 1.0;
float param_37 = _1475;
float param_38 = 1.0;
float3 param_39 = out.facing;
float3 param_40 = out.seen;
float3 param_41 = float3(0.0);
float3 param_42 = float3(0.0);
float param_43 = 0.0;
float param_44 = 1.0;
float param_45 = 0.0;
bool param_46 = false;
sLit lit = GetLight(param_28, param_29, param_30, param_31, param_32, param_33, param_34, param_35, param_36, param_37, param_38, param_39, param_40, param_41, param_42, param_43, param_44, param_45, param_46, boundLights);
out.lamp.x = lit.lamp.x;
out.lamp.y = lit.lamp.y;
out.lamp.z = lit.lamp.z;
float3 _1536 = fast::max((powr((lit.light + lit.sun) + through, float3(0.4166666567325592041015625)) * 1.05499994754791259765625) - float3(0.054999999701976776123046875), float3(0.0));
out.shade.x = _1536.x;
out.shade.y = _1536.y;
out.shade.z = _1536.z;
float3 _1546;
if (lit.faces == 0.0)
{
_1546 = out.shade.xyz;
}
else
{
sLit param_47 = lit;
_1546 = fast::max((powr(GetDarkUncut(param_47) + through, float3(0.4166666567325592041015625)) * 1.05499994754791259765625) - float3(0.054999999701976776123046875), float3(0.0));
}
out.gloss = _1546;
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
float4 own_1 = mix(surface.diffuse, colour, float4(surface.ambient.w));
float3 light_1 = surface.glow.xyz + (colour.xyz * surface.glow.w);
for (uint i_1 = 0u; i_1 < uint(object.numLights); i_1++)
{
uint _1600 = object.firstLight + i_1;
sLight_1 _1604;
_1604.position = boundLights._all[_1600].position;
_1604.direction = boundLights._all[_1600].direction;
_1604.ambient = boundLights._all[_1600].ambient;
_1604.diffuse = boundLights._all[_1600].diffuse;
_1604.specular = boundLights._all[_1600].specular;
_1604.cone = boundLights._all[_1600].cone;
sLight_1 source = _1604;
float3 toLight = -source.direction.xyz;
float strength = 1.0;
if (source.position.w != 0.0)
{
toLight = source.position.xyz - out.seen;
float _distance = length(toLight);
if (_distance > source.direction.w)
{
continue;
}
toLight /= float3(_distance);
strength = 1.0 / (_distance * source.diffuse.w);
if (source.position.w == 2.0)
{
float middle = dot(-toLight, source.direction.xyz);
if (middle <= source.cone.y)
{
continue;
}
if (middle <= source.cone.x)
{
strength *= powr((middle - source.cone.y) / (source.cone.x - source.cone.y), source.cone.z);
}
}
}
light_1 += ((surface.ambient.xyz * source.ambient.xyz) * strength);
float towards = dot(out.facing, toLight);
if (towards > 0.0)
{
light_1 += ((own_1.xyz * source.diffuse.xyz) * (towards * strength));
float mirrored = dot(out.facing, fast::normalize(toLight - fromEye));
if ((surface.specular.w != 0.0) && (mirrored > 0.0))
{
out.gloss += ((surface.specular.xyz * source.specular.xyz) * (powr(mirrored, surface.specular.w) * strength));
}
}
}
out.shade = float4(light_1, 1.0);
out.gloss = fast::clamp(out.gloss, float3(0.0), float3(1.0));
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
)metal",
0 };

// object.frag -DTERRAIN=1
static const char *const sGroundFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wmissing-braces"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float3 packed_float4x3[4];
typedef packed_float4 packed_float4x4[4];
typedef packed_float3 packed_float3x3[3];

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

template <typename T>
static inline depth2d<T> spvDepthCast(texture2d<T> t)
{
return reinterpret_cast<thread const depth2d<T> &>(t);
}

template <typename T>
static inline depth2d_array<T> spvDepthCast(texture2d_array<T> t)
{
return reinterpret_cast<thread const depth2d_array<T> &>(t);
}

template <typename T>
static inline depthcube<T> spvDepthCast(texturecube<T> t)
{
return reinterpret_cast<thread const depthcube<T> &>(t);
}

template <typename T>
static inline depthcube_array<T> spvDepthCast(texturecube_array<T> t)
{
return reinterpret_cast<thread const depthcube_array<T> &>(t);
}

struct sProbeLight
{
float3 _all;
float3 x;
float3 y;
float3 z;
float closed;
};

struct sLie
{
float3 off;
float3 right;
float3 down;
float unit;
float away;
};

struct sTile
{
packed_float4x3 toTile;
packed_float4 away;
packed_float2 corner;
float size;
float edge;
float pixel;
float depth;
};

struct BoundTiles
{
sTile _all[1];
};

constant int shown_tmp [[function_constant(8)]];
constant int shown = is_function_constant_defined(shown_tmp) ? shown_tmp : 0;
constant bool _714 = (shown == 2);
constant bool _722 = (shown == 3);

struct sCamera
{
float4x4 toPicture;
packed_float4x3 view;
packed_float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
packed_float3 sky[4];
packed_float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
packed_float2 smallStart;
packed_float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

struct BoundCameras
{
sCamera _all[1];
};

struct sObject
{
packed_float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct BoundObjects
{
sObject _all[1];
};

struct Places
{
uint2 cameras;
uint2 objects;
uint2 materials;
uint2 lights;
uint2 shadows;
uint2 moves;
uint2 movements;
uint lastObject;
uint lastMaterial;
uint tile;
};

constant bool byLamp_tmp [[function_constant(4)]];
constant bool byLamp = is_function_constant_defined(byLamp_tmp) ? byLamp_tmp : false;
constant bool _844 = (!byLamp);
constant bool hasOcclusion_tmp [[function_constant(5)]];
constant bool hasOcclusion = is_function_constant_defined(hasOcclusion_tmp) ? hasOcclusion_tmp : true;
constant bool _878 = (!hasOcclusion);
constant bool onScreen_tmp [[function_constant(1)]];
constant bool onScreen = is_function_constant_defined(onScreen_tmp) ? onScreen_tmp : false;
constant bool _880 = (_878 || onScreen);
constant bool hasBounces_tmp [[function_constant(7)]];
constant bool hasBounces = is_function_constant_defined(hasBounces_tmp) ? hasBounces_tmp : false;
constant bool probed_tmp [[function_constant(15)]];
constant bool probed = is_function_constant_defined(probed_tmp) ? probed_tmp : false;

struct sMovement
{
packed_float4x4 toPicture;
packed_float4x4 toBefore;
packed_float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int iceLooks_tmp [[function_constant(11)]];
constant int iceLooks = is_function_constant_defined(iceLooks_tmp) ? iceLooks_tmp : 0;
constant bool _2596 = (iceLooks > 3);
constant int _2597 = _2596 ? 2 : 1;
constant int bumps_tmp [[function_constant(12)]];
constant int bumps = is_function_constant_defined(bumps_tmp) ? bumps_tmp : 0;
constant bool _2711 = (bumps == 1);
constant int wet_tmp [[function_constant(14)]];
constant int wet = is_function_constant_defined(wet_tmp) ? wet_tmp : 0;
constant bool _3342 = (wet == 1);
constant bool _3414 = (wet > 1);
constant bool _3472 = (wet == 1);
constant float finer_tmp [[function_constant(6)]];
constant float finer = is_function_constant_defined(finer_tmp) ? finer_tmp : 0.0;
constant bool _3651 = (shown != 0);

struct sMaterial
{
packed_float4 glow;
packed_float4 ambient;
packed_float4 diffuse;
packed_float4 specular;
packed_float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
uint layers[4];
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
packed_float4 polishes;
packed_float4 clears;
packed_float4 heights;
uint bumpPicture;
};

struct BoundMaterials
{
sMaterial _all[1];
};

constant bool _3775 = (bumps < 2);
constant bool _3854 = (bumps > 0);
constant bool _3901 = (bumps > 1);
constant bool _4150 = (bumps < 2);
constant bool _4217 = (bumps < 2);
constant bool _4284 = (bumps < 2);
constant bool _4351 = (bumps < 2);
constant bool _4466 = (bumps < 2);
constant bool _4528 = (bumps < 2);
constant bool _4590 = (bumps < 2);
constant bool _4652 = (bumps < 2);
constant bool _4719 = (iceLooks > 0);
constant bool _4781 = (wet > 0);
constant bool mirrors_tmp [[function_constant(9)]];
constant bool mirrors = is_function_constant_defined(mirrors_tmp) ? mirrors_tmp : false;
constant bool _4948 = (wet > 0);
constant int effect_tmp [[function_constant(13)]];
constant int effect = is_function_constant_defined(effect_tmp) ? effect_tmp : 0;
constant int halved_tmp [[function_constant(16)]];
constant int halved = is_function_constant_defined(halved_tmp) ? halved_tmp : 0;
constant bool oneHalved_tmp [[function_constant(17)]];
constant bool oneHalved = is_function_constant_defined(oneHalved_tmp) ? oneHalved_tmp : false;

struct sLight
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct BoundLights
{
sLight _all[1];
};

struct BoundPoints
{
uint _all[1];
};

struct sMove
{
float4x3 world;
uint2 points;
uint isNew;
};

struct BoundMoves
{
sMove _all[1];
};

constant bool holes_tmp [[function_constant(0)]];
constant bool holes = is_function_constant_defined(holes_tmp) ? holes_tmp : false;
constant bool shines_tmp [[function_constant(2)]];
constant bool shines = is_function_constant_defined(shines_tmp) ? shines_tmp : false;
constant bool soft_tmp [[function_constant(3)]];
constant bool soft = is_function_constant_defined(soft_tmp) ? soft_tmp : true;

constant spvUnsafeArray<float3, 4> _3774 = spvUnsafeArray<float3, 4>({ float3(0.0), float3(0.0), float3(0.0), float3(0.0) });
constant spvUnsafeArray<float2, 5> _5021 = spvUnsafeArray<float2, 5>({ float2(0.0), float2(0.89999997615814208984375, 0.4000000059604644775390625), float2(-0.4000000059604644775390625, 0.89999997615814208984375), float2(-0.89999997615814208984375, -0.4000000059604644775390625), float2(0.4000000059604644775390625, -0.89999997615814208984375) });

struct main0_out
{
float4 colour [[color(0)]];
};

struct main0_in
{
float4 shade [[user(locn0)]];
float3 gloss [[user(locn1)]];
float2 place [[user(locn2)]];
uint number [[user(locn4)]];
float3 facing [[user(locn5)]];
float3 seen [[user(locn6)]];
float4 weights [[user(locn7)]];
uint material [[user(locn8)]];
float open [[user(locn10)]];
float4 lamp [[user(locn12)]];
float4 haze [[user(locn13)]];
float3 toSun [[user(locn14), flat]];
float3 skyAlways [[user(locn15), flat]];
float3 skyX [[user(locn16), flat]];
float3 skyY [[user(locn17), flat]];
float3 skyZ [[user(locn18), flat]];
};

static inline __attribute__((always_inline))
float4 PictureAt(thread const uint& slot, thread const float2& at, thread const float2& right, thread const float2& down, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers)
{
float4 _252;
if (slot == 0u)
{
_252 = pictures[0].sample(samplers[4], at, gradient2d(right, down));
}
else
{
float4 _284;
if (slot == 1u)
{
_284 = pictures[1].sample(samplers[4], at, gradient2d(right, down));
}
else
{
float4 _301;
if (slot == 2u)
{
_301 = pictures[2].sample(samplers[4], at, gradient2d(right, down));
}
else
{
_301 = pictures[3].sample(samplers[4], at, gradient2d(right, down));
}
_284 = _301;
}
_252 = _284;
}
return _252;
}

static inline __attribute__((always_inline))
float3 ShowSurface(thread const float3& picture, thread const float3& facing, thread const uint& number)
{
if (_714)
{
return (facing * 0.5) + float3(0.5);
}
if (_722)
{
float3 _728;
if (number == 4294967295u)
{
_728 = float3(0.5);
}
else
{
_728 = unpack_unorm4x8_to_float((number + 1u) * 2654435761u).xyz;
}
return _728;
}
return picture;
}

static inline __attribute__((always_inline))
sLie FindLie(thread const float2& right, thread const float2& down, thread const float2& size, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float3& seen)
{
float3 x = dfdx(seen);
float3 y = dfdy(seen);
sLie lie;
if (_2711)
{
float3 wide = x * 100.0;
float3 high = y * 100.0;
float3 off = cross(wide, high);
float3 a = cross(high, off);
float3 b = cross(off, wide);
lie.off = off;
lie.right = fast::normalize(((a * right.x) + (b * down.x)) + float3(1.0000000458137049657431332655433e-18));
lie.down = fast::normalize(((a * right.y) + (b * down.y)) + float3(1.0000000458137049657431332655433e-18));
lie.unit = 0.0;
lie.away = sqrt(fast::max(dot(right * size, right * size), dot(down * size, down * size)));
return lie;
}
lie.off = fast::normalize(cross(x, y) + float3(0.0, 9.9999999600419720025001879548654e-13, 0.0));
lie.off *= ((dot(lie.off, float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].eye) - seen) < 0.0) ? (-1.0) : 1.0);
float3 a_1 = cross(y, lie.off);
float3 b_1 = cross(lie.off, x);
float whole = dot(x, a_1);
float3 u = ((a_1 * right.x) + (b_1 * down.x)) / float3((abs(whole) < 9.9999999600419720025001879548654e-13) ? 9.9999999600419720025001879548654e-13 : whole);
float3 v = ((a_1 * right.y) + (b_1 * down.y)) / float3((abs(whole) < 9.9999999600419720025001879548654e-13) ? 9.9999999600419720025001879548654e-13 : whole);
float across = fast::max(length(u), 9.9999999392252902907785028219223e-09);
float along = fast::max(length(v), 9.9999999392252902907785028219223e-09);
lie.right = u / float3(across);
lie.down = v / float3(along);
lie.unit = 1.0 / fast::max(across * size.x, 9.9999999392252902907785028219223e-09);
lie.away = fast::max(length(right * size), length(down * size));
return lie;
}

static inline __attribute__((always_inline))
float GetHeight(thread const uint& picture, thread const uint& way, thread const float2& at, thread const float2& right, thread const float2& down, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers)
{
uint param = picture;
float2 param_1 = at;
float2 param_2 = right;
float2 param_3 = down;
return sqrt(dot(PictureAt(param, param_1, param_2, param_3, pictures, samplers).xyz, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)));
}

static inline __attribute__((always_inline))
float2 Shift(thread const sLie& lie, thread const float2& size, thread const float& here, thread const float& around, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float3& seen)
{
float3 toEye = fast::normalize(float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].eye) - seen);
float2 way = (float2(dot(lie.right, toEye), dot(lie.down, toEye)) / float2(fast::max(dot(lie.off, toEye), 0.300000011920928955078125))) * ((here - around) * 10.0);
return ((-way) * fast::min(1.0, 6.0 / fast::max(length(way), 9.9999999747524270787835121154785e-07))) / size;
}

static inline __attribute__((always_inline))
float3 Bend(thread const sLie& lie, thread const float3& normal, thread const float2& slope)
{
return fast::normalize((normal - (lie.right * slope.x)) - (lie.down * slope.y));
}

static inline __attribute__((always_inline))
float4 GetChange(thread const float3& normal, thread const float3& bent, thread float3& toSun, thread float3& skyAlways, thread float3& skyX, thread float3& skyY, thread float3& skyZ)
{
float _2978;
if (all(toSun == float3(0.0)))
{
_2978 = 1.0;
}
else
{
_2978 = fast::clamp(fast::max(dot(bent, toSun), 0.0) / fast::max(dot(normal, toSun), 0.20000000298023223876953125), 0.0, 2.0);
}
float change = _2978;
return float4(fast::clamp(((skyAlways + (skyX * bent.x)) + (skyY * bent.y)) + (skyZ * bent.z), float3(0.20000000298023223876953125), float3(2.0)) / fast::clamp(((skyAlways + (skyX * normal.x)) + (skyY * normal.y)) + (skyZ * normal.z), float3(0.20000000298023223876953125), float3(2.0)), change);
}

static inline __attribute__((always_inline))
float Compare(thread const uint& map, thread const float2& at, thread const float& depth, thread const float2& across, texture2d<float> shadowMap, sampler shadowMapSmplr)
{
float3 _379 = float3(at / across, depth);
return spvDepthCast(shadowMap).sample_compare(shadowMapSmplr, _379.xy, _379.z, level(0.0));
}

static inline __attribute__((always_inline))
float GetLampShadow(thread const uint& number, thread const uint& map, thread const float3& seen, thread const float3& normal, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles)
{
float away = dot(float4(boundTiles._all[number].away), float4(seen, 1.0));
bool _578 = away <= 0.0;
bool _588;
if (!_578)
{
_588 = away >= boundTiles._all[number].depth;
}
else
{
_588 = _578;
}
if (_588)
{
return 1.0;
}
float4 off = float4(seen + (((normal * boundTiles._all[number].pixel) * away) * 2.0), 1.0);
float3 there = (float4x3(float3(boundTiles._all[number].toTile[0]), float3(boundTiles._all[number].toTile[1]), float3(boundTiles._all[number].toTile[2]), float3(boundTiles._all[number].toTile[3])) * off) / float3(dot(float4(boundTiles._all[number].away), off));
float outside = fast::max(abs(there.x), abs(there.y));
bool _633 = outside > (1.0 - boundTiles._all[number].edge);
bool _640;
if (!_633)
{
_640 = there.z <= 0.0;
}
else
{
_640 = _633;
}
if (_640)
{
return 1.0;
}
float2 across = float2(int2(pictures[4].get_width(), pictures[4].get_height()));
float2 at = float2(boundTiles._all[number].corner) + (((there.xy * 0.5) + float2(0.5)) * boundTiles._all[number].size);
float light = 0.0;
for (int j = 0; j < 4; j++)
{
uint param = map;
float2 param_1 = at + ((float2(float(j & 1), float(j >> 1)) - float2(0.5)) * 1.5);
float param_2 = there.z;
float2 param_3 = across;
light += Compare(param, param_1, param_2, param_3, shadowMap, shadowMapSmplr);
}
return mix(light * 0.25, 1.0, smoothstep(0.800000011920928955078125, 1.0 - boundTiles._all[number].edge, outside));
}

static inline __attribute__((always_inline))
float GetLamp(thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float3& facing, thread float3& seen)
{
float _845;
if (_844)
{
_845 = 1.0;
}
else
{
uint param = boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].lampTile;
uint param_1 = boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].shadowMap;
float3 param_2 = seen;
float3 param_3 = fast::normalize(facing + float3(0.0, 9.9999997473787516355514526367188e-06, 0.0));
_845 = GetLampShadow(param, param_1, param_2, param_3, pictures, samplers, shadowMap, shadowMapSmplr, boundTiles);
}
return _845;
}

static inline __attribute__((always_inline))
float GetLampLoss(thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float3& facing, thread float3& seen, thread float4& lamp)
{
bool _3625;
if (byLamp)
{
_3625 = fast::max(lamp.x, fast::max(lamp.y, lamp.z)) > 0.0040000001899898052215576171875;
}
else
{
_3625 = byLamp;
}
float _3626;
if (_3625)
{
_3626 = 1.0 - GetLamp(pictures, samplers, shadowMap, shadowMapSmplr, boundTiles, boundCameras, boundObjects, number, _763, facing, seen);
}
else
{
_3626 = 0.0;
}
return _3626;
}

static inline __attribute__((always_inline))
float3 ToLinear(thread const float3& seen)
{
return select(powr((seen + float3(0.054999999701976776123046875)) / float3(1.05499994754791259765625), float3(2.400000095367431640625)), seen / float3(12.9200000762939453125), seen <= float3(0.040449999272823333740234375));
}

static inline __attribute__((always_inline))
float3 ToSeenBeyond(thread const float3& light)
{
return select((powr(light, float3(0.4166666567325592041015625)) * 1.05499994754791259765625) - float3(0.054999999701976776123046875), light * 12.9200000762939453125, light <= float3(0.003130800090730190277099609375));
}

static inline __attribute__((always_inline))
float3 ToSeen(thread const float3& light)
{
float3 param = fast::clamp(light, float3(0.0), float3(1.0));
return ToSeenBeyond(param);
}

static inline __attribute__((always_inline))
float4 GetFree(thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float4& gl_FragCoord, thread float& depthSlope)
{
bool _894;
if (!_880)
{
_894 = boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].occlusion == 4294967295u;
}
else
{
_894 = _880;
}
if (_894)
{
return float4(1.0, 0.0, 0.0, 0.0);
}
float2 nearness = boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].nearness;
float2 at = (gl_FragCoord.xy * 0.5) - float2(0.5);
float2 corner = floor(at);
float2 part = at - corner;
float here = (nearness.x * gl_FragCoord.z) + nearness.y;
float slope = abs(nearness.x) * depthSlope;
float2 place = (corner + float2(1.0)) / float2(int2(pictures[6].get_width(), pictures[6].get_height()));
float4 free = pictures[7].gather(samplers[0], place, int2(0), component::x);
float4 there = (pictures[6].gather(samplers[0], place, int2(0), component::x) * nearness.x) + float4(nearness.y);
float4 near = float4((1.0 - part.x) * part.y, part.x * part.y, part.x * (1.0 - part.y), (1.0 - part.x) * (1.0 - part.y));
float4 weights = near * fast::max(float4(1.0) - (abs(there - float4(here)) / float4((abs(here) * 0.0199999995529651641845703125) + (slope * 3.0))), float4(0.0));
float _all = dot(weights, float4(1.0)) + 0.001000000047497451305389404296875;
float3 light = float3(0.0);
if (hasBounces)
{
light = float3(dot(pictures[7].gather(samplers[0], place, int2(0), component::y), weights), dot(pictures[7].gather(samplers[0], place, int2(0), component::z), weights), dot(pictures[7].gather(samplers[0], place, int2(0), component::w), weights));
}
return float4(dot(free, weights) + 0.001000000047497451305389404296875, light) / float4(_all);
}

static inline __attribute__((always_inline))
float3 GetIce(thread const float3& own, thread float& part, thread const float3& at, thread const float3& right, thread const float3& down, thread float3& off, thread const float3& toEye, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float3& seen)
{
float away = distance(seen, float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].eye));
part *= fast::clamp((150.0 - away) / 60.0, 0.0, 1.0);
if (part < 0.0199999995529651641845703125)
{
return own;
}
off *= ((dot(off, toEye) < 0.0) ? (-1.0) : 1.0);
float3 way = refract(-toEye, off, 0.763358771800994873046875);
float3 side = abs(off);
float3 inside = way / float3(fast::max(-dot(way, off), 0.300000011920928955078125));
float2 _2370;
if (side.y >= fast::max(side.x, side.z))
{
_2370 = at.xz;
}
else
{
float2 _2381;
if (side.x >= side.z)
{
_2381 = at.zy;
}
else
{
_2381 = at.xy;
}
_2370 = _2381;
}
float2 place = _2370 / float2(26.0);
float2 _2403;
if (side.y >= fast::max(side.x, side.z))
{
_2403 = inside.xz;
}
else
{
float2 _2414;
if (side.x >= side.z)
{
_2414 = inside.zy;
}
else
{
_2414 = inside.xy;
}
_2403 = _2414;
}
float2 slide = _2403 / float2(26.0);
float2 _2435;
if (side.y >= fast::max(side.x, side.z))
{
_2435 = right.xz;
}
else
{
float2 _2446;
if (side.x >= side.z)
{
_2446 = right.zy;
}
else
{
_2446 = right.xy;
}
_2435 = _2446;
}
float2 wide = _2435 / float2(26.0);
float2 _2467;
if (side.y >= fast::max(side.x, side.z))
{
_2467 = down.xz;
}
else
{
float2 _2478;
if (side.x >= side.z)
{
_2478 = down.zy;
}
else
{
_2478 = down.xy;
}
_2467 = _2478;
}
float2 high = _2467 / float2(26.0);
float step_ = 1.60000002384185791015625 / float(iceLooks);
float least = (length(slide) * step_) * 0.4000000059604644775390625;
float pixel = fast::max(length(wide), length(high));
float2 _2512;
if (pixel < least)
{
_2512 = float2(least, 0.0);
}
else
{
_2512 = wide;
}
float2 smearWide = _2512;
float2 _2524;
if (pixel < least)
{
_2524 = float2(0.0, least);
}
else
{
_2524 = high;
}
float2 smearHigh = _2524;
float left = 1.0;
float3 white = float3(0.0);
for (int i = 0; i < iceLooks; i++)
{
float depth = step_ * (float(i) + 0.5);
float hit = fast::min((pictures[5].sample(samplers[4], (place + (slide * depth)), gradient2d(smearWide, smearHigh)).x * (1.0 - (depth / 1.60000002384185791015625))) * 0.89999997615814208984375, 1.0);
white += (exp(float3(-0.60000002384185791015625, -0.17000000178813934326171875, -0.0500000007450580596923828125) * depth) * (left * hit));
left *= (1.0 - hit);
}
for (int i_1 = 0; i_1 < _2597; i_1++)
{
float depth_1 = 0.5 + (1.10000002384185791015625 * float(i_1));
float hit_1 = pictures[5].sample(samplers[4], (((place.yx + (slide.yx * depth_1)) * 1.7000000476837158203125) + float2(0.37000000476837158203125 * float(i_1))), gradient2d(wide.yx * 1.7000000476837158203125, high.yx * 1.7000000476837158203125)).y * (0.60000002384185791015625 - (0.25 * float(i_1)));
white += (exp(float3(-0.60000002384185791015625, -0.17000000178813934326171875, -0.0500000007450580596923828125) * depth_1) * (left * hit_1));
left *= (1.0 - hit_1);
}
float clouds = pictures[5].sample(samplers[4], ((place * 0.60000002384185791015625) + ((slide * 0.60000002384185791015625) * 1.60000002384185791015625)), gradient2d(wide * 0.60000002384185791015625, high * 0.60000002384185791015625)).z;
float3 crack = fast::min((own * 2.5) + float3(0.0199999995529651641845703125), float3(0.75, 0.87999999523162841796875, 0.949999988079071044921875));
return mix(own, ((own * exp(float3(-0.60000002384185791015625, -0.17000000178813934326171875, -0.0500000007450580596923828125) * fast::max((clouds * 3.2000000476837158203125) - 0.60000002384185791015625, 0.0))) * left) + (white * crack), float3(part));
}

static inline __attribute__((always_inline))
float GetChance(thread const float2& cell)
{
uint2 at = uint2(int2(cell));
uint mixed = (at.x * 2654435761u) + ((at.y ^ (at.x >> uint(15))) * 2246822519u);
mixed = (mixed ^ (mixed >> uint(15))) * 3266489917u;
return float((mixed >> uint(8)) & 65535u) / 65535.0;
}

static inline __attribute__((always_inline))
float3 GetHills(thread const float2& at)
{
float2 cell = floor(at);
float2 part = at - cell;
float2 smooth_ = ((part * part) * part) * ((part * ((part * 6.0) - float2(15.0))) + float2(10.0));
float2 steep = ((part * 30.0) * part) * ((part * (part - float2(2.0))) + float2(1.0));
float2 param = cell;
float a = GetChance(param);
float2 param_1 = cell + float2(1.0, 0.0);
float b = GetChance(param_1);
float2 param_2 = cell + float2(0.0, 1.0);
float c = GetChance(param_2);
float2 param_3 = cell + float2(1.0);
float d = GetChance(param_3);
float both = ((a - b) - c) + d;
return float3(((a + ((b - a) * smooth_.x)) + ((c - a) * smooth_.y)) + ((both * smooth_.x) * smooth_.y), steep * (float2(b - a, c - a) + (smooth_.yx * both)));
}

static inline __attribute__((always_inline))
float GetPuddle(thread const float3& normal, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float3& seen)
{
float level0 = smoothstep(0.930000007152557373046875, 0.98500001430511474609375, normal.y);
if (level0 <= 0.0)
{
return 0.0;
}
float2 param = seen.xz / float2(11.0);
float large = GetHills(param).x;
if (_3342)
{
return level0 * smoothstep(0.0, 0.0599999986588954925537109375, large - mix(0.87000000476837158203125, 0.62000000476837158203125, boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].puddles));
}
float2 param_1 = (seen.zx / float2(3.7000000476837158203125)) + float2(7.0);
return level0 * smoothstep(0.0, 0.0599999986588954925537109375, ((large * 0.699999988079071044921875) + (GetHills(param_1).x * 0.300000011920928955078125)) - mix(0.810000002384185791015625, 0.569999992847442626953125, boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].puddles));
}

static inline __attribute__((always_inline))
float3 GetBounced(thread const float& free, thread const float3& own)
{
if (hasBounces)
{
return float3(free);
}
return fast::max(float3(free), ((((((own * 2.040400028228759765625) - float3(0.3323999941349029541015625)) * free) + (float3(0.6417000293731689453125) - (own * 4.79510021209716796875))) * free) + ((own * 2.755199909210205078125) + float3(0.69029998779296875))) * free);
}

static inline __attribute__((always_inline))
float3 GetFrom(thread const sProbeLight& light, thread const float3& normal)
{
float3 result;
for (int i = 0; i < 3; i++)
{
float _all = light._all[i];
float3 way = float3(light.x[i], light.y[i], light.z[i]);
float size = length(way);
if ((_all <= 9.9999999747524270787835121154785e-07) || (size <= 9.9999999747524270787835121154785e-07))
{
result[i] = fast::max(_all, 0.0);
continue;
}
float part = fast::min(size / _all, 0.999000012874603271484375);
float q = 0.5 + (0.5 * dot(way / float3(size), normal));
float p = 1.0 + (2.0 * part);
float a = (1.0 - part) / (1.0 + part);
result[i] = _all * (a + (((1.0 - a) * (p + 1.0)) * powr(fast::max(q, 0.0), p)));
}
return result;
}

static inline __attribute__((always_inline))
float3 GetEverywhere(thread const float3& across, thread const float3& facing, thread sProbeLight& around_, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float3& seen)
{
float3 toEye = fast::normalize(float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].eye) - seen);
float3 off = fast::normalize((across * ((dot(across, toEye) < 0.0) ? (-1.0) : 1.0)) + (toEye * 9.999999717180685365747194737196e-10));
float3 _1232;
if (dot(facing, facing) > 9.9999997473787516355514526367188e-05)
{
_1232 = fast::normalize(facing) * ((dot(facing, off) < 0.0) ? (-1.0) : 1.0);
}
else
{
_1232 = off;
}
float3 normal = _1232;
sProbeLight param = around_;
float3 param_1 = normal;
return GetFrom(param, param_1);
}

static inline __attribute__((always_inline))
float GetSunShadow(thread const uint& first, thread const uint& count, thread const uint& map, thread const float3& seen, thread const float3& normal, texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles)
{
float3 there = float3(0.0);
float outside = 0.0;
uint i = first;
for (; i < (first + count); i++)
{
there = float4x3(float3(boundTiles._all[i].toTile[0]), float3(boundTiles._all[i].toTile[1]), float3(boundTiles._all[i].toTile[2]), float3(boundTiles._all[i].toTile[3])) * float4(seen + ((normal * boundTiles._all[i].pixel) * 1.5), 1.0);
outside = fast::max(abs(there.x), abs(there.y));
bool _436 = outside <= (1.0 - boundTiles._all[i].edge);
bool _442;
if (_436)
{
_442 = there.z <= 1.0;
}
else
{
_442 = _436;
}
if (_442)
{
break;
}
}
if (i == (first + count))
{
return 1.0;
}
float2 across = float2(int2(shadowMap.get_width(), shadowMap.get_height()));
float2 at = float2(boundTiles._all[i].corner) + (((there.xy * 0.5) + float2(0.5)) * boundTiles._all[i].size);
uint param = map;
float2 param_1 = at - float2(0.5);
float param_2 = there.z;
float2 param_3 = across;
uint param_4 = map;
float2 param_5 = at + float2(0.5);
float param_6 = there.z;
float2 param_7 = across;
float light = 0.5 * (Compare(param, param_1, param_2, param_3, shadowMap, shadowMapSmplr) + Compare(param_4, param_5, param_6, param_7, shadowMap, shadowMapSmplr));
if ((light > 0.0) && (light < 1.0))
{
uint param_8 = map;
float2 param_9 = at + float2(0.5, -0.5);
float param_10 = there.z;
float2 param_11 = across;
uint param_12 = map;
float2 param_13 = at + float2(-0.5, 0.5);
float param_14 = there.z;
float2 param_15 = across;
light = (0.5 * light) + (0.25 * (Compare(param_8, param_9, param_10, param_11, shadowMap, shadowMapSmplr) + Compare(param_12, param_13, param_14, param_15, shadowMap, shadowMapSmplr)));
}
float _549;
if ((i + 1u) == (first + count))
{
_549 = mix(light, 1.0, smoothstep(0.800000011920928955078125, 1.0 - boundTiles._all[i].edge, outside));
}
else
{
_549 = light;
}
return _549;
}

static inline __attribute__((always_inline))
float GetShadow(texture2d<float> shadowMap, sampler shadowMapSmplr, const device BoundTiles& boundTiles, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float3& facing, thread float3& seen)
{
if (boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].numTiles == 0u)
{
return 1.0;
}
float3 normal = fast::normalize(facing + float3(0.0, 9.9999997473787516355514526367188e-06, 0.0));
float3 place = seen + ((normal * fast::max(distance(seen, float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].eye)) - 30.0, 0.0)) * 0.02999999932944774627685546875);
uint param = boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].firstTile;
uint param_1 = boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].numTiles;
uint param_2 = boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].shadowMap;
float3 param_3 = place;
float3 param_4 = normal;
return GetSunShadow(param, param_1, param_2, param_3, param_4, shadowMap, shadowMapSmplr, boundTiles);
}

static inline __attribute__((always_inline))
float3 GetMirrored(thread const float3& straight, thread const float& roughness, thread const float& up)
{
float4 r = (float4(-1.0, -0.0274999998509883880615234375, -0.572000026702880859375, 0.02199999988079071044921875) * roughness) + float4(1.0, 0.0425000004470348358154296875, 1.03999996185302734375, -0.039999999105930328369140625);
float2 parts = (float2(-1.03999996185302734375, 1.03999996185302734375) * ((fast::min(r.x * r.x, exp2((-9.27999973297119140625) * up)) * r.x) + r.y)) + r.zw;
return fast::clamp((straight * parts.x) + float3(parts.y), float3(0.0), float3(1.0));
}

static inline __attribute__((always_inline))
float GetSolidNearness(thread const float2& at, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763)
{
int2 pixel = int2(round((at - float2(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStart)) / float2(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStep)));
return (((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].nearness)[0u] * pictures[6].read(uint2(pixel), 0).x) + ((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].nearness)[1u];
}

static inline __attribute__((always_inline))
float4 FindOnPicture(thread const float3& way, thread const float& roughness, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float4& gl_FragCoord, const device BoundMovements& boundMovements)
{
if ((boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].last == 4294967295u) || (roughness > 0.60000002384185791015625))
{
return float4(0.0);
}
float3 start = float3(float2(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStart) + (float2(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStep) * ((gl_FragCoord.xy * 0.5) - float2(0.5))), gl_FragCoord.z);
float4 ahead = boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].toPicture * float4(way, 0.0);
float3 along = ahead.xyz - (start * ahead.w);
float3 side = float3(along > float3(0.0));
float3 edges = (mix(float3(-1.0, -1.0, 0.0), float3(1.0), side) - start) / select(along, float3(9.999999717180685365747194737196e-10), abs(along) < float3(9.999999717180685365747194737196e-10));
float most = fast::max(fast::min(edges.x, fast::min(edges.y, edges.z)), 0.0);
if (ahead.w > 0.0)
{
most = fast::min(most, 1.0 / ahead.w);
}
float pixels = length((along.xy * most) / float2(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStep));
float looks = fast::clamp(ceil(pixels / 12.0), 6.0, 32.0);
if (pixels < 2.0)
{
return float4(0.0);
}
float before = 0.0;
float found = -1.0;
bool wasBehind = false;
float turn = fract(52.98291778564453125 * fract(dot(gl_FragCoord.xy + (fract(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].jitter * 5077.0) * 64.0), float2(0.067110560834407806396484375, 0.005837149918079376220703125))));
for (int i = 0; (i < int(looks)) && (found < 0.0); i++)
{
float part = (float(i) + turn) / looks;
float now = ((most * part) * part) * 0.999000012874603271484375;
float3 at = start + (along * now);
float2 param = at.xy;
bool isBehind = GetSolidNearness(param, pictures, samplers, boundCameras, boundObjects, number, _763) > (((((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].nearness)[0u] * at.z) + ((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].nearness)[1u]) * 1.0030000209808349609375);
if (isBehind && (!wasBehind))
{
float front = before;
float behind = now;
for (int j = 0; j < 6; j++)
{
float middle = (front + behind) * 0.5;
float3 there = start + (along * middle);
float2 param_1 = there.xy;
if (GetSolidNearness(param_1, pictures, samplers, boundCameras, boundObjects, number, _763) > (((((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].nearness)[0u] * there.z) + ((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].nearness)[1u]) * 1.0030000209808349609375))
{
behind = middle;
}
else
{
front = middle;
}
}
float3 there_1 = start + (along * behind);
float2 param_2 = there_1.xy;
if (GetSolidNearness(param_2, pictures, samplers, boundCameras, boundObjects, number, _763) < (((((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].nearness)[0u] * there_1.z) + ((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].nearness)[1u]) * 1.03299999237060546875))
{
found = behind;
}
}
wasBehind = isBehind;
before = now;
}
if (found < 0.0)
{
return float4(0.0);
}
float3 hit = start + (along * found);
float4 old = float4x4(float4(boundMovements._all[boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].movement].toBefore[0]), float4(boundMovements._all[boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].movement].toBefore[1]), float4(boundMovements._all[boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].movement].toBefore[2]), float4(boundMovements._all[boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].movement].toBefore[3])) * float4(hit.xy, hit.z - 1.0, 1.0);
if (old.w <= 0.0)
{
return float4(0.0);
}
float2 there_2 = old.xy / float2(old.w);
float2 size = float2(int2(pictures[8].get_width(), pictures[8].get_height()));
float2 edge = float2(1.0) - fast::max(abs(hit.xy), abs(there_2));
float sure = fast::clamp(fast::min(edge.x, edge.y) * 8.0, 0.0, 1.0);
if (sure <= 0.0)
{
return float4(0.0);
}
float here = 1.0 / gl_FragCoord.w;
float _distance = (found * here) / fast::max(1.0 - (ahead.w * found), 9.9999999747524270787835121154785e-07);
float depth = here + (ahead.w * _distance);
float focal = length(float3(((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].toPicture[0])[0u], ((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].toPicture[1])[0u], ((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].toPicture[2])[0u]));
float wide = fast::min((((roughness * roughness) * _distance) * focal) / (fast::max(depth, 9.9999997473787516355514526367188e-05) * ((device float*)&boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStep)[0u]), 24.0) * 2.0;
float2 middle_1 = (((there_2 - float2(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStart)) / float2(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStep)) * 2.0) + float2(1.0);
float2 low = (((float2(-1.0) - float2(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStart)) / float2(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStep)) * 2.0) + float2(1.5);
float2 high = (((float2(1.0) - float2(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStart)) / float2(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].smallStep)) * 2.0) + float2(0.5);
float3 light = float3(0.0);
float3 _2129;
for (int i_1 = 0; i_1 < 8; i_1++)
{
float around = float(i_1) * 2.3999631404876708984375;
float far = sqrt((float(i_1) + 0.5) / 8.0) * wide;
float3 one = pictures[8].sample(samplers[0], (fast::clamp(middle_1 + (float2(cos(around), sin(around)) * far), low, high) / size), level(0.0)).xyz;
if (any(isnan(one)))
{
_2129 = float3(0.0);
}
else
{
_2129 = fast::clamp(one, float3(0.0), float3(4.0));
}
light += _2129;
}
return float4(light / float3(8.0), sure);
}

static inline __attribute__((always_inline))
float3 GetSky(thread const float3& always, thread const float3& x, thread const float3& y, thread const float3& z, thread const float3& facing, thread const float& open)
{
float size = length(facing);
if (size == 0.0)
{
return float3(1.0);
}
return mix(float3(1.0), fast::clamp(always + ((((x * facing.x) + (y * facing.y)) + (z * facing.z)) / float3(size)), float3(0.20000000298023223876953125), float3(2.0)), float3(open));
}

static inline __attribute__((always_inline))
float3 GetSurroundings(thread const float3& way, thread const float& roughness, thread const float3& everywhere, thread sProbeLight& around_, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread const array<texturecube<float>, 24>& cubes, thread float& open)
{
float3 _1303;
if (probed)
{
sProbeLight param = around_;
float3 param_1 = way;
_1303 = GetFrom(param, param_1);
}
else
{
float3 param_2 = float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].sky[0]);
float3 param_3 = float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].sky[1]);
float3 param_4 = float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].sky[2]);
float3 param_5 = float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].sky[3]);
float3 param_6 = way;
float param_7 = 1.0;
_1303 = everywhere * GetSky(param_2, param_3, param_4, param_5, param_6, param_7);
}
float3 comes = _1303;
float3 sky = comes;
bool _1366 = boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].skyCube != 4294967295u;
bool _1373;
if (_1366)
{
_1373 = way.y > (-0.1500000059604644775390625);
}
else
{
_1373 = _1366;
}
if (_1373)
{
float size = float(int2(cubes[1].get_width(), cubes[1].get_height()).x);
float level0 = log2(fast::max(((roughness * roughness) * size) * 1.2999999523162841796875, 1.0));
float3 side = float3(-way.z, -way.y, way.x);
float3 there = cubes[1].sample(samplers[0], side, level(level0)).xyz;
if (probed)
{
float3 whole = cubes[1].sample(samplers[0], side, level(fast::max(level0, log2(size) - 1.0))).xyz;
there *= fast::min(dot(comes, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)) / fast::max(dot(whole, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 9.9999997473787516355514526367188e-05), 1.0);
}
sky = mix(sky, there, float3(smoothstep(-0.1500000059604644775390625, 0.0500000007450580596923828125, way.y)));
}
float3 _1459;
if (probed)
{
_1459 = sky;
}
else
{
_1459 = mix(everywhere, sky, float3(open));
}
return _1459;
}

static inline __attribute__((always_inline))
float3 GetReflected(thread float3& flatNormal, thread const float3& straight, thread const float& roughness, thread const float& free, thread const float3& everywhere, thread float3& part, thread sProbeLight& around_, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float3& facing, thread float3& seen, thread float4& gl_FragCoord, thread const array<texturecube<float>, 24>& cubes, thread float& open, const device BoundMovements& boundMovements)
{
float3 toEye = fast::normalize(float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].eye) - seen);
flatNormal *= ((dot(flatNormal, toEye) < 0.0) ? (-1.0) : 1.0);
float3 _2177;
if (dot(facing, facing) > 9.9999997473787516355514526367188e-05)
{
_2177 = fast::normalize(facing) * ((dot(facing, flatNormal) < 0.0) ? (-1.0) : 1.0);
}
else
{
_2177 = fast::normalize(flatNormal + (toEye * 9.999999717180685365747194737196e-10));
}
float3 normal = _2177;
float up = dot(normal, toEye);
if (up < 0.00200000009499490261077880859375)
{
normal = fast::normalize(normal + (toEye * (0.00200000009499490261077880859375 - up)));
up = fast::max(dot(normal, toEye), 0.00200000009499490261077880859375);
}
float3 param = straight;
float param_1 = roughness;
float param_2 = up;
part = GetMirrored(param, param_1, param_2);
float3 way = reflect(-toEye, normal);
float _2230;
if (roughness < 0.20000000298023223876953125)
{
_2230 = 1.0;
}
else
{
_2230 = smoothstep(0.0599999986588954925537109375, 0.100000001490116119384765625, fast::max(part.x, fast::max(part.y, part.z)));
}
float worth = _2230;
float4 _2249;
if (worth > 0.0)
{
float3 param_3 = way;
float param_4 = roughness;
_2249 = FindOnPicture(param_3, param_4, pictures, samplers, boundCameras, boundObjects, number, _763, gl_FragCoord, boundMovements);
}
else
{
_2249 = float4(0.0);
}
float4 shown_1 = _2249;
shown_1.w *= worth;
float open_ = fast::clamp((powr(up + free, exp2((((-16.0) * roughness) * roughness) - 1.0)) - 1.0) + free, 0.0, 1.0);
float3 light = shown_1.xyz;
if (shown_1.w < 1.0)
{
float3 param_5 = way;
float param_6 = roughness;
float3 param_7 = everywhere;
float3 rest = GetSurroundings(param_5, param_6, param_7, around_, samplers, boundCameras, boundObjects, number, _763, cubes, open) * open_;
light = mix(rest, shown_1.xyz, float3(shown_1.w));
}
return light * part;
}

static inline __attribute__((always_inline))
float2 GetRings(thread const float2& at, thread const float& pixel, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763)
{
float seen_ = 1.0 - smoothstep(0.01200000010430812835693359375, 0.0599999986588954925537109375, pixel);
float2 _all = float2(0.0);
if (seen_ <= 0.0)
{
return _all;
}
for (int i = 0; i < 3; i++)
{
float2 grid = (at / float2(0.89999997615814208984375)) + (float2(0.37000000476837158203125, 0.61000001430511474609375) * float(i));
float2 cell = floor(grid);
float2 own = cell + (float2(57.0, 131.0) * float(i));
float2 param = own;
float now = (boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].time * 1.5) + (GetChance(param) * 7.0);
float turn = floor(now);
float age = now - turn;
float2 param_1 = own + (float2(13.0, 7.0) * turn);
float2 param_2 = (own + (float2(5.0, 17.0) * turn)) + float2(3.0);
float2 middle = float2(0.3499999940395355224609375) + (float2(GetChance(param_1), GetChance(param_2)) * 0.300000011920928955078125);
float2 way = (grid - cell) - middle;
float far = length(way);
float wave = far - (age * 0.300000011920928955078125);
_all += ((way / float2(fast::max(far, 0.001000000047497451305389404296875))) * ((sin(wave * 80.0) * exp(((-wave) * wave) * 700.0)) * (1.0 - age)));
}
return _all * (seen_ * 0.180000007152557373046875);
}

static inline __attribute__((always_inline))
float3 GetWetShine(thread const float3& normal, thread const float& puddle, thread const float& pixel, thread const float& free, thread const float3& everywhere, thread float& part, thread sProbeLight& around_, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 11>& samplers, const device BoundCameras& boundCameras, const device BoundObjects& boundObjects, thread uint& number, constant Places& _763, thread float3& seen, thread float4& gl_FragCoord, thread const array<texturecube<float>, 24>& cubes, thread float& open, const device BoundMovements& boundMovements)
{
float3 toEye = fast::normalize(float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].eye) - seen);
float3 off = normal;
if (puddle > 0.0)
{
float2 _3415;
if (_3414)
{
float2 param = seen.xz;
float param_1 = pixel;
_3415 = GetRings(param, param_1, boundCameras, boundObjects, number, _763);
}
else
{
_3415 = float2(0.0);
}
float2 rings = _3415;
off = fast::normalize(mix(normal, float3(-rings.x, 1.0, -rings.y), float3(puddle)));
}
float up = fast::max(dot(off, toEye), 0.00200000009499490261077880859375);
float roughness = mix(0.4000000059604644775390625, 0.0500000007450580596923828125, puddle);
float3 param_2 = float3(0.0199999995529651641845703125);
float param_3 = roughness;
float param_4 = up;
part = GetMirrored(param_2, param_3, param_4).x * mix(0.550000011920928955078125, 1.0, puddle);
float3 way = reflect(-toEye, off);
way = fast::normalize(float3(way.x, fast::max(way.y, 0.0199999995529651641845703125), way.z));
if (_3472)
{
float3 _3477;
if (puddle > 0.300000011920928955078125)
{
float3 param_5 = way;
float param_6 = roughness;
float3 param_7 = everywhere;
_3477 = GetSurroundings(param_5, param_6, param_7, around_, samplers, boundCameras, boundObjects, number, _763, cubes, open);
}
else
{
float3 param_8 = float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].sky[0]);
float3 param_9 = float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].sky[1]);
float3 param_10 = float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].sky[2]);
float3 param_11 = float3(boundCameras._all[boundObjects._all[min(number, _763.lastObject)].camera].sky[3]);
float3 param_12 = way;
float param_13 = 1.0;
_3477 = everywhere * GetSky(param_8, param_9, param_10, param_11, param_12, param_13);
}
return _3477 * (free * part);
}
bool _3538 = puddle > 0.300000011920928955078125;
bool _3543;
if (_3538)
{
_3543 = part > 0.02999999932944774627685546875;
}
else
{
_3543 = _3538;
}
float4 _3544;
if (_3543)
{
float3 param_14 = way;
float param_15 = roughness;
_3544 = FindOnPicture(param_14, param_15, pictures, samplers, boundCameras, boundObjects, number, _763, gl_FragCoord, boundMovements);
}
else
{
_3544 = float4(0.0);
}
float4 shown_ = _3544;
float _3555 = shown_.w;
float4 _3556 = shown_;
float3 _3558 = _3556.xyz * _3555;
shown_.x = _3558.x;
shown_.y = _3558.y;
shown_.z = _3558.z;
float2 side = float2(0.5) - float2(int2(gl_FragCoord.xy) & int2(1));
shown_ += (dfdx(shown_) * side.x);
shown_ += (dfdy(shown_) * side.y);
shown_ = fast::max(shown_, float4(0.0));
float3 param_16 = way;
float param_17 = roughness;
float3 param_18 = everywhere;
return (((GetSurroundings(param_16, param_17, param_18, around_, samplers, boundCameras, boundObjects, number, _763, cubes, open) * free) * (1.0 - fast::min(shown_.w, 1.0))) + shown_.xyz) * part;
}

fragment main0_out main0(main0_in in [[stage_in]], const device BoundTiles& boundTiles [[buffer(6)]], const device BoundCameras& boundCameras [[buffer(1)]], const device BoundObjects& boundObjects [[buffer(2)]], constant Places& _763 [[buffer(0)]], const device BoundMovements& boundMovements [[buffer(8)]], const device BoundMaterials& boundMaterials [[buffer(3)]], array<texture2d<float>, 24> pictures [[texture(0)]], texture2d<float> shadowMap [[texture(48)]], array<texturecube<float>, 24> cubes [[texture(24)]], array<sampler, 11> samplers [[sampler(0)]], sampler shadowMapSmplr [[sampler(11)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
sProbeLight around_ = sProbeLight{ float3(0.0), float3(0.0), float3(0.0), float3(0.0), 0.0 };
float depthSlope = fwidth(gl_FragCoord.z);
float2 right = dfdx(in.place) * exp2(finer);
float2 down = dfdy(in.place) * exp2(finer);
if (_3651)
{
float3 picture = float3(0.0);
if (0u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
uint param = 0u;
float2 param_1 = in.place;
float2 param_2 = right;
float2 param_3 = down;
picture += (PictureAt(param, param_1, param_2, param_3, pictures, samplers).xyz * in.weights.x);
}
if (1u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
uint param_4 = 1u;
float2 param_5 = in.place;
float2 param_6 = right;
float2 param_7 = down;
picture += (PictureAt(param_4, param_5, param_6, param_7, pictures, samplers).xyz * in.weights.y);
}
if (2u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
uint param_8 = 2u;
float2 param_9 = in.place;
float2 param_10 = right;
float2 param_11 = down;
picture += (PictureAt(param_8, param_9, param_10, param_11, pictures, samplers).xyz * in.weights.z);
}
if (3u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
uint param_12 = 3u;
float2 param_13 = in.place;
float2 param_14 = right;
float2 param_15 = down;
picture += (PictureAt(param_12, param_13, param_14, param_15, pictures, samplers).xyz * in.weights.w);
}
float3 param_16 = picture;
float3 param_17 = in.facing;
uint param_18 = 4294967295u;
out.colour = float4(ShowSurface(param_16, param_17, param_18), 1.0);
return out;
}
float2 place = in.place;
float4 change = float4(1.0);
spvUnsafeArray<float3, 4> layerColours = spvUnsafeArray<float3, 4>({ float3(0.0), float3(0.0), float3(0.0), float3(0.0) });
if (_3775)
{
if (0u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
uint param_19 = 0u;
float2 param_20 = place;
float2 param_21 = right;
float2 param_22 = down;
layerColours[0] = PictureAt(param_19, param_20, param_21, param_22, pictures, samplers).xyz;
}
}
if (1u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
uint param_23 = 1u;
float2 param_24 = place;
float2 param_25 = right;
float2 param_26 = down;
layerColours[1] = PictureAt(param_23, param_24, param_25, param_26, pictures, samplers).xyz;
}
if (2u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
uint param_27 = 2u;
float2 param_28 = place;
float2 param_29 = right;
float2 param_30 = down;
layerColours[2] = PictureAt(param_27, param_28, param_29, param_30, pictures, samplers).xyz;
}
if (3u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
uint param_31 = 3u;
float2 param_32 = place;
float2 param_33 = right;
float2 param_34 = down;
layerColours[3] = PictureAt(param_31, param_32, param_33, param_34, pictures, samplers).xyz;
}
if (_3854)
{
float2 size = float2(int2(pictures[0].get_width(), pictures[0].get_height()));
float2 param_35 = right;
float2 param_36 = down;
float2 param_37 = size;
sLie lie = FindLie(param_35, param_36, param_37, boundCameras, boundObjects, in.number, _763, in.seen);
float4 heights = in.weights * float4(boundMaterials._all[min(in.material, _763.lastMaterial)].heights);
float fade = fast::clamp(1.5 - (lie.away * 0.4000000059604644775390625), 0.0, 1.0);
bool _3891 = fade > 0.0;
bool _3898;
if (_3891)
{
_3898 = dot(heights, float4(1.0)) > 0.00999999977648258209228515625;
}
else
{
_3898 = _3891;
}
if (_3898)
{
if (_3901)
{
float here = 0.0;
float around = 0.0;
float wide = fast::max(4.0 / fast::max(lie.away, 0.001000000047497451305389404296875), 1.0);
if (0u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
if (heights.x > 0.00999999977648258209228515625)
{
uint param_38 = 0u;
uint param_39 = 4u;
float2 param_40 = place;
float2 param_41 = right * wide;
float2 param_42 = down * wide;
here += (GetHeight(param_38, param_39, param_40, param_41, param_42, pictures, samplers) * heights.x);
uint param_43 = 0u;
uint param_44 = 4u;
float2 param_45 = place;
float2 param_46 = float2(1.0, 0.0);
float2 param_47 = float2(0.0, 1.0);
around += (GetHeight(param_43, param_44, param_45, param_46, param_47, pictures, samplers) * heights.x);
}
}
if (1u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
if (heights.y > 0.00999999977648258209228515625)
{
uint param_48 = 1u;
uint param_49 = 4u;
float2 param_50 = place;
float2 param_51 = right * wide;
float2 param_52 = down * wide;
here += (GetHeight(param_48, param_49, param_50, param_51, param_52, pictures, samplers) * heights.y);
uint param_53 = 1u;
uint param_54 = 4u;
float2 param_55 = place;
float2 param_56 = float2(1.0, 0.0);
float2 param_57 = float2(0.0, 1.0);
around += (GetHeight(param_53, param_54, param_55, param_56, param_57, pictures, samplers) * heights.y);
}
}
if (2u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
if (heights.z > 0.00999999977648258209228515625)
{
uint param_58 = 2u;
uint param_59 = 4u;
float2 param_60 = place;
float2 param_61 = right * wide;
float2 param_62 = down * wide;
here += (GetHeight(param_58, param_59, param_60, param_61, param_62, pictures, samplers) * heights.z);
uint param_63 = 2u;
uint param_64 = 4u;
float2 param_65 = place;
float2 param_66 = float2(1.0, 0.0);
float2 param_67 = float2(0.0, 1.0);
around += (GetHeight(param_63, param_64, param_65, param_66, param_67, pictures, samplers) * heights.z);
}
}
if (3u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
if (heights.w > 0.00999999977648258209228515625)
{
uint param_68 = 3u;
uint param_69 = 4u;
float2 param_70 = place;
float2 param_71 = right * wide;
float2 param_72 = down * wide;
here += (GetHeight(param_68, param_69, param_70, param_71, param_72, pictures, samplers) * heights.w);
uint param_73 = 3u;
uint param_74 = 4u;
float2 param_75 = place;
float2 param_76 = float2(1.0, 0.0);
float2 param_77 = float2(0.0, 1.0);
around += (GetHeight(param_73, param_74, param_75, param_76, param_77, pictures, samplers) * heights.w);
}
}
sLie param_78 = lie;
float2 param_79 = size;
float param_80 = here;
float param_81 = around;
place += (Shift(param_78, param_79, param_80, param_81, boundCameras, boundObjects, in.number, _763, in.seen) * fade);
}
float2 slope = float2(0.0);
float2 wide_1 = float2(fast::max(lie.away, 1.0)) / size;
if (0u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
if (heights.x > 0.00999999977648258209228515625)
{
uint param_82 = 0u;
uint param_83 = 4u;
float2 param_84 = place + float2(wide_1.x, 0.0);
float2 param_85 = right;
float2 param_86 = down;
uint param_87 = 0u;
uint param_88 = 4u;
float2 param_89 = place + float2(0.0, wide_1.y);
float2 param_90 = right;
float2 param_91 = down;
float _4151;
if (_4150)
{
_4151 = sqrt(dot(layerColours[0], float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)));
}
else
{
uint param_92 = 0u;
uint param_93 = 4u;
float2 param_94 = place;
float2 param_95 = right;
float2 param_96 = down;
_4151 = GetHeight(param_92, param_93, param_94, param_95, param_96, pictures, samplers);
}
slope += ((float2(GetHeight(param_82, param_83, param_84, param_85, param_86, pictures, samplers), GetHeight(param_87, param_88, param_89, param_90, param_91, pictures, samplers)) - float2(_4151)) * heights.x);
}
}
if (1u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
if (heights.y > 0.00999999977648258209228515625)
{
uint param_97 = 1u;
uint param_98 = 4u;
float2 param_99 = place + float2(wide_1.x, 0.0);
float2 param_100 = right;
float2 param_101 = down;
uint param_102 = 1u;
uint param_103 = 4u;
float2 param_104 = place + float2(0.0, wide_1.y);
float2 param_105 = right;
float2 param_106 = down;
float _4218;
if (_4217)
{
_4218 = sqrt(dot(layerColours[1], float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)));
}
else
{
uint param_107 = 1u;
uint param_108 = 4u;
float2 param_109 = place;
float2 param_110 = right;
float2 param_111 = down;
_4218 = GetHeight(param_107, param_108, param_109, param_110, param_111, pictures, samplers);
}
slope += ((float2(GetHeight(param_97, param_98, param_99, param_100, param_101, pictures, samplers), GetHeight(param_102, param_103, param_104, param_105, param_106, pictures, samplers)) - float2(_4218)) * heights.y);
}
}
if (2u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
if (heights.z > 0.00999999977648258209228515625)
{
uint param_112 = 2u;
uint param_113 = 4u;
float2 param_114 = place + float2(wide_1.x, 0.0);
float2 param_115 = right;
float2 param_116 = down;
uint param_117 = 2u;
uint param_118 = 4u;
float2 param_119 = place + float2(0.0, wide_1.y);
float2 param_120 = right;
float2 param_121 = down;
float _4285;
if (_4284)
{
_4285 = sqrt(dot(layerColours[2], float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)));
}
else
{
uint param_122 = 2u;
uint param_123 = 4u;
float2 param_124 = place;
float2 param_125 = right;
float2 param_126 = down;
_4285 = GetHeight(param_122, param_123, param_124, param_125, param_126, pictures, samplers);
}
slope += ((float2(GetHeight(param_112, param_113, param_114, param_115, param_116, pictures, samplers), GetHeight(param_117, param_118, param_119, param_120, param_121, pictures, samplers)) - float2(_4285)) * heights.z);
}
}
if (3u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
if (heights.w > 0.00999999977648258209228515625)
{
uint param_127 = 3u;
uint param_128 = 4u;
float2 param_129 = place + float2(wide_1.x, 0.0);
float2 param_130 = right;
float2 param_131 = down;
uint param_132 = 3u;
uint param_133 = 4u;
float2 param_134 = place + float2(0.0, wide_1.y);
float2 param_135 = right;
float2 param_136 = down;
float _4352;
if (_4351)
{
)metal",
R"metal(_4352 = sqrt(dot(layerColours[3], float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)));
}
else
{
uint param_137 = 3u;
uint param_138 = 4u;
float2 param_139 = place;
float2 param_140 = right;
float2 param_141 = down;
_4352 = GetHeight(param_137, param_138, param_139, param_140, param_141, pictures, samplers);
}
slope += ((float2(GetHeight(param_127, param_128, param_129, param_130, param_131, pictures, samplers), GetHeight(param_132, param_133, param_134, param_135, param_136, pictures, samplers)) - float2(_4352)) * heights.w);
}
}
slope /= float2(fast::max(lie.away, 1.0));
float3 normal = fast::normalize(in.facing + float3(0.0, 9.9999997473787516355514526367188e-06, 0.0));
sLie param_142 = lie;
float3 param_143 = normal;
float2 param_144 = (slope * 10.0) * fade;
float3 param_145 = normal;
float3 param_146 = Bend(param_142, param_143, param_144);
change = GetChange(param_145, param_146, in.toSun, in.skyAlways, in.skyX, in.skyY, in.skyZ);
}
}
float3 plain = float3(0.0);
float3 _all = float3(0.0);
float3 dark = float3(0.0);
float3 lit = in.shade.xyz;
float3 inShadow = in.gloss;
float loss = GetLampLoss(pictures, samplers, shadowMap, shadowMapSmplr, boundTiles, boundCameras, boundObjects, in.number, _763, in.facing, in.seen, in.lamp);
if (loss > 0.0)
{
float3 param_147 = lit;
float3 param_148 = fast::max(ToLinear(param_147) - (in.lamp.xyz * loss), float3(0.0));
lit = ToSeen(param_148);
float3 param_149 = inShadow;
float3 param_150 = fast::max(ToLinear(param_149) - (in.lamp.xyz * loss), float3(0.0));
inShadow = ToSeen(param_150);
}
if (0u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
float3 _4451;
if (probed)
{
_4451 = float3(in.weights.x);
}
else
{
_4451 = fast::clamp(lit * in.weights.x, float3(0.0), float3(1.0));
}
float3 part = _4451;
float4 _4467;
if (_4466)
{
_4467 = float4(layerColours[0], 1.0);
}
else
{
uint param_151 = 0u;
float2 param_152 = place;
float2 param_153 = right;
float2 param_154 = down;
_4467 = PictureAt(param_151, param_152, param_153, param_154, pictures, samplers);
}
plain += (_4467.xyz * part);
_all += part;
dark += fast::clamp(inShadow * in.weights.x, float3(0.0), float3(1.0));
}
if (1u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
float3 _4513;
if (probed)
{
_4513 = float3(in.weights.y);
}
else
{
_4513 = fast::clamp(lit * in.weights.y, float3(0.0), float3(1.0));
}
float3 part_1 = _4513;
float4 _4529;
if (_4528)
{
_4529 = float4(layerColours[1], 1.0);
}
else
{
uint param_155 = 1u;
float2 param_156 = place;
float2 param_157 = right;
float2 param_158 = down;
_4529 = PictureAt(param_155, param_156, param_157, param_158, pictures, samplers);
}
plain += (_4529.xyz * part_1);
_all += part_1;
dark += fast::clamp(inShadow * in.weights.y, float3(0.0), float3(1.0));
}
if (2u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
float3 _4575;
if (probed)
{
_4575 = float3(in.weights.z);
}
else
{
_4575 = fast::clamp(lit * in.weights.z, float3(0.0), float3(1.0));
}
float3 part_2 = _4575;
float4 _4591;
if (_4590)
{
_4591 = float4(layerColours[2], 1.0);
}
else
{
uint param_159 = 2u;
float2 param_160 = place;
float2 param_161 = right;
float2 param_162 = down;
_4591 = PictureAt(param_159, param_160, param_161, param_162, pictures, samplers);
}
plain += (_4591.xyz * part_2);
_all += part_2;
dark += fast::clamp(inShadow * in.weights.z, float3(0.0), float3(1.0));
}
if (3u < boundMaterials._all[min(in.material, _763.lastMaterial)].numLayers)
{
float3 _4637;
if (probed)
{
_4637 = float3(in.weights.w);
}
else
{
_4637 = fast::clamp(lit * in.weights.w, float3(0.0), float3(1.0));
}
float3 part_3 = _4637;
float4 _4653;
if (_4652)
{
_4653 = float4(layerColours[3], 1.0);
}
else
{
uint param_163 = 3u;
float2 param_164 = place;
float2 param_165 = right;
float2 param_166 = down;
_4653 = PictureAt(param_163, param_164, param_165, param_166, pictures, samplers);
}
plain += (_4653.xyz * part_3);
_all += part_3;
dark += fast::clamp(inShadow * in.weights.w, float3(0.0), float3(1.0));
}
float4 around_1 = GetFree(pictures, samplers, boundCameras, boundObjects, in.number, _763, gl_FragCoord, depthSlope);
float3 _4692;
if (probed)
{
uint _4699 = min(in.material, _763.lastMaterial);
float3 param_167 = fast::clamp(float3(boundMaterials._all[_4699].diffuse[0], boundMaterials._all[_4699].diffuse[1], boundMaterials._all[_4699].diffuse[2]), float3(0.0), float3(1.0));
_4692 = fast::clamp(plain * ToLinear(param_167), float3(0.0), float3(1.0));
}
else
{
_4692 = plain / fast::max(_all, float3(0.001000000047497451305389404296875));
}
float3 own = _4692;
if (_4719)
{
float3 param_168 = own;
float param_169 = fast::clamp(dot(in.weights, step(float4(0.89999997615814208984375), float4(boundMaterials._all[min(in.material, _763.lastMaterial)].clears))), 0.0, 1.0);
float3 param_170 = in.seen;
float3 param_171 = dfdx(in.seen);
float3 param_172 = dfdy(in.seen);
float3 param_173 = fast::normalize(cross(dfdx(in.seen), dfdy(in.seen)) + float3(0.0, 9.9999999600419720025001879548654e-13, 0.0));
float3 param_174 = fast::normalize(float3(boundCameras._all[boundObjects._all[min(in.number, _763.lastObject)].camera].eye) - in.seen);
float3 _4765 = GetIce(param_168, param_169, param_170, param_171, param_172, param_173, param_174, pictures, samplers, boundCameras, boundObjects, in.number, _763, in.seen);
own = _4765;
}
float puddle = 0.0;
float3 level0 = fast::normalize(in.facing + float3(0.0, 9.9999997473787516355514526367188e-06, 0.0));
float pixel = fast::max(length(dfdx(in.seen.xz)), length(dfdy(in.seen.xz)));
if (_4781)
{
float3 param_175 = level0;
puddle = GetPuddle(param_175, boundCameras, boundObjects, in.number, _763, in.seen);
own *= mix(0.7200000286102294921875, 0.5, puddle);
}
float3 param_176 = probed ? inShadow : dark;
float3 before = ToLinear(param_176);
float3 param_177 = probed ? lit : _all;
float3 more = ToLinear(param_177) - before;
float param_178 = around_1.x;
float3 param_179 = fast::clamp(own, float3(0.0), float3(1.0));
float3 there = (before * GetBounced(param_178, param_179)) + around_1.yzw;
if (probed)
{
float3 param_180 = cross(dfdx(in.seen), dfdy(in.seen));
float3 param_181 = in.facing;
float param_182 = around_1.x;
float3 param_183 = fast::clamp(own, float3(0.0), float3(1.0));
there = (before + (GetEverywhere(param_180, param_181, around_, boundCameras, boundObjects, in.number, _763, in.seen) * GetBounced(param_182, param_183))) + around_1.yzw;
}
float _4857;
if (fast::max(more.x, fast::max(more.y, more.z)) > 0.00200000009499490261077880859375)
{
_4857 = GetShadow(shadowMap, shadowMapSmplr, boundTiles, boundCameras, boundObjects, in.number, _763, in.facing, in.seen);
}
else
{
_4857 = 1.0;
}
float shadow = _4857;
float3 light = own * ((there * change.xyz) + ((more * shadow) * change.w));
if (mirrors)
{
float3 across = cross(dfdx(in.seen), dfdy(in.seen));
float4 smoothParts = in.weights * float4(float4(boundMaterials._all[min(in.material, _763.lastMaterial)].polishes) > float4(0.0));
float smoothPart = dot(smoothParts, float4(1.0));
if (smoothPart > 0.0199999995529651641845703125)
{
float3 param_184 = across;
float3 param_185 = float3(0.0199999995529651641845703125);
float param_186 = 1.0 - (dot(smoothParts, float4(boundMaterials._all[min(in.material, _763.lastMaterial)].polishes)) / smoothPart);
float param_187 = around_1.x;
float3 param_188 = there;
float3 param_189;
float3 _4929 = GetReflected(param_184, param_185, param_186, param_187, param_188, param_189, around_, pictures, samplers, boundCameras, boundObjects, in.number, _763, in.facing, in.seen, gl_FragCoord, cubes, in.open, boundMovements);
float3 part_4 = param_189;
float3 mirrored = _4929;
light += ((mirrored - (light * fast::max(part_4.x, fast::max(part_4.y, part_4.z)))) * fast::min(smoothPart, 1.0));
}
}
if (_4948)
{
float3 param_190 = level0;
float param_191 = puddle;
float param_192 = pixel;
float param_193 = around_1.x;
float3 param_194 = there;
float param_195;
float3 _4965 = GetWetShine(param_190, param_191, param_192, param_193, param_194, param_195, around_, pictures, samplers, boundCameras, boundObjects, in.number, _763, in.seen, gl_FragCoord, cubes, in.open, boundMovements);
float part_5 = param_195;
float3 mirrored_1 = _4965;
light = (light * (1.0 - part_5)) + mirrored_1;
}
out.colour = float4((light * in.haze.w) + in.haze.xyz, 1.0);
return out;
}
)metal",
0 };

// object.vert -DTERRAIN=0 -DONLY_DEPTH=1
static const char *const sObjectDepthText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float3 packed_float4x3[4];

struct Points
{
uint2 slot;
};

struct BoundPoints
{
uint _all[1];
};

struct sObject
{
packed_float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct BoundObjects
{
sObject _all[1];
};

struct sCamera
{
float4x4 toPicture;
packed_float4x3 view;
packed_float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
packed_float3 sky[4];
packed_float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
packed_float2 smallStart;
packed_float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

struct BoundCameras
{
sCamera _all[1];
};

struct sMovement
{
float4x4 toPicture;
float4x4 toBefore;
float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int effect_tmp [[function_constant(13)]];
constant int effect = is_function_constant_defined(effect_tmp) ? effect_tmp : 0;
constant bool probed_tmp [[function_constant(15)]];
constant bool probed = is_function_constant_defined(probed_tmp) ? probed_tmp : false;
constant int halved_tmp [[function_constant(16)]];
constant int halved = is_function_constant_defined(halved_tmp) ? halved_tmp : 0;
constant bool oneHalved_tmp [[function_constant(17)]];
constant bool oneHalved = is_function_constant_defined(oneHalved_tmp) ? oneHalved_tmp : false;

struct sMaterial
{
float4 glow;
float4 ambient;
float4 diffuse;
float4 specular;
float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
uint layers[4];
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
float4 polishes;
float4 clears;
float4 heights;
uint bumpPicture;
};

struct BoundMaterials
{
sMaterial _all[1];
};

struct sLight
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct BoundLights
{
sLight _all[1];
};

struct sTile
{
float4x3 toTile;
float4 away;
float2 corner;
float size;
float edge;
float pixel;
float depth;
};

struct BoundTiles
{
sTile _all[1];
};

struct sMove
{
float4x3 world;
uint2 points;
uint isNew;
};

struct BoundMoves
{
sMove _all[1];
};

struct Places
{
uint2 cameras;
uint2 objects;
uint2 materials;
uint2 lights;
uint2 shadows;
uint2 moves;
uint2 movements;
uint lastObject;
uint lastMaterial;
uint tile;
};

constant bool onScreen_tmp [[function_constant(1)]];
constant bool onScreen = is_function_constant_defined(onScreen_tmp) ? onScreen_tmp : false;
constant bool shines_tmp [[function_constant(2)]];
constant bool shines = is_function_constant_defined(shines_tmp) ? shines_tmp : false;
constant bool byLamp_tmp [[function_constant(4)]];
constant bool byLamp = is_function_constant_defined(byLamp_tmp) ? byLamp_tmp : false;

struct main0_out
{
float4 gl_Position [[position, invariant]];
};

static inline __attribute__((always_inline))
float3 ReadVector(thread const Points& points, thread const uint& at, const device BoundPoints& boundPoints)
{
return as_type<float3>(uint3(boundPoints._all[at], boundPoints._all[at + 1u], boundPoints._all[at + 2u]));
}

vertex main0_out main0(const device BoundPoints& boundPoints [[buffer(5)]], const device BoundObjects& boundObjects [[buffer(2)]], const device BoundCameras& boundCameras [[buffer(1)]], uint gl_VertexIndex [[vertex_id]], uint gl_InstanceIndex [[instance_id]])
{
main0_out out = {};
uint at = (uint(int(gl_VertexIndex)) * boundObjects._all[int(gl_InstanceIndex)].size) + boundObjects._all[int(gl_InstanceIndex)].position;
Points param = Points{ uint2(0u) };
uint param_1 = at;
float3 position = ReadVector(param, param_1, boundPoints);
float3 seen = float4x3(float3(boundObjects._all[int(gl_InstanceIndex)].world[0]), float3(boundObjects._all[int(gl_InstanceIndex)].world[1]), float3(boundObjects._all[int(gl_InstanceIndex)].world[2]), float3(boundObjects._all[int(gl_InstanceIndex)].world[3])) * float4(position, 1.0);
float4 _111 = float4(seen, 1.0);
float4 _112 = boundCameras._all[boundObjects._all[int(gl_InstanceIndex)].camera].toPicture * _111;
out.gl_Position = _112;
float _125 = out.gl_Position.w;
float2 _126 = boundCameras._all[boundObjects._all[int(gl_InstanceIndex)].camera].jitter * _125;
float4 _128 = out.gl_Position;
float2 _130 = _128.xy + _126;
float _132 = _130.x;
out.gl_Position.x = _132;
float _134 = _130.y;
out.gl_Position.y = _134;
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
)metal",
0 };

// object.vert -DTERRAIN=1 -DONLY_DEPTH=1
static const char *const sGroundDepthText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float3 packed_float4x3[4];

struct Points
{
uint2 slot;
};

struct BoundPoints
{
uint _all[1];
};

struct sObject
{
packed_float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct BoundObjects
{
sObject _all[1];
};

struct sCamera
{
float4x4 toPicture;
packed_float4x3 view;
packed_float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
packed_float3 sky[4];
packed_float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
packed_float2 smallStart;
packed_float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

struct BoundCameras
{
sCamera _all[1];
};

struct sMovement
{
float4x4 toPicture;
float4x4 toBefore;
float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int effect_tmp [[function_constant(13)]];
constant int effect = is_function_constant_defined(effect_tmp) ? effect_tmp : 0;
constant bool probed_tmp [[function_constant(15)]];
constant bool probed = is_function_constant_defined(probed_tmp) ? probed_tmp : false;
constant int halved_tmp [[function_constant(16)]];
constant int halved = is_function_constant_defined(halved_tmp) ? halved_tmp : 0;
constant bool oneHalved_tmp [[function_constant(17)]];
constant bool oneHalved = is_function_constant_defined(oneHalved_tmp) ? oneHalved_tmp : false;

struct sMaterial
{
float4 glow;
float4 ambient;
float4 diffuse;
float4 specular;
float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
uint layers[4];
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
float4 polishes;
float4 clears;
float4 heights;
uint bumpPicture;
};

struct BoundMaterials
{
sMaterial _all[1];
};

struct sLight
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct BoundLights
{
sLight _all[1];
};

struct sTile
{
float4x3 toTile;
float4 away;
float2 corner;
float size;
float edge;
float pixel;
float depth;
};

struct BoundTiles
{
sTile _all[1];
};

struct sMove
{
float4x3 world;
uint2 points;
uint isNew;
};

struct BoundMoves
{
sMove _all[1];
};

struct Places
{
uint2 cameras;
uint2 objects;
uint2 materials;
uint2 lights;
uint2 shadows;
uint2 moves;
uint2 movements;
uint lastObject;
uint lastMaterial;
uint tile;
};

constant bool onScreen_tmp [[function_constant(1)]];
constant bool onScreen = is_function_constant_defined(onScreen_tmp) ? onScreen_tmp : false;
constant bool shines_tmp [[function_constant(2)]];
constant bool shines = is_function_constant_defined(shines_tmp) ? shines_tmp : false;
constant bool byLamp_tmp [[function_constant(4)]];
constant bool byLamp = is_function_constant_defined(byLamp_tmp) ? byLamp_tmp : false;

struct main0_out
{
float4 gl_Position [[position, invariant]];
};

static inline __attribute__((always_inline))
float3 ReadVector(thread const Points& points, thread const uint& at, const device BoundPoints& boundPoints)
{
return as_type<float3>(uint3(boundPoints._all[at], boundPoints._all[at + 1u], boundPoints._all[at + 2u]));
}

vertex main0_out main0(const device BoundPoints& boundPoints [[buffer(5)]], const device BoundObjects& boundObjects [[buffer(2)]], const device BoundCameras& boundCameras [[buffer(1)]], uint gl_VertexIndex [[vertex_id]], uint gl_InstanceIndex [[instance_id]])
{
main0_out out = {};
uint at = (uint(int(gl_VertexIndex)) * boundObjects._all[int(gl_InstanceIndex)].size) + boundObjects._all[int(gl_InstanceIndex)].position;
Points param = Points{ uint2(0u) };
uint param_1 = at;
float3 position = ReadVector(param, param_1, boundPoints);
float3 seen = float4x3(float3(boundObjects._all[int(gl_InstanceIndex)].world[0]), float3(boundObjects._all[int(gl_InstanceIndex)].world[1]), float3(boundObjects._all[int(gl_InstanceIndex)].world[2]), float3(boundObjects._all[int(gl_InstanceIndex)].world[3])) * float4(position, 1.0);
float4 _111 = float4(seen, 1.0);
float4 _112 = boundCameras._all[boundObjects._all[int(gl_InstanceIndex)].camera].toPicture * _111;
out.gl_Position = _112;
float _125 = out.gl_Position.w;
float2 _126 = boundCameras._all[boundObjects._all[int(gl_InstanceIndex)].camera].jitter * _125;
float4 _128 = out.gl_Position;
float2 _130 = _128.xy + _126;
float _132 = _130.x;
out.gl_Position.x = _132;
float _134 = _130.y;
out.gl_Position.y = _134;
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
)metal",
0 };

// shadow.vert
static const char *const sShadowVertexText[] = {
R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float3 packed_float4x3[4];

struct sObject
{
packed_float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct BoundObjects
{
sObject _all[1];
};

struct BoundPoints
{
uint _all[1];
};

struct sTile
{
packed_float4x3 toTile;
packed_float4 away;
packed_float2 corner;
float size;
float edge;
float pixel;
float depth;
};

struct BoundTiles
{
sTile _all[1];
};

struct Places
{
uint2 cameras;
uint2 objects;
uint2 materials;
uint2 lights;
uint2 shadows;
uint2 moves;
uint2 movements;
uint lastObject;
uint lastMaterial;
uint tile;
};

struct sMovement
{
float4x4 toPicture;
float4x4 toBefore;
float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int effect_tmp [[function_constant(13)]];
constant int effect = is_function_constant_defined(effect_tmp) ? effect_tmp : 0;
constant bool probed_tmp [[function_constant(15)]];
constant bool probed = is_function_constant_defined(probed_tmp) ? probed_tmp : false;
constant int halved_tmp [[function_constant(16)]];
constant int halved = is_function_constant_defined(halved_tmp) ? halved_tmp : 0;
constant bool oneHalved_tmp [[function_constant(17)]];
constant bool oneHalved = is_function_constant_defined(oneHalved_tmp) ? oneHalved_tmp : false;

struct sCamera
{
float4x4 toPicture;
float4x3 view;
float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
float3 sky[4];
float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
float2 smallStart;
float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

struct BoundCameras
{
sCamera _all[1];
};

struct sMaterial
{
float4 glow;
float4 ambient;
float4 diffuse;
float4 specular;
float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
uint layers[4];
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
float4 polishes;
float4 clears;
float4 heights;
uint bumpPicture;
};

struct BoundMaterials
{
sMaterial _all[1];
};

struct sLight
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct BoundLights
{
sLight _all[1];
};

struct sMove
{
float4x3 world;
uint2 points;
uint isNew;
};

struct BoundMoves
{
sMove _all[1];
};

struct main0_out
{
float2 place [[user(locn0)]];
uint material [[user(locn1)]];
float4 gl_Position [[position]];
};

vertex main0_out main0(const device BoundObjects& boundObjects [[buffer(2)]], const device BoundPoints& boundPoints [[buffer(5)]], const device BoundTiles& boundTiles [[buffer(6)]], constant Places& _130 [[buffer(0)]], uint gl_VertexIndex [[vertex_id]], uint gl_InstanceIndex [[instance_id]])
{
main0_out out = {};
uint first = uint(int(gl_VertexIndex)) * boundObjects._all[int(gl_InstanceIndex)].size;
uint at = first + boundObjects._all[int(gl_InstanceIndex)].position;
float3 position = as_type<float3>(uint3(boundPoints._all[at], boundPoints._all[at + 1u], boundPoints._all[at + 2u]));
float2 _71;
if (boundObjects._all[int(gl_InstanceIndex)].place == 4294967295u)
{
_71 = float2(0.0);
}
else
{
_71 = as_type<float2>(uint2(boundPoints._all[first + boundObjects._all[int(gl_InstanceIndex)].place], boundPoints._all[(first + boundObjects._all[int(gl_InstanceIndex)].place) + 1u]));
}
out.place = _71;
out.material = boundObjects._all[int(gl_InstanceIndex)].material;
float4 seen = float4(float4x3(float3(boundObjects._all[int(gl_InstanceIndex)].world[0]), float3(boundObjects._all[int(gl_InstanceIndex)].world[1]), float3(boundObjects._all[int(gl_InstanceIndex)].world[2]), float3(boundObjects._all[int(gl_InstanceIndex)].world[3])) * float4(position, 1.0), 1.0);
out.gl_Position = float4(float4x3(float3(boundTiles._all[_130.tile].toTile[0]), float3(boundTiles._all[_130.tile].toTile[1]), float3(boundTiles._all[_130.tile].toTile[2]), float3(boundTiles._all[_130.tile].toTile[3])) * seen, dot(float4(boundTiles._all[_130.tile].away), seen));
if (all(float3(boundTiles._all[_130.tile].away[0], boundTiles._all[_130.tile].away[1], boundTiles._all[_130.tile].away[2]) == float3(0.0)))
{
out.gl_Position.z = fast::max(out.gl_Position.z, 0.0);
}
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
)metal",
0 };

// shadow.frag
static const char *const sShadowFragmentText[] = {
R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float3 packed_float4x3[4];

struct sMaterial
{
packed_float4 glow;
packed_float4 ambient;
packed_float4 diffuse;
packed_float4 specular;
packed_float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
uint layers[4];
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
packed_float4 polishes;
packed_float4 clears;
packed_float4 heights;
uint bumpPicture;
};

struct BoundMaterials
{
sMaterial _all[1];
};

struct Places
{
uint2 cameras;
uint2 objects;
uint2 materials;
uint2 lights;
uint2 shadows;
uint2 moves;
uint2 movements;
uint lastObject;
uint lastMaterial;
uint tile;
};

struct sMovement
{
float4x4 toPicture;
float4x4 toBefore;
float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int effect_tmp [[function_constant(13)]];
constant int effect = is_function_constant_defined(effect_tmp) ? effect_tmp : 0;
constant bool probed_tmp [[function_constant(15)]];
constant bool probed = is_function_constant_defined(probed_tmp) ? probed_tmp : false;
constant int halved_tmp [[function_constant(16)]];
constant int halved = is_function_constant_defined(halved_tmp) ? halved_tmp : 0;
constant bool oneHalved_tmp [[function_constant(17)]];
constant bool oneHalved = is_function_constant_defined(oneHalved_tmp) ? oneHalved_tmp : false;

struct sCamera
{
float4x4 toPicture;
float4x3 view;
float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
float3 sky[4];
float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
float2 smallStart;
float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

struct BoundCameras
{
sCamera _all[1];
};

struct sObject
{
float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct BoundObjects
{
sObject _all[1];
};

struct sLight
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct BoundLights
{
sLight _all[1];
};

struct BoundPoints
{
uint _all[1];
};

struct sTile
{
float4x3 toTile;
float4 away;
float2 corner;
float size;
float edge;
float pixel;
float depth;
};

struct BoundTiles
{
sTile _all[1];
};

struct sMove
{
float4x3 world;
uint2 points;
uint isNew;
};

struct BoundMoves
{
sMove _all[1];
};

struct main0_in
{
float2 place [[user(locn0)]];
uint material [[user(locn1)]];
};

fragment void main0(main0_in in [[stage_in]], const device BoundMaterials& boundMaterials [[buffer(3)]], constant Places& _52 [[buffer(0)]], array<texture2d<float>, 24> pictures [[texture(0)]], array<sampler, 11> samplers [[sampler(0)]])
{
if (pictures[0].sample(samplers[9], in.place).w < boundMaterials._all[min(in.material, _52.lastMaterial)].leastAlpha)
{
discard_fragment();
}
}
)metal",
0 };

// moved.vert
static const char *const sMovedVertexText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float3 packed_float4x3[4];
typedef packed_float4 packed_float4x4[4];
typedef packed_float3 packed_float3x3[3];

struct Points
{
uint2 slot;
};

struct BoundPoints
{
uint _all[1];
};

struct BoundOldPoints
{
uint _all[1];
};

struct sObject
{
packed_float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct BoundObjects
{
sObject _all[1];
};

struct sCamera
{
float4x4 toPicture;
packed_float4x3 view;
packed_float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
packed_float3 sky[4];
packed_float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
packed_float2 smallStart;
packed_float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

struct BoundCameras
{
sCamera _all[1];
};

struct sMove
{
packed_float4x3 world;
packed_uint2 points;
uint isNew;
};

struct BoundMoves
{
sMove _all[1];
};

struct sMovement
{
packed_float4x4 toPicture;
packed_float4x4 toBefore;
packed_float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int effect_tmp [[function_constant(13)]];
constant int effect = is_function_constant_defined(effect_tmp) ? effect_tmp : 0;
constant bool probed_tmp [[function_constant(15)]];
constant bool probed = is_function_constant_defined(probed_tmp) ? probed_tmp : false;
constant int halved_tmp [[function_constant(16)]];
constant int halved = is_function_constant_defined(halved_tmp) ? halved_tmp : 0;
constant bool oneHalved_tmp [[function_constant(17)]];
constant bool oneHalved = is_function_constant_defined(oneHalved_tmp) ? oneHalved_tmp : false;

struct sMaterial
{
float4 glow;
float4 ambient;
float4 diffuse;
float4 specular;
float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
uint layers[4];
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
float4 polishes;
float4 clears;
float4 heights;
uint bumpPicture;
};

struct BoundMaterials
{
sMaterial _all[1];
};

struct sLight
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct BoundLights
{
sLight _all[1];
};

struct sTile
{
float4x3 toTile;
float4 away;
float2 corner;
float size;
float edge;
float pixel;
float depth;
};

struct BoundTiles
{
sTile _all[1];
};

struct Places
{
uint2 cameras;
uint2 objects;
uint2 materials;
uint2 lights;
uint2 shadows;
uint2 moves;
uint2 movements;
uint lastObject;
uint lastMaterial;
uint tile;
};

struct main0_out
{
float3 now [[user(locn0)]];
float3 before [[user(locn1)]];
uint isNew [[user(locn2)]];
float4 gl_Position [[position, invariant]];
};

static inline __attribute__((always_inline))
uint Word(thread const Points& points, thread const uint& at, const device BoundPoints& boundPoints, const device BoundOldPoints& boundOldPoints)
{
uint _38;
if (points.slot.x == 0u)
{
_38 = boundPoints._all[at];
}
else
{
_38 = boundOldPoints._all[at];
}
return _38;
}

static inline __attribute__((always_inline))
float3 ReadVector(thread const Points& points, thread const uint& at, const device BoundPoints& boundPoints, const device BoundOldPoints& boundOldPoints)
{
Points param = points;
uint param_1 = at;
Points param_2 = points;
uint param_3 = at + 1u;
Points param_4 = points;
uint param_5 = at + 2u;
return as_type<float3>(uint3(Word(param, param_1, boundPoints, boundOldPoints), Word(param_2, param_3, boundPoints, boundOldPoints), Word(param_4, param_5, boundPoints, boundOldPoints)));
}

static inline __attribute__((always_inline))
Points GetOldPoints()
{
return Points{ uint2(1u) };
}

vertex main0_out main0(const device BoundPoints& boundPoints [[buffer(5)]], const device BoundOldPoints& boundOldPoints [[buffer(10)]], const device BoundObjects& boundObjects [[buffer(2)]], const device BoundCameras& boundCameras [[buffer(1)]], const device BoundMoves& boundMoves [[buffer(7)]], const device BoundMovements& boundMovements [[buffer(8)]], uint gl_VertexIndex [[vertex_id]], uint gl_InstanceIndex [[instance_id]])
{
main0_out out = {};
uint at = (uint(int(gl_VertexIndex)) * boundObjects._all[int(gl_InstanceIndex)].size) + boundObjects._all[int(gl_InstanceIndex)].position;
uint view = boundObjects._all[int(gl_InstanceIndex)].camera;
uint move = boundObjects._all[int(gl_InstanceIndex)].moved;
Points param = Points{ uint2(0u) };
uint param_1 = at;
float3 position = ReadVector(param, param_1, boundPoints, boundOldPoints);
float3 seen = float4x3(float3(boundObjects._all[int(gl_InstanceIndex)].world[0]), float3(boundObjects._all[int(gl_InstanceIndex)].world[1]), float3(boundObjects._all[int(gl_InstanceIndex)].world[2]), float3(boundObjects._all[int(gl_InstanceIndex)].world[3])) * float4(position, 1.0);
float4 _157 = float4(seen, 1.0);
float4 _158 = boundCameras._all[view].toPicture * _157;
out.gl_Position = _158;
out.now = out.gl_Position.xyw;
float _174 = out.gl_Position.w;
float2 _175 = boundCameras._all[view].jitter * _174;
float4 _177 = out.gl_Position;
float2 _179 = _177.xy + _175;
float _181 = _179.x;
out.gl_Position.x = _181;
float _183 = _179.y;
out.gl_Position.y = _183;
Points param_2 = GetOldPoints();
uint param_3 = at;
float3 old = float4x3(float3(boundMoves._all[move].world[0]), float3(boundMoves._all[move].world[1]), float3(boundMoves._all[move].world[2]), float3(boundMoves._all[move].world[3])) * float4(ReadVector(param_2, param_3, boundPoints, boundOldPoints), 1.0);
out.before = (float4x4(float4(boundMovements._all[boundCameras._all[view].movement].toPicture[0]), float4(boundMovements._all[boundCameras._all[view].movement].toPicture[1]), float4(boundMovements._all[boundCameras._all[view].movement].toPicture[2]), float4(boundMovements._all[boundCameras._all[view].movement].toPicture[3])) * float4(old, 1.0)).xyw;
out.isNew = boundMoves._all[move].isNew;
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
)metal",
0 };

// moved.frag
static const char *const sMovedFragmentText[] = {
R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct main0_out
{
float2 way [[color(0)]];
};

struct main0_in
{
float3 now [[user(locn0)]];
float3 before [[user(locn1)]];
uint isNew [[user(locn2)]];
};

fragment main0_out main0(main0_in in [[stage_in]])
{
main0_out out = {};
bool _16 = in.isNew != 0u;
bool _29;
if (!_16)
{
_29 = in.before.z <= 0.0;
}
else
{
_29 = _16;
}
float2 _31;
if (_29)
{
_31 = float2(50.0);
}
else
{
_31 = (in.before.xy / float2(in.before.z)) - (in.now.xy / float2(in.now.z));
}
out.way = _31;
return out;
}
)metal",
0 };

// screen.vert
static const char *const sScreenVertexText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

// Implementation of signed integer mod accurate to SPIR-V specification
template<typename Tx, typename Ty>
inline Tx spvSMod(Tx x, Ty y)
{
Tx remainder = x - y * (x / y);
return select(Tx(remainder + y), remainder, remainder == 0 || (x >= 0) == (y >= 0));
}

struct main0_out
{
float4 gl_Position [[position]];
};

vertex main0_out main0(uint gl_VertexIndex [[vertex_id]])
{
main0_out out = {};
out.gl_Position = float4((float(int(gl_VertexIndex) / 2) * 4.0) - 1.0, (float(spvSMod(int(gl_VertexIndex), 2)) * 4.0) - 1.0, 0.0, 1.0);
out.gl_Position.y = -(out.gl_Position.y);    // Invert Y-axis for Metal
return out;
}
)metal",
0 };

// finish.frag
static const char *const sFinishFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"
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

struct Values
{
uint2 exposures;
uint light;
int camera;
float sharpness;
float glow;
packed_int4 area;
uint bloom;
float peak;
};

struct BoundExposures
{
float values[1];
};

constant spvUnsafeArray<int2, 4> _200 = spvUnsafeArray<int2, 4>({ int2(-1, 0), int2(0, -1), int2(1, 0), int2(0, 1) });

struct main0_out
{
float4 colour [[color(0)]];
};

static inline __attribute__((always_inline))
float3 Sharpen(thread const float3& seen, constant Values& _67, thread float4& gl_FragCoord, thread const array<texture2d<float>, 24>& pictures)
{
int2 pixel = int2(gl_FragCoord.xy);
int2 last = int2(pictures[0].get_width(), pictures[0].get_height()) - int2(1);
float3 sum = float3(0.0);
float3 low = seen;
float3 high = seen;
for (int i = 0; i < 4; i++)
{
float3 other = pictures[0].read(uint2(clamp(pixel + _200[i], int2(0), last)), 0).xyz;
sum += other;
low = fast::min(low, other);
high = fast::max(high, other);
}
return fast::clamp(seen + ((seen - (sum * 0.25)) * _67.sharpness), low, high);
}

static inline __attribute__((always_inline))
float3 Compress(thread const float3& light, constant Values& _67)
{
float room = _67.peak - 0.800000011920928955078125;
float most = fast::max(light.x, fast::max(light.y, light.z));
if (most <= 0.800000011920928955078125)
{
return light;
}
float _96;
if (_67.peak > 1.0)
{
_96 = 0.4000000059604644775390625 * log(1.0 + ((most - 0.800000011920928955078125) / 0.4000000059604644775390625));
}
else
{
_96 = most - 0.800000011920928955078125;
}
float above = _96;
float now = _67.peak - ((room * room) / (above + room));
return mix(float3(now), light * (now / most), float3(1.0 / ((0.1500000059604644775390625 * (most - now)) + 1.0)));
}

static inline __attribute__((always_inline))
float3 ToSeenBeyond(thread const float3& light)
{
return select((powr(light, float3(0.4166666567325592041015625)) * 1.05499994754791259765625) - float3(0.054999999701976776123046875), light * 12.9200000762939453125, light <= float3(0.003130800090730190277099609375));
}

static inline __attribute__((always_inline))
float3 ToSeen(thread const float3& light)
{
float3 param = fast::clamp(light, float3(0.0), float3(1.0));
return ToSeenBeyond(param);
}

static inline __attribute__((always_inline))
float Noise(thread const float2& pixel)
{
return fract(52.98291778564453125 * fract(dot(pixel, float2(0.067110560834407806396484375, 0.005837149918079376220703125))));
}

fragment main0_out main0(constant Values& _67 [[buffer(0)]], const device BoundExposures& boundExposures [[buffer(9)]], array<texture2d<float>, 24> pictures [[texture(0)]], array<sampler, 9> samplers [[sampler(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
float3 seen = fast::max(pictures[0].read(uint2(int2(gl_FragCoord.xy)), 0).xyz, float3(0.0));
if (_67.sharpness > 0.0)
{
float3 param = seen;
seen = fast::max(Sharpen(param, _67, gl_FragCoord, pictures), float3(0.0));
}
if (_67.camera >= 0)
{
seen *= boundExposures.values[_67.camera];
if (_67.glow > 0.0)
{
float2 at = fast::clamp(gl_FragCoord.xy * 0.5, float2(int2(_67.area[0], _67.area[1])) + float2(0.5), float2(int2(_67.area[0], _67.area[1]) + int2(_67.area[2], _67.area[3])) - float2(0.5));
seen += (pictures[1].sample(samplers[0], (at / float2(int2(pictures[1].get_width(), pictures[1].get_height()))), level(0.0)).xyz * _67.glow);
}
float3 param_1 = seen;
seen = Compress(param_1, _67);
}
if (_67.peak > 1.0)
{
float _343;
if (_67.camera >= 0)
{
_343 = _67.peak;
}
else
{
_343 = 1.0;
}
float3 param_2 = fast::min(seen, float3(_343));
out.colour = float4(ToSeenBeyond(param_2), 1.0);
return out;
}
float3 param_3 = seen;
float2 param_4 = floor(gl_FragCoord.xy);
out.colour = float4(ToSeen(param_3) + float3((Noise(param_4) - 0.5) * 0.00384313729591667652130126953125), 1.0);
return out;
}
)metal",
0 };

// output.frag
static const char *const sOutputFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Values
{
uint picture;
int kind;
float white;
float peak;
};

struct main0_out
{
float4 colour [[color(0)]];
};

static inline __attribute__((always_inline))
float3 ToLinear(thread const float3& seen)
{
return select(powr((seen + float3(0.054999999701976776123046875)) / float3(1.05499994754791259765625), float3(2.400000095367431640625)), seen / float3(12.9200000762939453125), seen <= float3(0.040449999272823333740234375));
}

static inline __attribute__((always_inline))
float3 ToCurve(thread const float3& light)
{
float3 part = powr(light / float3(10000.0), float3(0.1593017578125));
return powr((float3(0.8359375) + (part * 18.8515625)) / (float3(1.0) + (part * 18.6875)), float3(78.84375));
}

static inline __attribute__((always_inline))
float Noise(thread const float2& pixel)
{
return fract(52.98291778564453125 * fract(dot(pixel, float2(0.067110560834407806396484375, 0.005837149918079376220703125))));
}

fragment main0_out main0(constant Values& _92 [[buffer(0)]], array<texture2d<float>, 24> pictures [[texture(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
float3 seen = fast::max(pictures[_92.picture].read(uint2(int2(gl_FragCoord.xy)), 0).xyz, float3(0.0));
if (_92.kind == 0)
{
out.colour = float4(fast::min(seen, float3(1.0)), 1.0);
return out;
}
float3 param = seen;
float3 light = fast::min(ToLinear(param), float3(_92.peak)) * _92.white;
float3 param_1 = float3x3(float3(0.6274039745330810546875, 0.06909699738025665283203125, 0.01639099977910518646240234375), float3(0.3292829990386962890625, 0.919539988040924072265625, 0.088013000786304473876953125), float3(0.0433130003511905670166015625, 0.011362000368535518646240234375, 0.895595014095306396484375)) * light;
float2 param_2 = floor(gl_FragCoord.xy);
out.colour = float4(fast::clamp(ToCurve(param_1) + float3((Noise(param_2) - 0.5) * 0.000957966782152652740478515625), float3(0.0), float3(1.0)), 1.0);
return out;
}
)metal",
0 };

// exposure.comp
static const char *const sExposureComputeText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"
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

struct Values
{
uint2 exposures;
uint light;
uint camera;
int4 area;
float _step;
float fixedAt;
};

struct BoundExposures
{
float values[1];
};

kernel void main0(constant Values& _39 [[buffer(0)]], device BoundExposures& boundExposures [[buffer(9)]], array<texture2d<float>, 24> pictures [[texture(0)]], uint3 gl_GlobalInvocationID [[thread_position_in_grid]], uint gl_LocalInvocationIndex [[thread_index_in_threadgroup]])
{
threadgroup spvUnsafeArray<float, 64> brightness;
float sum = 0.0;
for (int y = 0; y < 6; y++)
{
for (int x = 0; x < 6; x++)
{
int2 place = _39.area.xy + ((((int2(2) * ((int2(gl_GlobalInvocationID.xy) * int2(6)) + int2(x, y))) + int2(1)) * _39.area.zw) / int2(96));
float3 seen = fast::min(pictures[0].read(uint2(place), 0).xyz, float3(1000.0));
sum += log2(fast::max(dot(seen, float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875)), 0.001000000047497451305389404296875));
}
}
brightness[gl_LocalInvocationIndex] = sum;
threadgroup_barrier(mem_flags::mem_threadgroup);
if (gl_LocalInvocationIndex != 0u)
{
return;
}
sum = 0.0;
float most = brightness[0];
for (int i = 0; i < 64; i++)
{
sum += brightness[i];
most = fast::max(most, brightness[i]);
}
float middle = exp2(sum / 2304.0);
float _157;
if (_39.fixedAt > 0.0)
{
_157 = _39.fixedAt;
}
else
{
_157 = fast::clamp(powr(0.180000007152557373046875 / middle, 0.20000000298023223876953125), fast::clamp(exp2((-most) / 36.0), 0.60000002384185791015625, 1.0), 1.25);
}
float wanted = _157;
float before = boundExposures.values[_39.camera];
float _194;
if (before > 0.0)
{
_194 = before * powr(wanted / before, _39._step);
}
else
{
_194 = wanted;
}
boundExposures.values[_39.camera] = _194;
}
)metal",
0 };

// occlusion.frag
static const char *const sOcclusionFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wmissing-braces"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float4 packed_float4x4[4];
typedef packed_float3 packed_float3x3[3];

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

struct Values
{
packed_float3 middle;
packed_float3 right;
packed_float3 down;
packed_float2 nearness;
packed_int4 area;
packed_float2 start;
packed_float2 _step;
uint depths;
uint raw;
packed_uint2 movements;
int camera;
uint before;
};

struct sMovement
{
packed_float4x4 toPicture;
packed_float4x4 toBefore;
packed_float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int PLANES_tmp [[function_constant(0)]];
constant int PLANES = is_function_constant_defined(PLANES_tmp) ? PLANES_tmp : 2;
constant int STEPS_tmp [[function_constant(1)]];
constant int STEPS = is_function_constant_defined(STEPS_tmp) ? STEPS_tmp : 4;
constant int _555 = (STEPS * 2);
constant bool BOUNCES_tmp [[function_constant(2)]];
constant bool BOUNCES = is_function_constant_defined(BOUNCES_tmp) ? BOUNCES_tmp : false;

struct main0_out
{
float4 result [[color(0)]];
};

static inline __attribute__((always_inline))
float GetDepth(thread const int2& pixel, thread const array<texture2d<float>, 24>& pictures, constant Values& _53)
{
return pictures[0].read(uint2(clamp(pixel, int2(_53.area[0], _53.area[1]), (int2(_53.area[0], _53.area[1]) + int2(_53.area[2], _53.area[3])) - int2(1))), 0).x;
}

static inline __attribute__((always_inline))
float GetNearness(thread const float& depth, constant Values& _53)
{
return (_53.nearness[0u] * depth) + _53.nearness[1u];
}

static inline __attribute__((always_inline))
float3 GetPlace(thread const int2& pixel, thread const float& depth, constant Values& _53)
{
float2 at = float2(_53.start) + (float2(_53._step) * float2(pixel));
float param = depth;
return ((float3(_53.middle) + (float3(_53.right) * at.x)) + (float3(_53.down) * at.y)) / float3(GetNearness(param, _53));
}

static inline __attribute__((always_inline))
float Place(thread const float3& way, thread const float3& normal, thread const float3& along, thread const float& end)
{
float side = dot(way, along);
float up = dot(way, normal);
float _136;
if (up > 0.0)
{
_136 = side * rsqrt((side * side) + (up * up));
}
else
{
_136 = end;
}
return _136;
}

static inline __attribute__((always_inline))
float3 GetLight(thread const int2& pixel, thread const float& depth, thread const array<texture2d<float>, 24>& pictures, constant Values& _53, const device BoundMovements& boundMovements)
{
float4 old = float4x4(float4(boundMovements._all[_53.camera].toBefore[0]), float4(boundMovements._all[_53.camera].toBefore[1]), float4(boundMovements._all[_53.camera].toBefore[2]), float4(boundMovements._all[_53.camera].toBefore[3])) * float4(float2(_53.start) + (float2(_53._step) * float2(pixel)), depth - 1.0, 1.0);
if (old.w <= 0.0)
{
return float3(0.0);
}
int2 at = int2(((((old.xy / float2(old.w)) - float2(_53.start)) / float2(_53._step)) * 2.0) + float2(1.0));
float3 seen = pictures[2].read(uint2(clamp(at, int2(_53.area[0], _53.area[1]) * int2(2), min(((int2(_53.area[0], _53.area[1]) + int2(_53.area[2], _53.area[3])) * int2(2)), int2(pictures[2].get_width(), pictures[2].get_height())) - int2(1))), 0).xyz;
float3 _242;
if (any(isnan(seen)))
{
_242 = float3(0.0);
}
else
{
_242 = fast::min(seen, float3(2.0));
}
return _242;
}

fragment main0_out main0(constant Values& _53 [[buffer(0)]], const device BoundMovements& boundMovements [[buffer(8)]], array<texture2d<float>, 24> pictures [[texture(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
int2 pixel = int2(gl_FragCoord.xy);
int2 param = pixel;
float depth = GetDepth(param, pictures, _53);
out.result = float4(1.0, 0.0, 0.0, 0.0);
if (depth >= 1.0)
{
return out;
}
int2 param_1 = pixel;
float param_2 = depth;
float3 here = GetPlace(param_1, param_2, _53);
float3 toEye = -fast::normalize(here);
float param_3 = depth;
float reach = fast::min((6.0 / (length(float3(_53.right)) * _53._step[0u])) * GetNearness(param_3, _53), 40.0);
if (reach < 1.0)
{
return out;
}
int2 param_4 = pixel - int2(1, 0);
int2 param_5 = pixel + int2(1, 0);
int2 param_6 = pixel - int2(0, 1);
int2 param_7 = pixel + int2(0, 1);
spvUnsafeArray<float, 4> _322 = spvUnsafeArray<float, 4>({ GetDepth(param_4, pictures, _53), GetDepth(param_5, pictures, _53), GetDepth(param_6, pictures, _53), GetDepth(param_7, pictures, _53) });
spvUnsafeArray<float, 4> depths = _322;
float3 _335;
if (abs(depths[0] - depth) < abs(depths[1] - depth))
{
int2 param_8 = pixel - int2(1, 0);
float param_9 = depths[0];
_335 = here - GetPlace(param_8, param_9, _53);
}
else
{
int2 param_10 = pixel + int2(1, 0);
float param_11 = depths[1];
_335 = GetPlace(param_10, param_11, _53) - here;
}
float3 across = _335;
float3 _370;
if (abs(depths[2] - depth) < abs(depths[3] - depth))
{
int2 param_12 = pixel - int2(0, 1);
float param_13 = depths[2];
_370 = here - GetPlace(param_12, param_13, _53);
}
else
{
int2 param_14 = pixel + int2(0, 1);
float param_15 = depths[3];
_370 = GetPlace(param_14, param_15, _53) - here;
}
float3 below = _370;
float3 normal = fast::normalize(cross(across, below));
normal *= ((dot(normal, toEye) < 0.0) ? (-1.0) : 1.0);
uint x = uint(pixel.x) & 3u;
uint y = uint(pixel.y) & 3u;
uint turn = (((((x ^ y) & 1u) * 8u) + ((x & 1u) * 4u)) + ((((x ^ y) >> uint(1)) & 1u) * 2u)) + (x >> uint(1));
float start = (float(((x * 3u) + (y * 2u)) & 3u) + 0.5) * 0.25;
float seen = 0.0;
float _all = 0.0;
float3 light = float3(0.0);
uint _688;
for (int plane = 0; plane < PLANES; plane++)
{
float angle = ((float(plane) + ((float(turn) + 0.5) / 16.0)) * 3.1415927410125732421875) / float(PLANES);
float2 way = float2(cos(angle), sin(angle));
float3 aside = ((float3(_53.right) * _53._step[0u]) * way.x) + ((float3(_53.down) * _53._step[1u]) * way.y);
aside = fast::normalize(aside - (toEye * dot(aside, toEye)));
float2 flat_ = float2(dot(normal, aside), dot(normal, toEye));
float size = fast::max(length(flat_), 9.9999997473787516355514526367188e-05);
flat_ /= float2(size);
float3 up = (aside * flat_.x) + (toEye * flat_.y);
float3 along = (aside * flat_.y) - (toEye * flat_.x);
uint hidden = 0u;
for (int i = 0; i < _555; i++)
{
float end = ((i & 1) == 0) ? 1.0 : (-1.0);
float part = (float(i >> 1) + start) / float(STEPS);
int2 there = pixel + int2(round((way * end) * (1.0 + ((reach * part) * part))));
bool _591 = any(there < int2(_53.area[0], _53.area[1]));
bool _605;
if (!_591)
{
_605 = any(there >= (int2(_53.area[0], _53.area[1]) + int2(_53.area[2], _53.area[3])));
}
else
{
_605 = _591;
}
if (_605)
{
continue;
}
int2 param_16 = there;
float other = GetDepth(param_16, pictures, _53);
if (other >= 1.0)
{
continue;
}
int2 param_17 = there;
float param_18 = other;
float3 toOther = GetPlace(param_17, param_18, _53) - here;
if (dot(toOther, toOther) > 36.0)
{
continue;
}
float3 param_19 = toOther;
float3 param_20 = up;
float3 param_21 = along;
float param_22 = end;
float a = Place(param_19, param_20, param_21, param_22);
float3 param_23 = toOther - (toEye * 1.0);
float3 param_24 = up;
float3 param_25 = along;
float param_26 = end;
float b = Place(param_23, param_24, param_25, param_26);
uint first = uint(round(((fast::min(a, b) * 0.5) + 0.5) * 32.0));
uint last = uint(round(((fast::max(a, b) * 0.5) + 0.5) * 32.0));
if (last <= first)
{
continue;
}
if ((last - first) >= 32u)
{
_688 = 4294967295u;
}
else
{
_688 = (1u << (last - first)) - 1u;
}
uint more = (_688 << first) & (~hidden);
bool _710;
if (BOUNCES)
{
_710 = _53.camera >= 0;
}
else
{
_710 = BOUNCES;
}
if (_710 && (more != 0u))
{
int2 param_27 = there;
float param_28 = other;
light += (GetLight(param_27, param_28, pictures, _53, boundMovements) * ((size * float(int(popcount(more)))) / 32.0));
}
hidden |= more;
}
seen += (size * (1.0 - (float(int(popcount(hidden))) / 32.0)));
_all += size;
}
out.result = float4(seen, light) / float4(_all);
return out;
}
)metal",
0 };

// smooth.frag
static const char *const sSmoothFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Values
{
packed_float3 middle;
packed_float3 right;
packed_float3 down;
packed_float2 nearness;
packed_int4 area;
packed_float2 start;
packed_float2 _step;
uint depths;
uint raw;
packed_uint2 movements;
int camera;
uint before;
};

struct main0_out
{
float4 result [[color(0)]];
};

static inline __attribute__((always_inline))
float GetDepth(thread const int2& pixel, thread const array<texture2d<float>, 24>& pictures, constant Values& _36)
{
return pictures[0].read(uint2(clamp(pixel, int2(_36.area[0], _36.area[1]), (int2(_36.area[0], _36.area[1]) + int2(_36.area[2], _36.area[3])) - int2(1))), 0).x;
}

static inline __attribute__((always_inline))
float GetNearness(thread const float& depth, constant Values& _36)
{
return (_36.nearness[0u] * depth) + _36.nearness[1u];
}

fragment main0_out main0(constant Values& _36 [[buffer(0)]], array<texture2d<float>, 24> pictures [[texture(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
int2 pixel = int2(gl_FragCoord.xy);
int2 param = pixel;
float depth = GetDepth(param, pictures, _36);
float param_1 = depth;
float here = GetNearness(param_1, _36);
out.result = float4(1.0, 0.0, 0.0, 0.0);
if (depth >= 1.0)
{
return out;
}
int2 param_2 = pixel - int2(1, 0);
float param_3 = GetDepth(param_2, pictures, _36);
float left = GetNearness(param_3, _36) - here;
int2 param_4 = pixel + int2(1, 0);
float param_5 = GetDepth(param_4, pictures, _36);
float right_ = GetNearness(param_5, _36) - here;
int2 param_6 = pixel - int2(0, 1);
float param_7 = GetDepth(param_6, pictures, _36);
float above = GetNearness(param_7, _36) - here;
int2 param_8 = pixel + int2(0, 1);
float param_9 = GetDepth(param_8, pictures, _36);
float below = GetNearness(param_9, _36) - here;
float _141;
if (abs(left) < abs(right_))
{
_141 = -left;
}
else
{
_141 = right_;
}
float _154;
if (abs(above) < abs(below))
{
_154 = -above;
}
else
{
_154 = below;
}
float2 slope = float2(_141, _154);
float4 sum = float4(0.0);
float _all = 0.0;
for (int y = -2; y < 2; y++)
{
for (int x = -2; x < 2; x++)
{
int2 there = clamp(pixel + int2(x, y), int2(_36.area[0], _36.area[1]), (int2(_36.area[0], _36.area[1]) + int2(_36.area[2], _36.area[3])) - int2(1));
int2 param_10 = there;
float param_11 = GetDepth(param_10, pictures, _36);
float differs = abs((GetNearness(param_11, _36) - here) - dot(slope, float2(float(x), float(y))));
float weight = fast::max(1.0 - (differs / (abs(here) * 0.0199999995529651641845703125)), 0.0) + 9.9999997473787516355514526367188e-05;
sum += (pictures[1].read(uint2(there), 0) * weight);
_all += weight;
}
}
out.result = sum / float4(_all);
return out;
}
)metal",
0 };

// steady.frag
static const char *const sSteadyFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float4 packed_float4x4[4];
typedef packed_float3 packed_float3x3[3];

// Implementation of signed integer mod accurate to SPIR-V specification
template<typename Tx, typename Ty>
inline Tx spvSMod(Tx x, Ty y)
{
Tx remainder = x - y * (x / y);
return select(Tx(remainder + y), remainder, remainder == 0 || (x >= 0) == (y >= 0));
}

struct Values
{
uint2 movements;
packed_int4 area;
int camera;
uint light;
uint depth;
uint moved;
uint before;
};

struct sMovement
{
packed_float4x4 toPicture;
packed_float4x4 toBefore;
packed_float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

struct main0_out
{
float4 colour [[color(0)]];
};

static inline __attribute__((always_inline))
float3 Sane(thread const float3& light)
{
float3 _147;
if (any(isnan(light)))
{
_147 = float3(0.0);
}
else
{
_147 = fast::clamp(light, float3(0.0), float3(1000.0));
}
return _147;
}

static inline __attribute__((always_inline))
int2 Inside(thread const int2& pixel, constant Values& _124)
{
return clamp(pixel, int2(_124.area[0], _124.area[1]), (int2(_124.area[0], _124.area[1]) + int2(_124.area[2], _124.area[3])) - int2(1));
}

static inline __attribute__((always_inline))
float3 Tame(thread const float3& light)
{
return light / float3(1.0 + fast::max(light.x, fast::max(light.y, light.z)));
}

static inline __attribute__((always_inline))
float3 ToBox(thread const float3& c)
{
return float3(dot(c, float3(0.25, 0.5, 0.25)), dot(c, float3(0.5, 0.0, -0.5)), dot(c, float3(-0.25, 0.5, -0.25)));
}

static inline __attribute__((always_inline))
float3 GetLight(thread const int2& pixel, constant Values& _124, thread const array<texture2d<float>, 24>& pictures)
{
int2 param = pixel;
float3 param_1 = pictures[0].read(uint2(Inside(param, _124)), 0).xyz;
float3 param_2 = Sane(param_1);
float3 param_3 = Tame(param_2);
return ToBox(param_3);
}

static inline __attribute__((always_inline))
float3 FromBox(thread const float3& c)
{
return float3((c.x + c.y) - c.z, c.x + c.z, (c.x - c.y) - c.z);
}

static inline __attribute__((always_inline))
float3 Free(thread const float3& tame)
{
return tame / float3(fast::max(1.0 - fast::max(tame.x, fast::max(tame.y, tame.z)), 9.9999997473787516355514526367188e-05));
}

static inline __attribute__((always_inline))
float3 GetBefore(thread const float2& at, constant Values& _124, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 9>& samplers)
{
float2 size = float2(int2(pictures[3].get_width(), pictures[3].get_height()));
float2 middle = floor(at - float2(0.5)) + float2(0.5);
float2 f = at - middle;
float2 w0 = f * (float2(-0.5) + (f * (float2(1.0) - (f * 0.5))));
float2 w1 = float2(1.0) + ((f * f) * (float2(-2.5) + (f * 1.5)));
float2 w2 = f * (float2(0.5) + (f * (float2(2.0) - (f * 1.5))));
float2 w3 = (f * f) * (float2(-0.5) + (f * 0.5));
float2 w12 = w1 + w2;
float2 low = float2(int2(_124.area[0], _124.area[1])) + float2(0.5);
float2 high = float2(int2(_124.area[0], _124.area[1]) + int2(_124.area[2], _124.area[3])) - float2(0.5);
float2 p0 = fast::clamp(middle - float2(1.0), low, high) / size;
float2 p12 = fast::clamp(middle + (w2 / w12), low, high) / size;
float2 p3 = fast::clamp(middle + float2(2.0), low, high) / size;
float a = w12.x * w0.y;
float b = w0.x * w12.y;
float c = w12.x * w12.y;
float d = w3.x * w12.y;
float e = w12.x * w3.y;
float3 param = (((((pictures[3].sample(samplers[0], float2(p12.x, p0.y), level(0.0)).xyz * a) + (pictures[3].sample(samplers[0], float2(p0.x, p12.y), level(0.0)).xyz * b)) + (pictures[3].sample(samplers[0], float2(p12.x, p12.y), level(0.0)).xyz * c)) + (pictures[3].sample(samplers[0], float2(p3.x, p12.y), level(0.0)).xyz * d)) + (pictures[3].sample(samplers[0], float2(p12.x, p3.y), level(0.0)).xyz * e)) / float3((((a + b) + c) + d) + e);
return Sane(param);
}

fragment main0_out main0(constant Values& _124 [[buffer(0)]], const device BoundMovements& boundMovements [[buffer(8)]], array<texture2d<float>, 24> pictures [[texture(0)]], array<sampler, 9> samplers [[sampler(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
int2 pixel = int2(gl_FragCoord.xy);
if (_124.camera < 0)
{
float3 param = pictures[0].read(uint2(pixel), 0).xyz;
out.colour = float4(Sane(param), 0.0);
return out;
}
int2 nearest = pixel;
float least = pictures[1].read(uint2(pixel), 0).x;
float near = 1.0 - least;
float nearBefore = 1000.0;
for (int i = 0; i < 4; i++)
{
int2 param_1 = pixel + int2(((i & 1) * 2) - 1, ((i >> 1) * 2) - 1);
int2 there = Inside(param_1, _124);
float other = pictures[1].read(uint2(there), 0).x;
if (other < least)
{
least = other;
nearest = there;
}
}
if ((1.0 - least) < (near * 1.10000002384185791015625))
{
least = 1.0 - near;
nearest = pixel;
}
float2 way = pictures[2].read(uint2(nearest), 0).xy;
if (way.x == 100.0)
{
float2 at = (((gl_FragCoord.xy - float2(int2(_124.area[0], _124.area[1]))) / float2(int2(_124.area[2], _124.area[3]))) * 2.0) - float2(1.0);
float4 there_1 = float4x4(float4(boundMovements._all[_124.camera].toBefore[0]), float4(boundMovements._all[_124.camera].toBefore[1]), float4(boundMovements._all[_124.camera].toBefore[2]), float4(boundMovements._all[_124.camera].toBefore[3])) * float4(at, least - 1.0, 1.0);
float3 _563;
if (least >= 1.0)
{
_563 = float3x3(float3(boundMovements._all[_124.camera].sky[0]), float3(boundMovements._all[_124.camera].sky[1]), float3(boundMovements._all[_124.camera].sky[2])) * float3(at, 1.0);
}
else
{
_563 = there_1.xyw;
}
float3 old = _563;
float _582;
if (least >= 1.0)
{
_582 = 0.0;
}
else
{
_582 = 1.0 - (there_1.z / there_1.w);
}
nearBefore = _582;
float2 _597;
if (old.z > 0.0)
{
_597 = (old.xy / float2(old.z)) - at;
}
else
{
_597 = float2(50.0);
}
way = _597;
}
float2 from = gl_FragCoord.xy + ((way * 0.5) * float2(int2(_124.area[2], _124.area[3])));
int2 param_2 = pixel;
float3 now = GetLight(param_2, _124, pictures);
int2 param_3 = int2(floor(from));
bool covered = pictures[3].read(uint2(Inside(param_3, _124)), 0).w > ((nearBefore * 1.10000002384185791015625) + 9.9999997473787516355514526367188e-06);
bool _670;
if (!covered)
{
bool _654 = all(from >= float2(int2(_124.area[0], _124.area[1])));
bool _668;
if (_654)
{
_668 = all(from <= float2(int2(_124.area[0], _124.area[1]) + int2(_124.area[2], _124.area[3])));
}
else
{
_668 = _654;
}
_670 = !_668;
}
else
{
_670 = covered;
}
if (_670)
{
float3 param_4 = now;
float3 param_5 = FromBox(param_4);
out.colour = float4(Free(param_5), near);
return out;
}
float3 sum = now;
float3 squares = now * now;
float3 low = now;
float3 high = now;
for (int i_1 = 0; i_1 < 9; i_1++)
{
if (i_1 == 4)
{
continue;
}
int2 param_6 = pixel + int2(spvSMod(i_1, 3) - 1, (i_1 / 3) - 1);
float3 other_1 = GetLight(param_6, _124, pictures);
sum += other_1;
squares += (other_1 * other_1);
low = fast::min(low, other_1);
high = fast::max(high, other_1);
}
float3 middle = sum / float3(9.0);
float3 spread = sqrt(fast::max((squares / float3(9.0)) - (middle * middle), float3(0.0))) * 1.25;
low = fast::max(low, middle - spread);
high = fast::min(high, middle + spread);
float3 centre = (low + high) * 0.5;
float3 reach = ((high - low) * 0.5) + float3(9.9999997473787516355514526367188e-05);
float2 param_7 = from;
float3 param_8 = GetBefore(param_7, _124, pictures, samplers);
float3 param_9 = Tame(param_8);
float3 off = ToBox(param_9) - centre;
float3 far = abs(off / reach);
float3 old_1 = centre + (off / float3(fast::max(1.0, fast::max(far.x, fast::max(far.y, far.z)))));
float3 param_10 = mix(old_1, now, float3(mix(0.100000001490116119384765625, 0.60000002384185791015625, fast::min(length(from - gl_FragCoord.xy) / 16.0, 1.0))));
float3 param_11 = fast::max(FromBox(param_10), float3(0.0));
out.colour = float4(Free(param_11), near);
return out;
}
)metal",
0 };

// enlarge.frag
static const char *const sEnlargeFragmentText[] = {
R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Values
{
int4 from;
int4 to;
uint light;
};

constant bool isFast_tmp [[function_constant(0)]];
constant bool isFast = is_function_constant_defined(isFast_tmp) ? isFast_tmp : false;

struct main0_out
{
float4 colour [[color(0)]];
};

fragment main0_out main0(constant Values& _11 [[buffer(0)]], array<texture2d<float>, 24> pictures [[texture(0)]], array<sampler, 9> samplers [[sampler(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
if (all(_11.from == _11.to))
{
out.colour = pictures[_11.light].read(uint2(int2(gl_FragCoord.xy)), 0);
return out;
}
float2 at = (((gl_FragCoord.xy - float2(_11.to.xy)) * float2(_11.from.zw)) / float2(_11.to.zw)) + float2(_11.from.xy);
float2 size = float2(int2(pictures[_11.light].get_width(), pictures[_11.light].get_height()));
if (isFast)
{
out.colour = float4(pictures[_11.light].sample(samplers[0], (fast::clamp(at, float2(_11.from.xy) + float2(0.5), float2(_11.from.xy + _11.from.zw) - float2(0.5)) / size), level(0.0)).xyz, 1.0);
return out;
}
float2 middle = floor(at - float2(0.5)) + float2(0.5);
float2 f = at - middle;
float2 w0 = f * (float2(-0.5) + (f * (float2(1.0) - (f * 0.5))));
float2 w1 = float2(1.0) + ((f * f) * (float2(-2.5) + (f * 1.5)));
float2 w2 = f * (float2(0.5) + (f * (float2(2.0) - (f * 1.5))));
float2 w3 = (f * f) * (float2(-0.5) + (f * 0.5));
float2 w12 = w1 + w2;
float2 low = float2(_11.from.xy) + float2(0.5);
float2 high = float2(_11.from.xy + _11.from.zw) - float2(0.5);
float2 p0 = fast::clamp(middle - float2(1.0), low, high) / size;
float2 p12 = fast::clamp(middle + (w2 / w12), low, high) / size;
float2 p3 = fast::clamp(middle + float2(2.0), low, high) / size;
float a = w12.x * w0.y;
float b = w0.x * w12.y;
float c = w12.x * w12.y;
float d = w3.x * w12.y;
float e = w12.x * w3.y;
float3 sum = (((((pictures[_11.light].sample(samplers[0], float2(p12.x, p0.y), level(0.0)).xyz * a) + (pictures[_11.light].sample(samplers[0], float2(p0.x, p12.y), level(0.0)).xyz * b)) + (pictures[_11.light].sample(samplers[0], float2(p12.x, p12.y), level(0.0)).xyz * c)) + (pictures[_11.light].sample(samplers[0], float2(p3.x, p12.y), level(0.0)).xyz * d)) + (pictures[_11.light].sample(samplers[0], float2(p12.x, p3.y), level(0.0)).xyz * e)) / float3((((a + b) + c) + d) + e);
float3 least = float3(1000000015047466219876688855040.0);
float3 most = float3(0.0);
for (int i = 0; i < 4; i++)
{
float3 near = pictures[_11.light].read(uint2(int2(fast::clamp(middle + float2(float(i & 1), float(i >> 1)), low, high))), 0).xyz;
least = fast::min(least, near);
most = fast::max(most, near);
}
out.colour = float4(fast::clamp(sum, least, most), 1.0);
return out;
}
)metal",
0 };

// beams.frag
static const char *const sBeamsFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float3 packed_float4x3[4];

struct Values
{
packed_float3 middle;
packed_float3 right;
packed_float3 down;
packed_float2 nearness;
packed_int4 area;
packed_float2 start;
packed_float2 _step;
uint depths;
uint2 shadows;
packed_float3 eye;
packed_float3 toSun;
uint map;
uint first;
float thick;
uint turn;
};

struct sTile
{
packed_float4x3 toTile;
packed_float4 away;
packed_float2 corner;
float size;
float edge;
float pixel;
float depth;
};

struct BoundTiles
{
sTile _all[1];
};

struct sMovement
{
float4x4 toPicture;
float4x4 toBefore;
float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int effect_tmp [[function_constant(13)]];
constant int effect = is_function_constant_defined(effect_tmp) ? effect_tmp : 0;
constant bool probed_tmp [[function_constant(15)]];
constant bool probed = is_function_constant_defined(probed_tmp) ? probed_tmp : false;
constant int halved_tmp [[function_constant(16)]];
constant int halved = is_function_constant_defined(halved_tmp) ? halved_tmp : 0;
constant bool oneHalved_tmp [[function_constant(17)]];
constant bool oneHalved = is_function_constant_defined(oneHalved_tmp) ? oneHalved_tmp : false;

struct sCamera
{
float4x4 toPicture;
float4x3 view;
float3 eye;
uint firstTile;
uint numTiles;
uint shadowMap;
float lamp;
uint lampTile;
float3 sky[4];
float3 horizon;
float haze;
uint occlusion;
uint solid;
float2 nearness;
float2 jitter;
uint movement;
float2 smallStart;
float2 smallStep;
uint last;
uint skyCube;
float time;
uint2 rayScene;
uint2 things;
uint ice;
float puddles;
uint2 probes;
uint2 probeLights;
};

struct BoundCameras
{
sCamera _all[1];
};

struct sObject
{
float4x3 world;
uint2 points;
uint size;
uint position;
uint normal;
uint colour;
uint place;
uint material;
uint camera;
uint firstLight;
int numLights;
uint moved;
};

struct BoundObjects
{
sObject _all[1];
};

struct sMaterial
{
float4 glow;
float4 ambient;
float4 diffuse;
float4 specular;
float4x3 secondTransform;
float alpha;
float leastAlpha;
uint combine;
uint secondFrom;
uint secondIsCube;
uint picture;
uint pictureSampler;
uint second;
uint secondSampler;
uint darkens;
uint haze;
uint numLayers;
uint layers[4];
float roughness;
float metal;
float shines;
uint isClear;
uint sun;
uint blend;
float bias0;
float polish;
float straight;
float4 polishes;
float4 clears;
float4 heights;
uint bumpPicture;
};

struct BoundMaterials
{
sMaterial _all[1];
};

struct sLight
{
float4 position;
float4 direction;
float4 ambient;
float4 diffuse;
float4 specular;
float4 cone;
};

struct BoundLights
{
sLight _all[1];
};

struct BoundPoints
{
uint _all[1];
};

struct sMove
{
float4x3 world;
uint2 points;
uint isNew;
};

struct BoundMoves
{
sMove _all[1];
};

struct main0_out
{
float4 result [[color(0)]];
};

static inline __attribute__((always_inline))
float IsLit(thread const float3& place, thread uint& tile, constant Values& _47, const device BoundTiles& boundTiles, thread const array<texture2d<float>, 24>& pictures)
{
for (; tile < (_47.first + 4u); tile++)
{
uint i = tile;
float3 there = float4x3(float3(boundTiles._all[i].toTile[0]), float3(boundTiles._all[i].toTile[1]), float3(boundTiles._all[i].toTile[2]), float3(boundTiles._all[i].toTile[3])) * float4(place, 1.0);
bool _93 = fast::max(abs(there.x), abs(there.y)) > (1.0 - boundTiles._all[i].edge);
bool _101;
if (!_93)
{
_101 = there.z > 1.0;
}
else
{
_101 = _93;
}
if (_101)
{
continue;
}
float2 at = float2(boundTiles._all[i].corner) + (((there.xy * 0.5) + float2(0.5)) * boundTiles._all[i].size);
return float(there.z <= pictures[_47.map].read(uint2(int2(at)), 0).x);
}
return 1.0;
}

static inline __attribute__((always_inline))
float GetPhase(thread const float& towards)
{
float to = 1.36000001430511474609375 - (1.2000000476837158203125 * towards);
return 0.064000003039836883544921875 / (to * sqrt(to));
}

fragment main0_out main0(constant Values& _47 [[buffer(0)]], const device BoundTiles& boundTiles [[buffer(6)]], array<texture2d<float>, 24> pictures [[texture(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
int2 pixel = int2(gl_FragCoord.xy);
float depth = pictures[_47.depths].read(uint2(clamp(pixel, int2(_47.area[0], _47.area[1]), (int2(_47.area[0], _47.area[1]) + int2(_47.area[2], _47.area[3])) - int2(1))), 0).x;
float2 at = float2(_47.start) + (float2(_47._step) * float2(pixel));
float3 along = (float3(_47.middle) + (float3(_47.right) * at.x)) + (float3(_47.down) * at.y);
float3 way = fast::normalize(along);
float towards = dot(way, fast::normalize(float3(_47.toSun)));
out.result = float4(0.0);
if (towards <= 0.20000000298023223876953125)
{
return out;
}
float near = (_47.nearness[0u] * depth) + _47.nearness[1u];
float _243;
if ((depth >= 1.0) || (near <= 0.0))
{
_243 = 280.0;
}
else
{
_243 = fast::min(length(along) / near, 280.0);
}
float end = _243;
uint x = uint(pixel.x) & 3u;
uint y = uint(pixel.y) & 3u;
uint number = (((((x ^ y) & 1u) * 8u) + ((x & 1u) * 4u)) + ((((x ^ y) >> uint(1)) & 1u) * 2u)) + (x >> uint(1));
float turned = fract(((float(number) + 0.5) / 16.0) + (float(_47.turn % 8u) * 0.61803400516510009765625));
float sum = 0.0;
uint tile = _47.first;
for (int i = 0; i < 8; i++)
{
float part = (float(i) + turned) / 8.0;
float away = (end * part) * part;
float haze = _47.thick * exp(((-fast::max(way.y * away, 0.0)) / 60.0) - (_47.thick * away));
float3 param = float3(_47.eye) + (way * away);
uint param_1 = tile;
float _360 = IsLit(param, param_1, _47, boundTiles, pictures);
tile = param_1;
sum += ((haze * part) * _360);
}
float param_2 = towards;
float param_3 = 0.20000000298023223876953125;
out.result.x = (((sum * 2.0) * end) / 8.0) * (GetPhase(param_2) - GetPhase(param_3));
return out;
}
)metal",
0 };

// shine.frag
static const char *const sShineFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Values
{
int4 area;
float2 nearness;
packed_float3 light;
uint depth;
uint depths;
uint beams;
};

struct main0_out
{
float4 colour [[color(0)]];
};

static inline __attribute__((always_inline))
float GetNear(thread const float& depth, constant Values& _19)
{
return fast::max((_19.nearness.x * depth) + _19.nearness.y, 0.0);
}

fragment main0_out main0(constant Values& _19 [[buffer(0)]], array<texture2d<float>, 24> pictures [[texture(0)]], array<sampler, 9> samplers [[sampler(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
float param = pictures[_19.depth].read(uint2(int2(gl_FragCoord.xy)), 0).x;
float here = GetNear(param, _19);
float2 size = float2(int2(pictures[_19.beams].get_width(), pictures[_19.beams].get_height()));
float2 corner = floor((gl_FragCoord.xy * 0.5) - float2(0.5));
float2 low = float2(_19.area.xy) + float2(1.0);
float2 high = float2(_19.area.xy + _19.area.zw) - float2(1.0);
float sum = 0.0;
float _all = 0.0;
for (int i = 0; i < 4; i++)
{
float2 place = fast::clamp(corner + (float2(float(i & 1), float(i >> 1)) * 2.0), low, high) / size;
float4 other = fast::max((pictures[_19.depths].gather(samplers[0], place, int2(0), component::x) * _19.nearness.x) + float4(_19.nearness.y), float4(0.0));
float4 weight = fast::max(float4(1.0) - (abs(other - float4(here)) / ((fast::max(other, float4(here)) * 0.25) + float4(9.9999999747524270787835121154785e-07))), float4(0.0)) + float4(0.001000000047497451305389404296875);
float4 less = select(float4(1.0), other / float4(fast::max(here, 9.9999999747524270787835121154785e-07)), (other * 1.25) < float4(here));
sum += dot(pictures[_19.beams].gather(samplers[0], place, int2(0), component::x) * less, weight);
_all += dot(weight, float4(1.0));
}
out.colour = float4(float3(_19.light) * (sum / _all), 0.0);
return out;
}
)metal",
0 };

// glow.frag
static const char *const sGlowFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Values
{
packed_float3 middle;
packed_float3 right;
packed_float3 down;
packed_float2 nearness;
packed_float2 start;
packed_float2 _step;
packed_float3 lamp;
float range;
packed_float3 light;
packed_float3 direction;
packed_float3 cone;
uint depth;
uint turn;
};

struct main0_out
{
float4 colour [[color(0)]];
};

static inline __attribute__((always_inline))
float2 CutCone(thread const float3& from, thread const float3& way, thread const float2& part, constant Values& _22)
{
float squared = _22.cone[1u] * _22.cone[1u];
float a = dot(way, float3(_22.direction));
float b = dot(from, float3(_22.direction));
float first = (a * a) - squared;
float half2 = (a * b) - (squared * dot(way, from));
float last = (b * b) - (squared * dot(from, from));
float root = (half2 * half2) - (first * last);
bool _82 = _22.cone[1u] <= 0.0;
bool _90;
if (!_82)
{
_90 = abs(first) < 9.9999999747524270787835121154785e-07;
}
else
{
_90 = _82;
}
if (_90)
{
return part;
}
if (root <= 0.0)
{
return float2(0.0);
}
float left = ((-half2) - sqrt(root)) / first;
float right = ((-half2) + sqrt(root)) / first;
float less = fast::min(left, right);
float more = fast::max(left, right);
if (first > 0.0)
{
float2 _131;
if (a > 0.0)
{
_131 = float2(fast::max(part.x, more), part.y);
}
else
{
_131 = float2(part.x, fast::min(part.y, less));
}
return _131;
}
float2 _162;
if ((b + ((a * (less + more)) * 0.5)) > 0.0)
{
_162 = float2(fast::max(part.x, less), fast::min(part.y, more));
}
else
{
_162 = float2(0.0);
}
return _162;
}

fragment main0_out main0(constant Values& _22 [[buffer(0)]], array<texture2d<float>, 24> pictures [[texture(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
int2 pixel = int2(gl_FragCoord.xy);
float2 at = float2(_22.start) + (float2(_22._step) * float2(pixel));
float3 along = (float3(_22.middle) + (float3(_22.right) * at.x)) + (float3(_22.down) * at.y);
float3 way = fast::normalize(along);
float depth = pictures[_22.depth].read(uint2(pixel), 0).x;
float near = (_22.nearness[0u] * depth) + _22.nearness[1u];
out.colour = float4(0.0);
float nearest = dot(float3(_22.lamp), way);
float aside = dot(float3(_22.lamp), float3(_22.lamp)) - (nearest * nearest);
float inside = (_22.range * _22.range) - aside;
if (inside <= 0.0)
{
return out;
}
float _285;
if ((depth >= 1.0) || (near <= 0.0))
{
_285 = 1000000000.0;
}
else
{
_285 = length(along) / near;
}
float end = _285;
float2 part = float2(fast::max(-nearest, -sqrt(inside)), fast::min(end - nearest, sqrt(inside)));
float3 from = (way * nearest) - float3(_22.lamp);
bool isSpot = _22.cone[0u] >= (-1.0);
if (isSpot)
{
float3 param = from;
float3 param_1 = way;
float2 param_2 = part;
part = CutCone(param, param_1, param_2, _22);
}
if (part.y <= part.x)
{
return out;
}
float off = sqrt(fast::max(aside, 0.0) + 9.0);
float angle = atan(part.x / off);
float wide = atan(part.y / off) - angle;
if (!isSpot)
{
float3 _384 = float3(_22.light) * fast::max((wide / off) - ((part.y - part.x) / ((_22.range * _22.range) + 9.0)), 0.0);
out.colour.x = _384.x;
out.colour.y = _384.y;
out.colour.z = _384.z;
return out;
}
float turned = fract(52.98291778564453125 * fract(dot(float2(pixel) + float2(5.588237762451171875 * float(_22.turn % 64u)), float2(0.067110560834407806396484375, 0.005837149918079376220703125))));
float sum = 0.0;
for (int i = 0; i < 10; i++)
{
float3 place = from + (way * (tan(angle + ((wide * (float(i) + turned)) / 10.0)) * off));
float away = length(place);
float middle = dot(place, float3(_22.direction)) / fast::max(away, 9.9999999747524270787835121154785e-07);
float far = away / _22.range;
float strength = powr(fast::clamp((middle - _22.cone[1u]) / fast::max(_22.cone[0u] - _22.cone[1u], 9.9999997473787516355514526367188e-05), 0.0, 1.0), fast::max(_22.cone[2u], 0.00999999977648258209228515625)) * fast::max(1.0 - (((far * far) * far) * far), 0.0);
sum += (strength * strength);
}
float3 _503 = float3(_22.light) * ((sum * wide) / (off * 10.0));
out.colour.x = _503.x;
out.colour.y = _503.y;
out.colour.z = _503.z;
return out;
}
)metal",
0 };

// bloom.frag
static const char *const sBloomFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

// Implementation of signed integer mod accurate to SPIR-V specification
template<typename Tx, typename Ty>
inline Tx spvSMod(Tx x, Ty y)
{
Tx remainder = x - y * (x / y);
return select(Tx(remainder + y), remainder, remainder == 0 || (x >= 0) == (y >= 0));
}

struct Values
{
uint2 exposures;
packed_int4 area;
uint from;
int camera;
};

constant bool isLarger_tmp [[function_constant(0)]];
constant bool isLarger = is_function_constant_defined(isLarger_tmp) ? isLarger_tmp : false;

struct BoundExposures
{
float values[1];
};

struct main0_out
{
float4 colour [[color(0)]];
};

static inline __attribute__((always_inline))
float3 Look(thread const float2& at, constant Values& _21, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 9>& samplers)
{
float2 low = float2(int2(_21.area[0], _21.area[1])) + float2(0.5);
float2 high = float2(int2(_21.area[0], _21.area[1]) + int2(_21.area[2], _21.area[3])) - float2(0.5);
return pictures[_21.from].sample(samplers[0], (fast::clamp(at, low, high) / float2(int2(pictures[_21.from].get_width(), pictures[_21.from].get_height()))), level(0.0)).xyz;
}

fragment main0_out main0(constant Values& _21 [[buffer(0)]], const device BoundExposures& boundExposures [[buffer(9)]], array<texture2d<float>, 24> pictures [[texture(0)]], array<sampler, 9> samplers [[sampler(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
float3 sum = float3(0.0);
if (isLarger)
{
for (int i = 0; i < 9; i++)
{
int2 to = int2(spvSMod(i, 3), i / 3) - int2(1);
float2 param = (gl_FragCoord.xy * 0.5) + float2(to);
sum += (Look(param, _21, pictures, samplers) * float((2 - abs(to.x)) * (2 - abs(to.y))));
}
out.colour = float4(sum / float3(16.0), 0.0);
return out;
}
float _all = 0.0;
float2 _163;
float _195;
for (int i_1 = 0; i_1 < 13; i_1++)
{
if (i_1 < 4)
{
_163 = (float2(float(i_1 & 1), float(i_1 >> 1)) * 2.0) - float2(1.0);
}
else
{
_163 = (float2(float(spvSMod(i_1 - 4, 3)), float((i_1 - 4) / 3)) - float2(1.0)) * 2.0;
}
float2 to_1 = _163;
if (i_1 < 4)
{
_195 = 4.0;
}
else
{
_195 = float((2 - (abs(int(to_1.x)) / 2)) * (2 - (abs(int(to_1.y)) / 2)));
}
float weight = _195;
float2 param_1 = (gl_FragCoord.xy * 2.0) + to_1;
float3 seen = fast::max(Look(param_1, _21, pictures, samplers), float3(0.0));
if (_21.camera >= 0)
{
seen *= boundExposures.values[_21.camera];
float most = fast::max(seen.x, fast::max(seen.y, seen.z));
float over = fast::clamp(most - 0.920000016689300537109375, 0.0, 8.0);
seen *= (over / fast::max(most, 9.9999997473787516355514526367188e-05));
weight /= (1.0 + over);
}
sum += (seen * weight);
_all += weight;
}
out.colour = float4(sum / float3(_all), 0.0);
return out;
}
)metal",
0 };

// fastest.frag
static const char *const sFastestFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float4 packed_float4x4[4];
typedef packed_float3 packed_float3x3[3];

struct Values
{
uint2 movements;
packed_int4 drawn;
packed_int4 shown;
int camera;
int tile;
uint light;
uint depth;
uint moved;
uint fastest;
float2 nearness;
};

struct sMovement
{
packed_float4x4 toPicture;
packed_float4x4 toBefore;
packed_float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

struct main0_out
{
float2 reach [[color(0)]];
};

static inline __attribute__((always_inline))
float GetDepth(thread const int2& pixel, thread const array<texture2d<float>, 24>& pictures, constant Values& _31)
{
return pictures[_31.depth].read(uint2(pixel), 0).x;
}

static inline __attribute__((always_inline))
float2 GetReach(thread const int2& pixel, thread const float& deep, thread const array<texture2d<float>, 24>& pictures, constant Values& _31, const device BoundMovements& boundMovements)
{
float2 way = pictures[_31.moved].read(uint2(pixel), 0).xy;
if (way.x == 50.0)
{
return float2(0.0);
}
if (way.x == 100.0)
{
float2 at = (((float2(pixel - int2(_31.drawn[0], _31.drawn[1])) + float2(0.5)) / float2(int2(_31.drawn[2], _31.drawn[3]))) * 2.0) - float2(1.0);
float3 _100;
if (deep >= 1.0)
{
_100 = float3x3(float3(boundMovements._all[_31.camera].sky[0]), float3(boundMovements._all[_31.camera].sky[1]), float3(boundMovements._all[_31.camera].sky[2])) * float3(at, 1.0);
}
else
{
_100 = (float4x4(float4(boundMovements._all[_31.camera].toBefore[0]), float4(boundMovements._all[_31.camera].toBefore[1]), float4(boundMovements._all[_31.camera].toBefore[2]), float4(boundMovements._all[_31.camera].toBefore[3])) * float4(at, deep - 1.0, 1.0)).xyw;
}
float3 old = _100;
if (old.z <= 0.0)
{
return float2(0.0);
}
way = (old.xy / float2(old.z)) - at;
}
float2 reach = (way * float2(int2(_31.shown[2], _31.shown[3]))) * 0.125;
return reach * fast::min(1.0, ((float(_31.tile) * float(_31.shown[3u])) / float(_31.drawn[3u])) / fast::max(length(reach), 9.9999999747524270787835121154785e-07));
}

fragment main0_out main0(constant Values& _31 [[buffer(0)]], const device BoundMovements& boundMovements [[buffer(8)]], array<texture2d<float>, 24> pictures [[texture(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
out.reach = float2(0.0);
int2 first = int2(gl_FragCoord.xy) * int2(_31.tile);
int2 low = max(first, int2(_31.drawn[0], _31.drawn[1]));
int2 high = min((first + int2(_31.tile)), (int2(_31.drawn[0], _31.drawn[1]) + int2(_31.drawn[2], _31.drawn[3])));
for (int y = low.y; y < high.y; y++)
{
for (int x = low.x; x < high.x; x++)
{
int2 param = int2(x, y);
int2 param_1 = int2(x, y);
float param_2 = GetDepth(param, pictures, _31);
float2 other = GetReach(param_1, param_2, pictures, _31, boundMovements);
if (dot(other, other) > dot(out.reach, out.reach))
{
out.reach = other;
}
}
}
return out;
}
)metal",
0 };

// motion.frag
static const char *const sMotionFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wmissing-braces"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

typedef packed_float4 packed_float4x4[4];
typedef packed_float3 packed_float3x3[3];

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

// Implementation of signed integer mod accurate to SPIR-V specification
template<typename Tx, typename Ty>
inline Tx spvSMod(Tx x, Ty y)
{
Tx remainder = x - y * (x / y);
return select(Tx(remainder + y), remainder, remainder == 0 || (x >= 0) == (y >= 0));
}

struct Values
{
uint2 movements;
packed_int4 drawn;
packed_int4 shown;
int camera;
int tile;
uint light;
uint depth;
uint moved;
uint fastest;
float2 nearness;
};

struct sMovement
{
packed_float4x4 toPicture;
packed_float4x4 toBefore;
packed_float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

constant int LOOKS_tmp [[function_constant(0)]];
constant int LOOKS = is_function_constant_defined(LOOKS_tmp) ? LOOKS_tmp : 16;

struct main0_out
{
float4 colour [[color(0)]];
};

static inline __attribute__((always_inline))
int2 InDrawn(thread const float2& at, constant Values& _41)
{
return clamp(int2(floor(((at - float2(int2(_41.shown[0], _41.shown[1]))) * float2(int2(_41.drawn[2], _41.drawn[3]))) / float2(int2(_41.shown[2], _41.shown[3])))), int2(0), int2(_41.drawn[2], _41.drawn[3]) - int2(1)) + int2(_41.drawn[0], _41.drawn[1]);
}

static inline __attribute__((always_inline))
float GetDepth(thread const int2& pixel, constant Values& _41, thread const array<texture2d<float>, 24>& pictures)
{
return pictures[_41.depth].read(uint2(pixel), 0).x;
}

static inline __attribute__((always_inline))
float Noise(thread const float2& pixel)
{
return fract(52.98291778564453125 * fract(dot(pixel, float2(0.067110560834407806396484375, 0.005837149918079376220703125))));
}

static inline __attribute__((always_inline))
float2 GetReach(thread const int2& pixel, thread const float& deep, constant Values& _41, thread const array<texture2d<float>, 24>& pictures, const device BoundMovements& boundMovements)
{
float2 way = pictures[_41.moved].read(uint2(pixel), 0).xy;
if (way.x == 50.0)
{
return float2(0.0);
}
if (way.x == 100.0)
{
float2 at = (((float2(pixel - int2(_41.drawn[0], _41.drawn[1])) + float2(0.5)) / float2(int2(_41.drawn[2], _41.drawn[3]))) * 2.0) - float2(1.0);
float3 _199;
if (deep >= 1.0)
{
_199 = float3x3(float3(boundMovements._all[_41.camera].sky[0]), float3(boundMovements._all[_41.camera].sky[1]), float3(boundMovements._all[_41.camera].sky[2])) * float3(at, 1.0);
}
else
{
_199 = (float4x4(float4(boundMovements._all[_41.camera].toBefore[0]), float4(boundMovements._all[_41.camera].toBefore[1]), float4(boundMovements._all[_41.camera].toBefore[2]), float4(boundMovements._all[_41.camera].toBefore[3])) * float4(at, deep - 1.0, 1.0)).xyw;
}
float3 old = _199;
if (old.z <= 0.0)
{
return float2(0.0);
}
way = (old.xy / float2(old.z)) - at;
}
float2 reach = (way * float2(int2(_41.shown[2], _41.shown[3]))) * 0.125;
return reach * fast::min(1.0, ((float(_41.tile) * float(_41.shown[3u])) / float(_41.drawn[3u])) / fast::max(length(reach), 9.9999999747524270787835121154785e-07));
}

static inline __attribute__((always_inline))
float3 Look(thread const float2& at, constant Values& _41, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 9>& samplers)
{
return pictures[_41.light].sample(samplers[0], (fast::clamp(at, float2(int2(_41.shown[0], _41.shown[1])) + float2(0.5), float2(int2(_41.shown[0], _41.shown[1]) + int2(_41.shown[2], _41.shown[3])) - float2(0.5)) / float2(int2(pictures[_41.light].get_width(), pictures[_41.light].get_height()))), level(0.0)).xyz;
}

fragment main0_out main0(constant Values& _41 [[buffer(0)]], const device BoundMovements& boundMovements [[buffer(8)]], array<texture2d<float>, 24> pictures [[texture(0)]], array<sampler, 9> samplers [[sampler(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
float3 here = pictures[_41.light].read(uint2(int2(gl_FragCoord.xy)), 0).xyz;
out.colour = float4(here, 1.0);
if (_41.camera < 0)
{
return out;
}
float2 param = gl_FragCoord.xy;
int2 pixel = InDrawn(param, _41);
int2 low = int2(_41.drawn[0], _41.drawn[1]) / int2(_41.tile);
int2 high = ((int2(_41.drawn[0], _41.drawn[1]) + int2(_41.drawn[2], _41.drawn[3])) - int2(1)) / int2(_41.tile);
float2 most = float2(0.0);
for (int i = 0; i < 9; i++)
{
float2 other = pictures[_41.fastest].read(uint2(clamp(((pixel / int2(_41.tile)) + int2(spvSMod(i, 3), i / 3)) - int2(1), low, high)), 0).xy;
if (dot(other, other) > dot(most, most))
{
most = other;
}
}
if (dot(most, most) < 0.25)
{
return out;
}
int2 param_1 = pixel;
float deep = GetDepth(param_1, _41, pictures);
float near = 1.0 - deep;
float2 param_2 = floor(gl_FragCoord.xy);
float _noise = Noise(param_2);
int2 param_3 = pixel;
float param_4 = deep;
float2 own = GetReach(param_3, param_4, _41, pictures, boundMovements);
float reach = length(own);
spvUnsafeArray<float2, 2> _421 = spvUnsafeArray<float2, 2>({ most, (reach < 0.5) ? most : own });
spvUnsafeArray<float2, 2> ways = _421;
float3 sum = float3(0.0);
for (int i_1 = 0; i_1 < LOOKS; i_1++)
{
float2 off = ways[i_1 & 1] * ((((float(i_1) + _noise) / float(LOOKS)) * 2.0) - 1.0);
float2 at = gl_FragCoord.xy + off;
float2 param_5 = at;
int2 there = InDrawn(param_5, _41);
int2 param_6 = there;
float its = GetDepth(param_6, _41, pictures);
float away = length(off);
float infront = fast::clamp((((1.0 - its) / fast::max(near, 1.0000000116860974230803549289703e-07)) - 1.019999980926513671875) * 20.0, 0.0, 1.0);
int2 param_7 = there;
float param_8 = its;
float part = fast::clamp((mix(reach, length(GetReach(param_7, param_8, _41, pictures, boundMovements)), infront) - away) + 1.0, 0.0, 1.0);
float2 param_9 = at;
sum += mix(here, Look(param_9, _41, pictures, samplers), float3(part));
}
float3 _503 = sum / float3(float(LOOKS));
out.colour.x = _503.x;
out.colour.y = _503.y;
out.colour.z = _503.z;
return out;
}
)metal",
0 };

// focus.frag
static const char *const sFocusFragmentText[] = {
R"metal(#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Values
{
uint2 movements;
packed_int4 drawn;
packed_int4 shown;
int camera;
int tile;
uint light;
uint depth;
uint moved;
uint fastest;
float2 nearness;
};

constant int LOOKS_tmp [[function_constant(0)]];
constant int LOOKS = is_function_constant_defined(LOOKS_tmp) ? LOOKS_tmp : 32;

struct sMovement
{
float4x4 toPicture;
float4x4 toBefore;
float3x3 sky;
};

struct BoundMovements
{
sMovement _all[1];
};

struct main0_out
{
float4 colour [[color(0)]];
};

static inline __attribute__((always_inline))
int2 InDrawn(thread const float2& at, constant Values& _40)
{
return clamp(int2(floor(((at - float2(int2(_40.shown[0], _40.shown[1]))) * float2(int2(_40.drawn[2], _40.drawn[3]))) / float2(int2(_40.shown[2], _40.shown[3])))), int2(0), int2(_40.drawn[2], _40.drawn[3]) - int2(1)) + int2(_40.drawn[0], _40.drawn[1]);
}

static inline __attribute__((always_inline))
float GetDepth(thread const int2& pixel, constant Values& _40, thread const array<texture2d<float>, 24>& pictures)
{
return pictures[_40.depth].read(uint2(pixel), 0).x;
}

static inline __attribute__((always_inline))
float GetDisc(thread const float& deep, constant Values& _40)
{
float _156;
if (deep >= 1.0)
{
_156 = 0.0;
}
else
{
_156 = fast::max((_40.nearness.x * deep) + _40.nearness.y, 0.0);
}
float near = _156;
return (fast::clamp(fast::max(1.0 - (near * 60.0), (near * 3.0) - 1.0), 0.0, 1.0) * 0.004999999888241291046142578125) * float(_40.shown[3u]);
}

static inline __attribute__((always_inline))
float Noise(thread const float2& pixel)
{
return fract(52.98291778564453125 * fract(dot(pixel, float2(0.067110560834407806396484375, 0.005837149918079376220703125))));
}

static inline __attribute__((always_inline))
float3 Look(thread const float2& at, constant Values& _40, thread const array<texture2d<float>, 24>& pictures, thread const array<sampler, 9>& samplers)
{
return pictures[_40.light].sample(samplers[0], (fast::clamp(at, float2(int2(_40.shown[0], _40.shown[1])) + float2(0.5), float2(int2(_40.shown[0], _40.shown[1]) + int2(_40.shown[2], _40.shown[3])) - float2(0.5)) / float2(int2(pictures[_40.light].get_width(), pictures[_40.light].get_height()))), level(0.0)).xyz;
}

fragment main0_out main0(constant Values& _40 [[buffer(0)]], array<texture2d<float>, 24> pictures [[texture(0)]], array<sampler, 9> samplers [[sampler(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
float3 here = pictures[_40.light].read(uint2(int2(gl_FragCoord.xy)), 0).xyz;
out.colour = float4(here, 1.0);
if (_40.camera < 0)
{
return out;
}
float2 param = gl_FragCoord.xy;
int2 param_1 = InDrawn(param, _40);
float deep = GetDepth(param_1, _40, pictures);
float param_2 = deep;
float own = GetDisc(param_2, _40);
float2 param_3 = floor(gl_FragCoord.xy);
float turned = Noise(param_3) * 6.283185482025146484375;
if (own < 0.5)
{
return out;
}
float3 sum = here;
float _all = 1.0;
for (int i = 0; i < LOOKS; i++)
{
float away = sqrt((float(i) + 0.5) / float(LOOKS)) * own;
float angle = (float(i) * 2.3999631404876708984375) + turned;
float2 at = gl_FragCoord.xy + (float2(cos(angle), sin(angle)) * away);
float2 param_4 = at;
int2 param_5 = InDrawn(param_4, _40);
float param_6 = GetDepth(param_5, _40, pictures);
float part = fast::clamp((GetDisc(param_6, _40) - away) + 1.0, 0.0, 1.0);
float2 param_7 = at;
sum += (Look(param_7, _40, pictures, samplers) * part);
_all += part;
}
float3 _310 = sum / float3(_all);
out.colour.x = _310.x;
out.colour.y = _310.y;
out.colour.z = _310.z;
return out;
}
)metal",
0 };

// speed.frag
static const char *const sSpeedFragmentText[] = {
R"metal(#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct Values
{
int from;
};

struct main0_out
{
float4 colour [[color(0)]];
};

fragment main0_out main0(constant Values& _24 [[buffer(0)]], array<texture2d<float>, 24> pictures [[texture(0)]], array<sampler, 9> samplers [[sampler(0)]], float4 gl_FragCoord [[position]])
{
main0_out out = {};
float3 sum = fract(gl_FragCoord.xyx * float3(0.0130000002682209014892578125, 0.0170000009238719940185546875, 0.01899999938905239105224609375));
if (_24.from >= 0)
{
float2 size = float2(int2(pictures[0].get_width(), pictures[0].get_height()));
for (int i = 0; i < 12; i++)
{
float angle = (float(i) * 2.400000095367431640625) + sum.x;
float2 to = (float2(cos(angle), sin(angle)) * sqrt(float(i) + 0.5)) * 3.0;
float3 seen = pictures[0].sample(samplers[0], ((gl_FragCoord.xy + to) / size), level(0.0)).xyz;
float3 way = fast::normalize((seen - float3(0.5)) + float3(0.00999999977648258209228515625, 0.0199999995529651641845703125, 0.02999999932944774627685546875));
sum = mix(sum, seen, float3(0.20000000298023223876953125)) + (exp(-sum) * (powr(fast::max(dot(way, fast::normalize(sum + float3(0.100000001490116119384765625))), 0.0), 24.0) * 0.0500000007450580596923828125));
}
}
out.colour = float4(fast::clamp(sum, float3(0.0), float3(1.0)), 1.0);
return out;
}
)metal",
0 };
