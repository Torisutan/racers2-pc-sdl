#ifndef LR2_TIMES_H
#define LR2_TIMES_H

// Where the time goes ("/times FILE"). Not in the original. The time between the constructor and the destructor of a cTimed counts for its
// name, below that of the cTimed around it. Only for the main thread. Without the option each costs one comparison.

extern bool gTimesActive;

void Times_Start(const char *name);     // `name` has to stay: it is not copied
void Times_Stop();
void Times_Picture();                   // before each picture, outside of every cTimed: here a race begins or ends
void Times_Step(unsigned int step);     // after each step; ends the program after "/steps N" if there is no "/statehash" that does
void Times_Card(const char *name, double milliseconds);     // what the graphics card did, side by side with all else: has a table of its own
void Times_Memory(const char *name, unsigned long long used, unsigned long long taken);      // bytes on the graphics card, of which `used` hold something
// "/evenness FILE": a line for each picture of a race, with the milliseconds since the one before, and what was made meanwhile. Unlike "/times" it waits for nothing.
void Times_Made(const char *what, unsigned long long start);    // since PlatformTicks() was `start`
void Times_AtEnd(void (*function)(void *), void *data);      // Times_Write calls it, for another record. Only one, 0 = none
void Times_Write();                     // before the program is left without its destructors

class cTimed {
public:
    explicit cTimed(const char *name) : m_active(gTimesActive)
    {
        if (m_active)
            Times_Start(name);
    }
    ~cTimed()
    {
        if (m_active)
            Times_Stop();
    }
    cTimed(const cTimed &) = delete;
    cTimed &operator=(const cTimed &) = delete;

private:
    bool m_active;
};

#endif // LR2_TIMES_H
