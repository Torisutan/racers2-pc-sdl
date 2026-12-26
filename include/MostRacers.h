// MostRacers.h -- how many cars a race can have. Port only: retail has an 8 in each of these lists.
//
// The players of a network game are another number, NET_MOST_PLAYERS. The computer drives the rest.
#ifndef LR2_MOSTRACERS_H
#define LR2_MOSTRACERS_H

const int MOST_RACERS = 16;
const int MORE_RACERS = MOST_RACERS - 8;    // than in the original, for the checks of sizes and for lists that go on behind the original ones
static_assert(MORE_RACERS >= 0, "the demo races have 8 cars");

#endif // LR2_MOSTRACERS_H
