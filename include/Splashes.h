#ifndef LR2_SPLASHES_H
#define LR2_SPLASHES_H

// Where wheels meet liquids, and the drops that fly there, for the modern renderer. Port only, and only looked at: the race never reads it.
#include "Maths.h"
#include <unordered_map>
#include <vector>

struct sLiquidPlace {
    float height;           // of its surface there
    int   texture;          // says what it is (sSurface::liquid)
};

// All surfaces of liquids in the world. Each is made of pieces with four corners, as seen from above; what stands upright is none.
struct cLiquids {
    void AddSheet(const void *owner, int texture, const Vector &middle, const Quaternion &turn, float width, float length);
    void AddPiece(const void *owner, int texture, const Vector (&corners)[4]);      // one after the other around it
    void Remove(const void *owner);
    bool Find(const Vector &at, sLiquidPlace &place) const;     // the lowest one that `at` is in
    // Is one whose texture `isIt` takes less than `far_` from there, seen from above?
    template <class tIsIt> bool HasNear(const Vector &at, float far_, tIsIt isIt) const
    {
        for (const sPiece &piece : m_pieces)
            if (at.x > piece.left - far_ && at.x < piece.right + far_ && at.z > piece.back - far_ && at.z < piece.front + far_ && isIt(piece.texture))
                return true;
        return false;
    }

    // What stands upright: portals, mostly
    struct sGate {
        const void *owner;
        int         texture;
        Vector      middle, across, up, normal;     // the first two reach from the middle to its edges
        float       nearest, rest;                  // the nearest wheel in this step; parts of a light that are still to come
    };
    std::vector<sGate> m_gates;

private:
    struct sPiece {
        const void *owner;
        int         texture;
        float       left, right, back, front;
        Vector      corners[4];
    };
    std::vector<sPiece> m_pieces;
};

// RING: foam on the surface that gets wider, `size` at its end. DUST: a cloud that does the same in the air and does not fall.
// OIL: a film of colours on the ground, `speed` is its normal. TRACK: a wet spot on the ground that dries, `speed` is its normal. BOLT: an electric spark that falls, in `colour`. SPARK: a light that flies straight on. GATE: a ring of light that stands, `speed` is its normal. Both in the colour of their portal.
enum eSplash { SPLASH_DROP, SPLASH_RING, SPLASH_DUST, SPLASH_SPARK, SPLASH_GATE, SPLASH_BOLT, SPLASH_TRACK, SPLASH_OIL };
struct sSplashDrop {
    Vector from, speed;     // in units and units a second. Gravity does the rest, in the shader
    float  born, life;      // in seconds of the game
    float  size;            // half as wide as it is
    float  floor;           // it is gone when it falls below this
    int    texture;         // of its liquid, -1 for DUST
    int    kind;            // eSplash
    unsigned colour;        // of DUST: red << 16 | green << 8 | blue
};

// Lightning or a laser: it lights what is near, and lightning throws sparks where it ends.
struct sBeam {
    const void *owner;
    Vector      start, end;
    float       red, green, blue;       // 0 to 1
    float       bright, rest;           // follows what the game shows, without its flicker; parts of a spark that are still to come
};

struct cSplashes {
    enum { MAX_DROPS = 4096 };                      // the oldest make room for new ones

    void SetWanted(bool isWanted);                  // false forgets everything
    void Reset();
    void SetRain(bool isRaining, float puddles) { m_isRaining = isRaining; m_puddles = puddles; }      // as camera.puddles
    // Each step for each wheel. `wheel` only tells them apart.
    void Move(const void *wheel, const Vector &at, const Vector &speed, float radius);
    // And for each that touches the ground at `at`. `slip`: how fast the tyre slides. `dusty` and the colour are the game's own for that ground. On a road a
    // tyre that slides smokes.
    void Dust(const void *wheel, const Vector &at, const Vector &normal, const Vector &speed, float radius, float slip, float dusty, unsigned colour, bool isRoad);

    // Each step for each piece of the line where a waterfall lands: rings on what it falls into, and drops of that. `rest`: parts of one that are still to come
    void Land(const Vector &a, const Vector &b, float size, float &rest);
    void Oil(const Vector &at, const Vector &normal, float size);       // each step for each slick
    void Scrape(const Vector &at, const Vector &speed);         // a brick of a car touches something hard
    // Each step. `bright`: 0 to 1, as the game shows it now
    void Beam(const void *owner, const Vector &start, const Vector &end, float red, float green, float blue, float bright, bool throwsSparks);
    void RemoveBeam(const void *owner);
    const std::vector<sBeam> &GetBeams() const { return m_beams; }

    unsigned GetRace() const { return m_race; }     // another one: everything known of them is void
    unsigned GetBegin() const { return m_count > MAX_DROPS ? m_count - MAX_DROPS : 0; }
    unsigned GetEnd() const { return m_count; }
    const sSplashDrop &Get(unsigned number) const { return m_drops[number % MAX_DROPS]; }
    float    GetLastEnd() const { return m_lastEnd; }       // when the last of them is gone

private:
    struct sWheel {
        bool  isIn;
        int   texture;
        float height, left;         // when it came out, in seconds of the game
        float rest;                 // parts of a drop that are still to come
        float way;                  // it has gone in the liquid since its last ring
        Vector at;
    };
    float Random();                 // 0 to 1. Its own, as those of the game decide the race
    void  Add(const Vector &from, const Vector &speed, float life, float size, float floor, int texture, eSplash kind = SPLASH_DROP, unsigned colour = 0);
    void  MoveGates();
    void  Cross(const Vector &from, const Vector &to, const Vector &speed, float radius);
    void  Burst(const Vector &at, const Vector &speed, float fall, float radius, int texture);

    std::vector<sSplashDrop>                 m_drops;
    std::vector<sBeam>                       m_beams;
    std::unordered_map<const void *, sWheel> m_wheels;
    unsigned                                 m_count = 0, m_race = 0, m_random = 1;
    float                                    m_lastEnd = -1.0f, m_now = 0.0f, m_gatesAt = 0.0f;
    bool                                     m_isWanted = false, m_isRaining = false;
    float                                    m_puddles = 0.0f;
};

extern cLiquids  gLiquids;
extern cSplashes gSplashes;

#endif // LR2_SPLASHES_H
