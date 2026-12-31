#ifndef LR2_NETSTEPS_H
#define LR2_NETSTEPS_H
// Port only: who decides which inputs belong to a step of a network race, and when. Described in docs/DEDICATED.md. One computer, the server or the host,
// closes a step every 30th of a second with the inputs that it has, and nobody waits for a player whose inputs are late. The others only calculate what it
// has closed, so all calculate the same. Knows neither sockets nor a clock: the time in milliseconds comes from outside and may wrap around.
#include "ControlData.h"
#include "NetSession.h"     // NET_MOST_PLAYERS

const unsigned int NET_STEPS_PER_SECOND = 30;
const unsigned int NET_COPY_AFTER = 6;      // milliseconds: each packet of a race goes out once more, soon enough to be there in time if the first one is lost

// Milliseconds from the beginning of step 0 to that of this one.
constexpr unsigned int NetStepTime(unsigned int step) { return (unsigned int)((unsigned long long)step * 1000 / NET_STEPS_PER_SECOND); }

enum eStepSource : unsigned char {
    STEP_ABSENT,        // no player, or nothing from it for too long: the computer drives
    STEP_CAME,          // the inputs came in time
    STEP_REPEATED,      // they did not: those of the step before once more, and what was pressed in inputs that came too late
    STEP_GONE           // the player has left the race: from the first such step on the computer drives, everywhere
};

struct sClosedStep {
    cControlData inputs[NET_MOST_PLAYERS];
    eStepSource  sources[NET_MOST_PLAYERS] = {};
};

// How long before its step was closed an input came, negative if after that.
struct sStepMargin {
    unsigned int step;
    int          milliseconds;
};

class cStepCloser {
public:
    static constexpr unsigned int MOST_AHEAD = 64;          // steps: inputs for later ones are not taken
    static constexpr unsigned int LONGEST_REPEAT = 30;      // steps: then the player is absent until inputs come in time again

    void Start(unsigned int now);                           // step 0 is closed at this time
    void Join(int place);                                   // counts as absent until its first inputs have come
    void Leave(int place);
    void Take(int place, unsigned int step, const cControlData &inputs, unsigned int cameAt);
    bool Close(unsigned int now, sClosedStep &closed);      // the next step if it is time for it. Call it until it says no
    unsigned int GetNextStep() const { return m_next; }
    unsigned int GetWait(unsigned int now) const;           // milliseconds until the next step is due
    bool TakeMargin(int place, sStepMargin &margin);        // the smallest since the last call; false: nothing has come

private:
    static constexpr unsigned int LONGEST_PAUSE = 100;      // milliseconds: if this computer stood still for longer, the race did too
    struct sPlayer {
        bool         isHere, hasGone, isAbsent, hasMargin;
        cControlData waiting[MOST_AHEAD];
        unsigned int came[MOST_AHEAD];                      // the step + 1 whose inputs have come at this place, also too late
        cControlData last;                                  // used in the step before
        unsigned char pressed[2];                           // in inputs that came too late
        unsigned int repeated;                              // steps in a row
        sStepMargin  margin;
    };
    unsigned int DueAt(unsigned int step) const { return m_start + NetStepTime(step); }

    sPlayer      m_players[NET_MOST_PLAYERS] = {};
    unsigned int m_start = 0, m_next = 0;
};

// The time at which something has to happen so that it is late only rarely, learned from the last times it could have: a step can be calculated when it
// has come, and inputs have to leave so early that they come before their step is closed. It moves by so little at once that nobody sees it.
class cStepTiming {
public:
    static constexpr int WAYS = 64;             // the last ones that are remembered, about two seconds
    explicit cStepTiming(int rare) : m_rare(rare) {}        // so many of them may be later
    void Reset(int guess);                      // until enough is known
    void Take(int offset, unsigned int now);    // milliseconds from the plan at which it would have been just in time; larger = later
    int  Update();                              // once for each step
    int  Get() const { return m_offset; }
    bool IsKnown() const { return m_count >= FEWEST; }

private:
    static constexpr int FEWEST = 8;
    static constexpr unsigned int TOGETHER = 16;    // milliseconds: what comes together was held up by the same thing and counts once
    static constexpr int FASTER = 4;            // milliseconds in a step that it becomes later at most
    static constexpr int PATIENCE = 90;         // steps in which earlier would have been enough, before it becomes earlier
    static constexpr int SLOWLY = 4;            // steps for each millisecond that it becomes earlier
    static constexpr int FAR_OFF = 30;          // milliseconds: if it is later than needed by more than that, then in each step a part of it,
    static constexpr int QUICKLY = 16;          // this one

    int          m_rare;
    int          m_offsets[WAYS] = {};
    int          m_count = 0, m_newest = 0, m_offset = 0, m_calm = 0;
    bool         m_isGuess = true;
    unsigned int m_cameAt = 0;
};

// The two times of a player: when a step is calculated, and when the inputs for one are sent. Between them lies its delay, which depends only on its own network.
class cStepClock {
public:
    void Reset(unsigned int now, unsigned int roundTrip);               // step 0 has come at this time
    void Closed(unsigned int step, unsigned int cameAt);                // this step has come from the one that closes them
    void Sent(unsigned int step, unsigned int now);                     // our inputs for this step
    void Answered(const sStepMargin &margin, unsigned int cameAt);      // how early they were there
    void Update();                                                      // once for each step
    unsigned int PlayAt(unsigned int step) const { return m_start + NetStepTime(step) + (unsigned int)m_play.Get(); }
    unsigned int SendAt(unsigned int step) const { return m_start + NetStepTime(step) - (unsigned int)(m_send.Get() + SPARE); }
    bool IsKnown() const { return m_play.IsKnown() && m_send.IsKnown(); }
    int  GetDelay() const { return m_play.Get() + m_send.Get() + SPARE; }       // milliseconds from the inputs to their step

private:
    static constexpr int SPARE = 8;             // milliseconds earlier than the network needs, more than NET_COPY_AFTER
    static constexpr unsigned int STEPS = 128;

    // A step that is late stops our picture. An input that is late costs little: the last one counts once more, and no press is lost. But each millisecond
    // of the delay is felt all the time.
    cStepTiming  m_play{ 2 }, m_send{ 5 };
    unsigned int m_start = 0;
    unsigned int m_sent[STEPS] = {}, m_sentAt[STEPS] = {};              // the step + 1
};

#endif // LR2_NETSTEPS_H
