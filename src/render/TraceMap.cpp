// Port only: see TraceMap.h
#include "TraceMap.h"
#include <algorithm>
#include <cmath>
#include <cstring>

static const float TREAD = 0.42f;            // from one bar to the next

static int Wrap(int block) { return block & (cTraceMap::BLOCKS - 1); }
// std::floor is a call on processors without SSE 4.1, and this is asked for each line.
static int RoundDown(float a) { const int whole = (int)a; return whole - ((float)whole > a); }
static int FindTexel(float place) { return RoundDown(place / cTraceMap::TEXEL); }
static int FindBlock(float place) { return RoundDown(place / (cTraceMap::TEXEL * (float)cTraceMap::BLOCK)); }

cTraceMap::cTraceMap() : m_pixels((size_t)SIZE * SIZE * 4), m_changed(), m_fresh(), m_isKnown(false), m_firstX(0), m_firstZ(0), m_race(0), m_end(0), m_open(), m_openNow() {}

void cTraceMap::ForgetChanges() { memset(m_changed, 0, sizeof(m_changed)); }

void cTraceMap::Draw(const sTrace &piece, bool onlyFresh)
{
    const float wide = std::max(piece.width, TEXEL * 2.0f), x = piece.to.x - piece.from.x, z = piece.to.z - piece.from.z;
    const float length = std::sqrt(x * x + z * z), length2 = std::max(x * x + z * z, 1.0e-6f);
    const int left = FindTexel(std::min(piece.from.x, piece.to.x) - wide), right = FindTexel(std::max(piece.from.x, piece.to.x) + wide);
    const int top = FindTexel(std::min(piece.from.z, piece.to.z) - wide), bottom = FindTexel(std::max(piece.from.z, piece.to.z) + wide);
    const int firstColumn = std::max(FindBlock((float)left * TEXEL) - 1, m_firstX), firstRow = std::max(FindBlock((float)top * TEXEL) - 1, m_firstZ);
    const unsigned char slip = (unsigned char)std::clamp(piece.slip * 16.0f, 0.0f, 255.0f);
    const float perLength2 = 1.0f / length2, perWide = 255.0f / wide;
    for (int row = firstRow; row < m_firstZ + BLOCKS && row * BLOCK <= bottom; row++) {
        for (int column = firstColumn; column < m_firstX + BLOCKS && column * BLOCK <= right; column++) {
            if (onlyFresh && !m_fresh[Wrap(row)][Wrap(column)])
                continue;
            bool isDrawn = false;
            for (int v = std::max(row * BLOCK, top); v <= std::min(row * BLOCK + BLOCK - 1, bottom); v++) {
                unsigned char *const line = &m_pixels[(size_t)(v & (SIZE - 1)) * SIZE * 4];
                const float awayZ = ((float)v + 0.5f) * TEXEL - piece.from.z;
                // Most of the rectangle around a slanting piece is too far from it: only what lies between its two edges is looked at.
                int first = std::max(column * BLOCK, left), last = std::min(column * BLOCK + BLOCK - 1, right);
                if (std::fabs(z) > length * 0.01f) {
                    const float middle = piece.from.x + x * awayZ / z, half = wide * length / std::fabs(z) + TEXEL;
                    first = std::max(first, FindTexel(middle - half));
                    last = std::min(last, FindTexel(middle + half));
                }
                // First the distances of them all, without a branch, so that compilers do several at once.
                const int count = last - first + 1;
                const float firstX = ((float)first + 0.5f) * TEXEL - piece.from.x, acrossZ = awayZ * z;
                float parts[BLOCK], nears[BLOCK];
                for (int i = 0; i < count; i++) {
                    const float awayX = firstX + (float)i * TEXEL;
                    float part = (awayX * x + acrossZ) * perLength2;
                    part = part > 0.0f ? part : 0.0f;
                    part = part < 1.0f ? part : 1.0f;
                    const float offX = awayX - x * part, offZ = awayZ - z * part;
                    parts[i] = part;
                    nears[i] = 255.5f - std::sqrt(offX * offX + offZ * offZ) * perWide;
                }
                unsigned char *texel = line + (first & (SIZE - 1)) * 4;         // a block does not go round
                for (int i = 0; i < count; i++, texel += 4) {
                    const int near_ = (int)nears[i];
                    if (near_ > texel[3]) {
                        // Bars across the tyre, those of its two halves beside each other's gaps
                        const float awayX = firstX + (float)i * TEXEL;
                        const float way = (piece.start + length * parts[i]) * (1.0f / TREAD) + (x * awayZ - z * awayX > 0.0f ? 0.5f : 0.0f);
                        texel[1] = way - (float)(int)way < 0.45f ? 255 : 0;
                        texel[3] = (unsigned char)near_;
                        isDrawn = true;
                    }
                    if (near_ > 100 && slip > texel[0]) {
                        texel[0] = slip;
                        isDrawn = true;
                    }
                }
            }
            if (isDrawn)
                m_changed[Wrap(row)][Wrap(column)] = true;
        }
    }
}

