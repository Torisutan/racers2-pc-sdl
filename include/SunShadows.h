#ifndef LR2_SUNSHADOWS_H
#define LR2_SUNSHADOWS_H

// Where the sun looks from: for each camera four squares ("tiles") of one large image of depths, each for a ball in front of the camera that is
// larger and further away than the one before. Port only.
#include "BasicRenderer.h"
#include "SystemVector.h"
#include <stdint.h>

// As in shadow.glsl.
struct sShadowTile {
    float toTile[4][3];         // from the world: x and y from -1 to 1, z from 0 (towards the sun) to 1
    float corner[2], size;      // in the image, in pixels
    float edge;                 // so much of -1 to 1 is left out at the edges, where a soft shadow would look into the next tile
    float pixel, depth;         // the size of a pixel, and of z from 0 to 1, in the world
};

struct cSunShadows {
    enum { TILES = 4, MOST = 4 * TILES };       // for one camera, in the whole image

    cSunShadows() : m_size(0), m_across(0), m_used(0) {}

    // For the next picture: `size` pixels each way for `cameras` (1 to 4).
    void Begin(int size, int cameras);
    // `direction` of the sunlight. Returns the first of TILES new ones in m_tiles, -1 = there is no room left.
    int  Add(const sMatrix4 &view, const Vector &direction);
    // Can something in this ball throw a shadow into the tile?
    static bool Reaches(const sShadowTile &tile, const float (&middle)[3], float radius);

    cSystemVector<sShadowTile> m_tiles;

private:
    int m_size, m_across, m_used;
};

// The ball around `count` places that are `stride` bytes apart. Returns its radius, less than 0 = there are none.
float FindBall(const unsigned char *places, size_t stride, size_t count, float (&middle)[3]);

#endif // LR2_SUNSHADOWS_H
