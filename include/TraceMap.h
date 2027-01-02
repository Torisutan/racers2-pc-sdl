#ifndef LR2_TRACEMAP_H
#define LR2_TRACEMAP_H

// The ruts around a place as a picture from above, for the ground's shader. Port only.
// It goes round and round: the place x, z is always at the texel x / TEXEL, z / TEXEL modulo SIZE, wherever the middle is. So only what is new has to
// be drawn and sent to the graphics card.
#include "GroundTraces.h"

struct cTraceMap {
    enum { SIZE = 1024, BLOCK = 64, BLOCKS = SIZE / BLOCK };
    static constexpr float TEXEL = 0.06f;

    cTraceMap();
    void Follow(const cGroundTraces &traces, float x, float z);         // draws what has changed since the last call
    // Four bytes for each texel. The last is how near it is to the middle of a wheel's way: 255 there, 128 at the edge of the tyre, 0 a whole width away.
    // The first is how much the wheel slid, the second the pattern of its tread: 255 where that leaves the ground higher.
    const unsigned char *GetPixels() const { return m_pixels.data(); }
    bool HasChanged(int column, int row) const { return m_changed[row][column]; }        // a block of BLOCK * BLOCK texels
    void ForgetChanges();
    // How much of it can be relied on: from the middle so far each way
    static constexpr float GetReach() { return TEXEL * (float)(SIZE / 2 - BLOCK); }

private:
    void Draw(const sTrace &piece, bool onlyFresh);
    void DrawAdded(const sTrace &piece, bool hasFresh);

    std::vector<unsigned char> m_pixels;
    bool     m_changed[BLOCKS][BLOCKS], m_fresh[BLOCKS][BLOCKS];        // fresh: has just come into view
    bool     m_isKnown;
    int      m_firstX, m_firstZ;        // the first block it shows
    unsigned m_race, m_end;             // of the traces it has drawn
    std::vector<sTrace> m_open, m_openNow;      // as they were at the last call, and as they are
};

#endif // LR2_TRACEMAP_H