// Of a piece that was open at the last call only what has come to it since. How much the wheel slid stays as it was for the rest.
void cTraceMap::DrawAdded(const sTrace &piece, bool hasFresh)
{
    for (const sTrace &before : m_open) {
        if (before.from.x != piece.from.x || before.from.z != piece.from.z || before.start != piece.start)
            continue;
        if (hasFresh)
            Draw(piece, true);
        if (before.to.x == piece.to.x && before.to.z == piece.to.z)
            return;
        const float x = before.to.x - piece.from.x, z = before.to.z - piece.from.z;
        sTrace added = piece;
        added.from = before.to;
        added.start += std::sqrt(x * x + z * z);
        Draw(added, false);
        return;
    }
    Draw(piece, false);
}

void cTraceMap::Follow(const cGroundTraces &traces, float x, float z)
{
    const int firstX = FindBlock(x) - BLOCKS / 2, firstZ = FindBlock(z) - BLOCKS / 2;
    const bool isOther = !m_isKnown || m_race != traces.GetRace() || traces.GetEnd() < m_end;
    bool hasFresh = false;
    int freshLeft = firstX + BLOCKS, freshRight = firstX, freshTop = firstZ + BLOCKS, freshBottom = firstZ;       // the blocks around all that is fresh
    if (isOther || firstX != m_firstX || firstZ != m_firstZ) {
        for (int row = firstZ; row < firstZ + BLOCKS; row++)
            for (int column = firstX; column < firstX + BLOCKS; column++) {
                bool &isFresh = m_fresh[Wrap(row)][Wrap(column)];
                isFresh = isOther || row < m_firstZ || row >= m_firstZ + BLOCKS || column < m_firstX || column >= m_firstX + BLOCKS;
                if (!isFresh)
                    continue;
                hasFresh = true;
                freshLeft = std::min(freshLeft, column);
                freshRight = std::max(freshRight, column + 1);
                freshTop = std::min(freshTop, row);
                freshBottom = std::max(freshBottom, row + 1);
                for (int v = 0; v < BLOCK; v++)
                    memset(&m_pixels[((size_t)(Wrap(row) * BLOCK + v) * SIZE + (size_t)(Wrap(column) * BLOCK)) * 4], 0, BLOCK * 4);
                m_changed[Wrap(row)][Wrap(column)] = true;
            }
        m_firstX = firstX;
        m_firstZ = firstZ;
    }
    const unsigned known = isOther ? traces.GetEnd() : std::max(m_end, traces.GetBegin());
    if (hasFresh) {
        const float WIDE = TEXEL * (float)BLOCK;
        const float left = (float)freshLeft * WIDE, right = (float)freshRight * WIDE, top = (float)freshTop * WIDE, bottom = (float)freshBottom * WIDE;
        for (unsigned i = traces.GetBegin(); i < known; i++) {
            const sTrace &piece = traces.Get(i);
            const float wide = piece.width + TEXEL * 3.0f;
            if (std::max(piece.from.x, piece.to.x) + wide > left && std::min(piece.from.x, piece.to.x) - wide < right &&
                std::max(piece.from.z, piece.to.z) + wide > top && std::min(piece.from.z, piece.to.z) - wide < bottom)
                Draw(piece, true);
        }
    }
    if (isOther)
        m_open.clear();
    for (unsigned i = known; i < traces.GetEnd(); i++)          // they were open at the last call, or are new
        DrawAdded(traces.Get(i), hasFresh);
    traces.GetOpen(m_openNow);
    for (const sTrace &piece : m_openNow)
        DrawAdded(piece, hasFresh);
    m_open.swap(m_openNow);
    m_isKnown = true;
    m_race = traces.GetRace();
    m_end = traces.GetEnd();
}
