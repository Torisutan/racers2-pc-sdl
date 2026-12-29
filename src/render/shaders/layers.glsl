// What is clear on the way, the first one first, MOST at a time: rain and haze are many sheets, one behind the other.
const int MOST = 8, MOST_TIMES = 8;
struct sLayer { float place; sHit hit; };
sLayer layers[MOST];
int numLayers;
void FindLayers(uint flags, uint kinds, vec3 from, float least, vec3 way, float most, float after)
{
    numLayers = 0;
    rayQueryEXT ray;
    rayQueryInitializeEXT(ray, accelerationStructureEXT(scene), flags | gl_RayFlagsNoOpaqueEXT, kinds, from, least, way, 1.0e9);
    while (rayQueryProceedEXT(ray)) {
        const sHit hit = sHit(rayQueryGetIntersectionInstanceCustomIndexEXT(ray, false) + rayQueryGetIntersectionGeometryIndexEXT(ray, false),
                              rayQueryGetIntersectionPrimitiveIndexEXT(ray, false), rayQueryGetIntersectionBarycentricsEXT(ray, false));
        const sThing thing = Things(things).all[hit.thing];
        const uint number = GetObject(thing, hit.triangle);
        float place;
        if (kinds == 8) {
            place = -float(number);             // the sky is painted: what comes later lies on top
        } else {
            // The same as the depth on a screen, where what lies on the ground gets a little nearer
            place = 1.0 / rayQueryGetIntersectionTEXT(ray, false) + abs(nearness.x) * Materials(materials).all[Objects(objects).all[number].material].bias;
            if (place * most < 1.0)
                continue;
            place = 1.0 / place;
        }
        if (place <= after || (numLayers == MOST && place >= layers[MOST - 1].place))
            continue;
        int i = min(numLayers, MOST - 1);
        for (; i > 0 && layers[i - 1].place > place; i--)
            layers[i] = layers[i - 1];
        layers[i] = sLayer(place, hit);
        numLayers = min(numLayers + 1, MOST);
    }
}
