#ifndef LR2_SUNSHADOWS_H
#define LR2_SUNSHADOWS_H

// Where the sun looks from: for each camera four squares ("tiles") of one large image of depths, each for a ball in front of the camera that is
// larger and further away than the one before. Below them is a row with one more for each camera: what the strongest lamp sees. Port only.
#include "BasicRenderer.h"
#include "Lighting.h"
#include "SystemVector.h"
#include <stdint.h>

// So far, up or down, the ground with fewer triangles that the wide tiles get may be from where it is. A square of the ground is as wide.
static const float COARSE_GROUND = 2.0f;

// As in shadow.glsl.
struct sShadowTile {
    float toTile[4][3];         // from the world: x and y from -1 to 1, z from 0 (towards the sun) to 1
    float away[4];              // by this the result is to be divided. The sun: 0 0 0 1. A lamp: the distance along its middle
    float corner[2], size;      // in the image, in pixels
    float edge;                 // so much of -1 to 1 is left out at the edges, where a soft shadow would look into the next tile
    bool IsWide() const { return away[0] == 0.0f && away[1] == 0.0f && away[2] == 0.0f && pixel * size > 120.0f; }      // of the sun, and for what is far away
    float pixel, depth;         // the size of a pixel, and of z from 0 to 1, in the world. A lamp: the pixel at a distance of 1, and its range
};

// The tiles of a camera
struct sCameraShadows {
    int first;                  // of the sun, -1 = it throws no shadows there, and those of the game stay
    int lamp;                   // -1 = none
    int light;                  // which one that is, in cScene::m_allLights
    int rays;                   // which of sOcclusion::rays, -1 = none
};

struct cSunShadows {
    enum { TILES = 4, LAMPS = 4, MOST = 4 * TILES + LAMPS };      // for one camera, in the row below, in the whole image

    cSunShadows() : m_size(0), m_across(0), m_used(0), m_numLamps(0) {}

    // How high the image is that is `size` wide.
    static int GetHeight(int size) { return size + size / LAMPS; }
    // For the next picture: `size` pixels each way for `cameras` (1 to 4).
    void Begin(int size, int cameras);
    // `direction` of the sunlight. Returns the first of TILES new ones in m_tiles, -1 = there is no room left.
    int  Add(const sMatrix4 &view, const Vector &direction);
    // How bright a lamp shines where the camera looks, 0 = not at all.
    static float GetStrength(const sMatrix4 &view, const sLightSettings &lamp);
    // Returns its tile in m_tiles, -1 = there is no room left.
    int  AddLamp(const sMatrix4 &view, const sLightSettings &lamp);
    // Can something in this ball throw a shadow into the tile?
    static bool Reaches(const sShadowTile &tile, const float (&middle)[3], float radius);

    cSystemVector<sShadowTile> m_tiles;

private:
    int m_size, m_across, m_used, m_numLamps;
};

// The ball around `count` places that are `stride` bytes apart. Returns its radius, less than 0 = there are none.
float FindBall(const unsigned char *places, size_t stride, size_t count, float (&middle)[3]);

#endif // LR2_SUNSHADOWS_H
