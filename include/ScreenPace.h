#ifndef LR2_SCREENPACE_H
#define LR2_SCREENPACE_H

// When to read the keys, so that they are on the screen as soon as possible and no picture comes too late. Port only, only calculates.
//
// With vertical sync the screen takes a picture every `period`. If a picture is done within that time, none has to wait in a queue, and what is left of
// the time can pass before the keys are read. If it is not, one picture has to wait, or only every second one would be on time.
struct cScreenPace {
    cScreenPace();
    void Start(float period);           // milliseconds, 0 = nobody knows
    // After each picture. `interval`: since the one before was on the screen, `work`: from its keys until the graphics card was done with it, which is
    // only known while none waits (else 0).
    void Count(float interval, float work);
    int   MostWaiting() const { return m_numQueued > 0; }       // so many pictures may wait for the screen
    float GetPause() const;             // between the moment when the screen took the last picture and the keys

private:
    float m_period;
    float m_work;           // the most lately
    float m_spare;          // so much is left for what is not known
    int   m_numGood;        // since the last one that came too late
    int   m_lateness;       // grows with each late one that no pause was to blame for
    int   m_numQueued;      // for so many pictures one still waits
    int   m_patience;       // for how many the next time
};

#endif // LR2_SCREENPACE_H
