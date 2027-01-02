// What the shaders of the modern renderer know of a picture, as VulkanObjects.cpp puts it into memory. All of it lies there without gaps.
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_buffer_reference_uvec2 : require
#extension GL_EXT_scalar_block_layout : require
#include "movement.glsl"

struct sCamera {
    mat4   toPicture;           // from the world
    mat4x3 view;
    vec3   eye;                 // in the world
    uint   firstTile, numTiles; // of the sun's shadows, 0 = it has none
    uint   shadowMap;           // in the table of textures
    float  lamp;                // cone.w of the light whose shadows it knows, 0 = none
    uint   lampTile;
    vec3   sky[4];              // see sSkyLight
    vec3   horizon;             // the colour of the haze
    float  haze;                // how thick, 0 = there is none
    uint   occlusion;           // how free each place is, a picture of half the size, in the table of textures. NOTHING = not known
    uint   solid;               // the depth that belongs to it
    vec2   nearness;            // see sScreenRays
    vec2   jitter;              // so far everything but overlays is moved on the picture (-1 to 1), to get smooth edges over time
    uint   movement;            // in movements, NOTHING = there is no picture before
    vec2   smallStart, smallStep;       // -1 to 1 on the picture for the pixel 0 0 of `solid`, and from one to the next
    uint   last;                // the light of the picture before, in the table of textures. NOTHING = there is none, or `movement` or `solid` is not known
    uint   skyCube;             // the sky all around, in the table of cubes. NOTHING = there is none
    float  time;                // of the game, in seconds, for waves
    uvec2  rayScene, things;    // for rays, see hit.glsl. 0 = there is none
    uint   ice;                 // what is inside of it (ice.glsl), in the table of textures
    float  puddles;             // how far they have grown, 0 to 1 (wet.glsl)
    uvec2  probes;              // probes.glsl, if the constant below says that there are any
    uvec2  probeLights;         // around.comp. 0 = there is nothing
    uint   traces;              // of wheels in the ground (traces.glsl), in the table of textures. NOTHING = there are none
    vec2   tracesMiddle;        // x and z: around this place it knows them
    float  tracesReach;         // so far each way
    uvec2  ruts;                // what they look like, for each eGround
};
struct sObject {
    mat4x3 world;
    uvec2  points;              // where its vertices are
    uint   size;                // of a vertex. This and the places in it count in numbers of four bytes, NOTHING = it does not have that
    uint   position, normal, colour, place;
    uint   material, camera;
    uint   firstLight;
    int    numLights;           // -1 = the vertices have their final colour
    uint   moved;               // in moves, NOTHING = it stands still
};
struct sMaterial {
    vec4   glow, ambient, diffuse, specular;    // see sModelMaterial
    mat4x3 secondTransform;
    float  alpha, leastAlpha;
    uint   combine;             // eTextureCombine
    uint   secondFrom;          // see sModelDraw
    uint   secondIsCube;
    uint   picture, pictureSampler, second, secondSampler;      // in the table of textures
    uint   darkens;             // how what is behind it gets darker: 0 as linear light does, 1 the more like the original the darker its own
                                // colour is, 2 just like the original
    uint   haze;                // what is far away: 0 stays as it is, like the sky, 1 takes the colour of the haze, 2 gets black, as it is only added,
                                // 3 only gets more transparent, 4 gets white, as what is behind it is multiplied by it
    uint   numLayers;           // only for the terrain
    uint   layers[4];           // their textures. All of them repeat
    float  roughness, metal;    // as in sSurface, MaterialRules.h
    float  shines;              // by itself, on top of `glow`. Less than 0 = its light gets brighter so many times
    uint   isClear;             // its highlights are not to get as transparent as the rest
    uint   sun;                 // light from directions gets here: 0 all of it, 1 as far as the light in the colours of its vertices says, 2 none, as
                                // it is in those colours already, 3 all of it, and nothing throws a shadow there, like the sky
    uint   blend;               // for rays: 0 = it hides what is behind it, else 64 + what its colour is multiplied by + 8 * what the light from behind is
                                // multiplied by, as in eBlendFactor
    float  bias;                // it is so much nearer, in depth: something flat that lies on something else
    float  polish, straight;    // for paths of light: under a clear layer, or metal, that mirrors: 1 - its roughness, 0 = there is none, and how much
                                // of the light from straight ahead it mirrors
    vec4   polishes, clears;    // of each layer of the ground, of a model only the first. The second: see sSurface
    vec4   heights;             // the same: how high its bumps are (sSurface::bump)
    uint   bumpPicture;         // a normal map, in the table of textures. NOTHING = the texture itself says how high it is
    vec3   shape;               // of bricks (shape.glsl): how many of them lie side by side and above each other in the texture, and where the first begins
    vec3   shallow;             // of a liquid: its colour where it is shallow and where it is deep, through how much of it two thirds of what is
    float  sight;               // below are gone, and how much foam it has (sSurface)
    vec3   deep;
    float  foam;
    vec4   grounds;             // of each layer of the ground: what wheels leave in it, eGround
};
struct sLight {
    vec4 position, direction, ambient, diffuse, specular, cone;         // see sShaderLight, but in the world. cone.w: 1 = it is the sun, 2 and more
                                                                        // = a number for each lamp
};
struct sTile {                  // sShadowTile, SunShadows.h
    mat4x3 toTile;
    vec4   away;
    vec2   corner;
    float  size, edge, pixel, depth;
};
struct sMove {                  // where it was in the last picture
    mat4x3 world;
    uvec2  points;
    uint   isNew;               // it was not there
};
const uint NOTHING = 0xffffffffu;
// What is drawn in a way of its own: particles, those of them that light falls on, like smoke and snow, the marks of tyres, and rain, which is a model of lines. A particle is a rectangle on the picture. For those sObject::normal is the camera that
// sees the world, and `view` of their own camera leads back there: middle, right and down as in sScreenRays, but for pixels, then the length of the first in x.
layout(constant_id = 13) const int effect = 0;
// The light from everywhere is what probes have found, not the guess of 2001
layout(constant_id = 15) const bool probed = false;
// There is a picture of half the size that knows that light already (around.comp). 2 = and this thing is in it
layout(constant_id = 16) const int halved = 0;
layout(constant_id = 17) const bool oneHalved = false;      // small chips take the best of the four places, not all
const int PARTICLES = 1, MARKS = 2, MIST = 3, RAIN = 4, LAVA = 5, PORTAL = 6, DROPS = 7;

