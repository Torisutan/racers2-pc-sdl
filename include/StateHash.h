#ifndef LR2_STATEHASH_H
#define LR2_STATEHASH_H

// A hash of the game's state after every physics step, to compare two runs or two builds ("/statehash FILE").
// "/seed N" gives each track the same random numbers, also for the decoration, "/steps N" ends the game after N steps of a race, "/detail N" lists each body
// for the first N steps.

void StateHash_Step(unsigned int step);             // after the objects have moved
int  StateHash_PictureDue(char name[32]);            // before a picture is shown: 1 if it is to be saved ("/pictures 300,600")
int  StateHash_MoviePicture(int number);              // before a picture of a movie is shown: "/moviepicture N" saves number N of each;
                                                    // 1 if it is this one, which must then not be left out
int  StateHash_GetSeed(unsigned int &seed);         // 0 without "/seed"

#endif // LR2_STATEHASH_H
