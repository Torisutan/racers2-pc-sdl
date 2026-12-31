#ifndef LR2_NETDELAY_H
#define LR2_NETDELAY_H
// Port only: how many steps late the inputs are used in a network race. All computers use the inputs of a step only when they have those of everybody, so
// each player's have to be on their way early enough. As short as the network allows: the host measures the way to each player all the time and says
// with its own inputs which delay it wants. Everybody changes to it in the step after the one that used those inputs, so all do it in the same one.
#include "NetSession.h"     // NET_MOST_PLAYERS

const int          NET_LONGEST_INPUT_DELAY = 20;    // steps, of which there are 30 in a second
const unsigned int NET_NOT_HELD = 255;              // milliseconds: this long or longer

// The host's side.
class cNetDelayMeter {
public:
    void Reset(int delay);
    void Sent(unsigned int step, unsigned int now);                 // our inputs of this step
    // Player `place` had our inputs of `step` for `held` milliseconds when it sent its own, which came `now`.
    void Answered(int place, unsigned int step, unsigned int held, unsigned int now);
    void Gone(int place);
    int  Update();                                                  // once for each step: the delay that is wanted
    // The longest of the usual ways there and back in milliseconds, and the second longest, 0 if there is only one player beside the host.
    static int For(unsigned int longest, unsigned int second);

private:
    static constexpr int WAYS = 64;         // the last ones of each player, about two seconds
    static constexpr int STEPS = 64;
    struct sPlayer {
        unsigned short ways[WAYS];
        int            count, next;
        unsigned int   cameAt;          // the last answer
    };
    static unsigned int FindUsualWay(const sPlayer &player);

    sPlayer      m_players[NET_MOST_PLAYERS] = {};
    unsigned int m_steps[STEPS] = {}, m_sentAt[STEPS] = {};
    int          m_delay = 1;
    bool         m_isGrowing = false;   // it is on its way to a longer one
    int          m_calm = 0;            // steps for which less would have been enough
    int          m_patience = 90;       // steps of that before it gets less, longer each time that this was wrong
};

#endif // LR2_NETDELAY_H
