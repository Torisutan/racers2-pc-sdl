// A texture may say that there is a hole.
bool IsThere(uint number, uint triangleNumber, vec2 at, vec3 from, vec3 wayRight, vec3 wayDown)
{
    const sThing thing = Things(things).all[number];
    const sObject object = Objects(objects).all[GetObject(thing, triangleNumber)];
    Points points = Points(object.points);
    const uvec3 corners = GetCorners(thing, object.size, triangleNumber);
    const sTriangle triangle = GetTriangle(points, object.position, object.world, corners);
    const sTexel texel = GetTexel(points, object.place, corners, triangle, at, from, wayRight, wayDown);
    const sMaterial surface = Materials(materials).all[object.material];
    const float picture = textureGrad(sampler2D(pictures[nonuniformEXT(surface.picture)], samplers[nonuniformEXT(surface.pictureSampler)]), texel.place, texel.right, texel.down).a;
    float colour = 1.0;
    if (object.colour != NOTHING)
        colour = dot(vec3(1.0 - at.x - at.y, at), vec3(GetColour(points, corners.x + object.colour).a, GetColour(points, corners.y + object.colour).a, GetColour(points, corners.z + object.colour).a));
    return GetAlpha(surface, object.numLights, picture, colour) >= surface.leastAlpha;
}

// The first solid thing on the way. `flags`: gl_RayFlagsCullBackFacingTrianglesEXT for the camera's rays, others meet both sides. `most`: no further than that. Without one
// `distance` is 1e9
sHit FindSolid(uint flags, vec3 from, float least, vec3 way, vec3 wayRight, vec3 wayDown, float most, out float distance)
{
    rayQueryEXT ray;
    rayQueryInitializeEXT(ray, accelerationStructureEXT(scene), flags, 1 | 2, from, least, way, most);
    while (rayQueryProceedEXT(ray))
        if (IsThere(rayQueryGetIntersectionInstanceCustomIndexEXT(ray, false) + rayQueryGetIntersectionGeometryIndexEXT(ray, false), rayQueryGetIntersectionPrimitiveIndexEXT(ray, false),
                    rayQueryGetIntersectionBarycentricsEXT(ray, false), from, wayRight, wayDown))
            rayQueryConfirmIntersectionEXT(ray);
    distance = 1.0e9;
    if (rayQueryGetIntersectionTypeEXT(ray, true) != gl_RayQueryCommittedIntersectionTriangleEXT)
        return sHit(NOTHING, 0, vec2(0.0));
    distance = rayQueryGetIntersectionTEXT(ray, true);
    return sHit(rayQueryGetIntersectionInstanceCustomIndexEXT(ray, true) + rayQueryGetIntersectionGeometryIndexEXT(ray, true), rayQueryGetIntersectionPrimitiveIndexEXT(ray, true),
                rayQueryGetIntersectionBarycentricsEXT(ray, true));
}
