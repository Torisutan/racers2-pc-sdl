#ifndef LR2_SKYLIGHT_H
#define LR2_SKYLIGHT_H

// How much light a surface gets from the sky, depending on where it faces. Worked out from the pictures on the box around the world. Below the
// horizon is the ground, which gives back a part of it. Port only.

struct sSkyLight {
    // In linear light, for a surface that faces `n`: way[0] + way[1] * n.x + way[2] * n.y + way[3] * n.z, not less than 0. It is the part of what comes
    // from everywhere in the original, so its brightness is 1 on average.
    float way[4][3];
    float horizon[3];           // what the sky looks like there, in linear light. Haze has this colour
    float haze;                 // how thick that is: 1 / the distance at which half of what is seen is haze. 0 = none
};

struct cSkyLight {
    enum { SMALL = 8 };         // the pictures are looked at in this size

    cSkyLight() { Begin(); }
    void Begin();
    // A piece of the sky around 0 0 0, y is up. `pixels`: SMALL rows of SMALL times red, green, blue, alpha.
    void AddTriangle(const float (&places)[3][3], const float (&uv)[3][2], const unsigned char *pixels);
    // The same everywhere if less than most of the sky is known.
    sSkyLight Finish() const;
    static sSkyLight Nothing();

private:
    float m_light[4][3];        // of what is above the horizon: all of it, and times x, y, z of where it comes from
    float m_horizon[4];         // what is close to it, and how much that is
    float m_size;               // of the sky that is known; all above the horizon is 2 pi
};

#endif // LR2_SKYLIGHT_H