#if BOUND    // for graphics cards without addresses (Metal): the same tables in slots, and the address in the brackets is not looked at. `Points` belong to one object, so each is drawn by itself
layout(set = 1, binding = 0, scalar) readonly buffer BoundCameras { sCamera all[]; } boundCameras;
layout(set = 1, binding = 1, scalar) readonly buffer BoundObjects { sObject all[]; } boundObjects;
layout(set = 1, binding = 2, scalar) readonly buffer BoundMaterials { sMaterial all[]; } boundMaterials;
layout(set = 1, binding = 3, scalar) readonly buffer BoundLights { sLight all[]; } boundLights;
layout(set = 1, binding = 4, scalar) readonly buffer BoundPoints { uint all[]; } boundPoints;
layout(set = 1, binding = 5, scalar) readonly buffer BoundTiles { sTile all[]; } boundTiles;
layout(set = 1, binding = 6, scalar) readonly buffer BoundMoves { sMove all[]; } boundMoves;
#define Cameras(address) boundCameras
#define Objects(address) boundObjects
#define Materials(address) boundMaterials
#define Lights(address) boundLights
struct Points { uvec2 slot; };      // 0 = of the object, 1 = where they were in the last picture (moved.vert)
Points GetOldPoints() { return Points(uvec2(1)); }     // before the next line, which would turn it into 0
#define Points(address) Points(uvec2(0))
#define OldPoints(address) GetOldPoints()
#if MOVED
layout(set = 1, binding = 9, scalar) readonly buffer BoundOldPoints { uint all[]; } boundOldPoints;
uint Word(Points points, uint at) { return points.slot.x == 0 ? boundPoints.all[at] : boundOldPoints.all[at]; }
#else
#define Word(points, at) boundPoints.all[at]
#endif
#define Tiles(address) boundTiles
#define Moves(address) boundMoves
#else
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Cameras { sCamera all[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Objects { sObject all[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Materials { sMaterial all[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Lights { sLight all[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Points { uint all[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Tiles { sTile all[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Moves { sMove all[]; };
#define OldPoints(address) Points(address)
#define Word(points, at) points.all[at]
#endif

#ifndef NO_PLACES
layout(push_constant, scalar) uniform Places {
    uvec2 cameras, objects, materials, lights, shadows, moves, movements;
    uint  lastObject, lastMaterial;
    uint  tile;                 // only for what the sun sees
};
#endif
