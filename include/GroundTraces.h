#ifndef LR2_GROUNDTRACES_H
#define LR2_GROUNDTRACES_H

// Where wheels have rolled over the ground, for the ruts of the modern renderer. Port only, and only looked at: the race never reads it.
#include "Maths.h"
#include <unordered_map>
#include <vector>

struct sTrace {
    Vector from, to;
    float  width;
    float  start;       // the way the wheel has gone before it, for the pattern of the tread
    float  slip;        // the most along it: how fast the tyre slid over the ground
    bool   isJoined;    // it goes on where the piece before of this wheel ended
};

struct cGroundTraces {
    enum { MAX_PIECES = 32768 };                    // the oldest make room for new ones

    cGroundTraces() : m_count(0), m_race(0), m_isWanted(false) {}
    void SetWanted(bool isWanted);                  // false forgets everything
    bool IsWanted() const { return m_isWanted; }
    void Reset();
    // Each step for each wheel on the ground. `wheel` only tells them apart.
    void Roll(const void *wheel, const Vector &at, float width, float slip);
    void Lift(const void *wheel);                   // it has left the ground

    // Pieces are numbered from 0 on, so who remembers GetEnd finds what is new since. Those before GetBegin are gone.
    unsigned GetRace() const { return m_race; }             // another one: everything known of them is void
    unsigned GetBegin() const { return m_count > MAX_PIECES ? m_count - MAX_PIECES : 0; }
    unsigned GetEnd() const { return m_count; }
    const sTrace &Get(unsigned number) const { return m_pieces[number % MAX_PIECES]; }
    void GetOpen(std::vector<sTrace> &pieces) const;        // those that still grow, up to where the wheels are now

private:
    struct sWheel {
        sTrace open;
        Vector way;         // its first direction, length 1
        bool   hasWay;
    };
    void Close(sWheel &wheel);

    std::vector<sTrace>                      m_pieces;
    unsigned                                 m_count, m_race;
    std::unordered_map<const void *, sWheel> m_wheels;
    bool                                     m_isWanted;
};

extern cGroundTraces gGroundTraces;

#endif // LR2_GROUNDTRACES_H
