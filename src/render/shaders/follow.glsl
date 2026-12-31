// Follows one ray at a time: StartRay, then NextMet until it is false. Each time it is true there is a triangle that may count: KeepMet says so, and then nothing behind it comes any more.
// With a card that can do it by itself, or (SOFT_RAYS) through trees of boxes that SoftRays.cpp has made. Needs hit.glsl and `scene`.
#if !SOFT_RAYS
const uint FIRST_MET = gl_RayFlagsTerminateOnFirstHitEXT, ASK_ALL = gl_RayFlagsNoOpaqueEXT;        // the first one that counts is enough; NextMet also stops at what is solid
#define StartRay(flags, kinds, from, least, way, most) rayQueryEXT ray; rayQueryInitializeEXT(ray, accelerationStructureEXT(scene), flags, kinds, from, least, way, most)
#define NextMet() rayQueryProceedEXT(ray)
#define KeepMet() rayQueryConfirmIntersectionEXT(ray)
#define IsKept() (rayQueryGetIntersectionTypeEXT(ray, true) == gl_RayQueryCommittedIntersectionTriangleEXT)
#define GetMetDistance(isKept) rayQueryGetIntersectionTEXT(ray, isKept)
#define GetMetThing(isKept) rayQueryGetIntersectionInstanceCustomIndexEXT(ray, isKept) + rayQueryGetIntersectionGeometryIndexEXT(ray, isKept)
#define GetMetTriangle(isKept) rayQueryGetIntersectionPrimitiveIndexEXT(ray, isKept)
#define GetMetPlace(isKept) rayQueryGetIntersectionBarycentricsEXT(ray, isKept)
#else
const uint FIRST_MET = 4, ASK_ALL = 2;          // as gl_RayFlags. Others are not known here: both sides of a triangle count
struct sSoftNode { vec3 low[2], high[2]; uint child[2]; };              // sRayNode, RayTree.h
struct sSoftTriangle { vec3 start, second, third; uint number, part; }; // sRayTriangle
struct sSoftThing {             // cSoftRays::sThing
    mat4x3 toThing;             // from the world
    uvec2  nodes, triangles;
    uint   first, kind;         // the first of its parts in `things`, eRayKind
};
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer SoftNodes { sSoftNode all[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer SoftTriangles { sSoftTriangle all[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer SoftThings { sSoftThing all[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer SoftScene { uvec2 nodes, things; uint roots[2]; };

const uint LEAF = 0x80000000u, LEAVE = 0xffffffffu;     // LEAVE: the tree of a thing is done, the ray goes on in the world
const int MOST_WAITING = 64;
uint waiting[MOST_WAITING];     // nodes and leaves
int numWaiting;
uint leafNext, leafEnd;         // triangles
uint softFlags, softKinds, softKind, softFirst;
bool isInside;                  // of a thing
uvec2 softNodes, softTriangles;
vec3 softFrom, softWay, hereFrom, hereWay, herePart;   // in the world, and where the ray is now
float softLeast;
sHit metHit, keptHit;
float metDistance, keptDistance;

void SetHere(vec3 from, vec3 way)
{
    hereFrom = from;
    hereWay = way;
    herePart = 1.0 / mix(way, vec3(1.0e-20), lessThan(abs(way), vec3(1.0e-20)));
}

void Wait(uint what)
{
    if (numWaiting < MOST_WAITING)
        waiting[numWaiting++] = what;
}

void StartRay(uint flags, uint kinds, vec3 from, float least, vec3 way, float most)
{
    SoftScene all = SoftScene(scene);
    softFlags = flags;
    softKinds = kinds;
    softFrom = from;
    softWay = way;
    softLeast = least;
    softNodes = all.nodes;
    isInside = false;
    SetHere(from, way);
    leafNext = leafEnd = 0;
    keptHit = sHit(NOTHING, 0, vec2(0.0));
    keptDistance = most;
    numWaiting = 1;
    waiting[0] = all.roots[kinds == 8 ? 1 : 0];
}

void KeepMet()
{
    keptHit = metHit;
    keptDistance = metDistance;
    if ((softFlags & FIRST_MET) != 0) {
        numWaiting = 0;
        leafNext = leafEnd;
    }
}

bool NextMet()
{
    while (true) {
        while (leafNext < leafEnd) {
            const sSoftTriangle its = SoftTriangles(softTriangles).all[leafNext++];
            const vec3 across = cross(hereWay, its.third);
            const float size = dot(its.second, across);
            if (size == 0.0)
                continue;
            const vec3 to = hereFrom - its.start, other = cross(to, its.second);
            const vec2 at = vec2(dot(to, across), dot(hereWay, other)) / size;
            const float away = dot(its.third, other) / size;
            if (!(at.x >= 0.0 && at.y >= 0.0 && at.x + at.y <= 1.0 && away > softLeast && away < keptDistance))
                continue;
            metHit = sHit(softFirst + its.part, its.number, at);
            metDistance = away;
            if (softKind != 1 || (softFlags & ASK_ALL) != 0)
                return true;
            KeepMet();
        }
        if (numWaiting == 0)
            return false;
        const uint what = waiting[--numWaiting];
        if (what == LEAVE) {
            isInside = false;
            softNodes = SoftScene(scene).nodes;
            SetHere(softFrom, softWay);
        } else if (what < LEAF) {
            const sSoftNode node = SoftNodes(softNodes).all[what];
            vec2 near, far;
            for (int i = 0; i < 2; i++) {
                const vec3 a = (node.low[i] - hereFrom) * herePart, b = (node.high[i] - hereFrom) * herePart, first = min(a, b), last = max(a, b);
                near[i] = max(max(first.x, first.y), max(first.z, softLeast));
                far[i] = min(min(last.x, min(last.y, last.z)) * 1.000001, keptDistance);
            }
            const bool one = near.x <= far.x && node.low[0].x <= node.high[0].x, two = near.y <= far.y && node.low[1].x <= node.high[1].x;
            const int nearer = near.y < near.x ? 1 : 0;
            if (one && two) {
                Wait(node.child[1 - nearer]);
                Wait(node.child[nearer]);
            } else if (one || two) {
                Wait(node.child[one ? 0 : 1]);
            }
        } else if (isInside) {
            leafNext = what & 0x0fffffffu;
            leafEnd = leafNext + ((what >> 28) & 7u) + 1u;
        } else {
            const sSoftThing thing = SoftThings(SoftScene(scene).things).all[what & 0x0fffffffu];
            if ((thing.kind & softKinds) == 0)
                continue;
            isInside = true;
            softKind = thing.kind;
            softFirst = thing.first;
            softNodes = thing.nodes;
            softTriangles = thing.triangles;
            SetHere(thing.toThing * vec4(softFrom, 1.0), mat3(thing.toThing) * softWay);
            Wait(LEAVE);
            Wait(0);
        }
    }
    return false;
}

#define IsKept() (keptHit.thing != NOTHING)
#define GetMetDistance(isKept) (isKept ? keptDistance : metDistance)
#define GetMetThing(isKept) (isKept ? keptHit : metHit).thing
#define GetMetTriangle(isKept) (isKept ? keptHit : metHit).triangle
#define GetMetPlace(isKept) (isKept ? keptHit : metHit).at
#endif
