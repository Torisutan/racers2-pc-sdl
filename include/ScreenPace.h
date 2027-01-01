#ifndef LR2_SCREENPACE_H
#define LR2_SCREENPACE_H

// When to read the keys, so that they are on the screen as soon as possible and no picture comes too late. Port only, only calculates.
//
// With vertical sync the screen takes a picture every `period`. If a picture is done within that time, none has to wait in a queue, and what is left of
// the time can pass before the keys are read. If it is not, one picture has to wait, or only every second one would be on time.
//
// A system that puts windows together itself (macOS) takes a picture at the one time and shows it at the next. Then one is always on its way, and the
// keys are read as late as the next one still is taken. Full screen it may be without that, so it is tried again from time to time.
struct cScreenPace {
    cScreenPace();
    void Start(float period);           // milliseconds, 0 = nobody knows
    // After each picture. `interval`: since the one before was on the screen, `work`: from its keys until the graphics card was done with it, which is
    // only known while none waits (else 0).
    void Count(float interval, float work);
    // Before Count, if the picture that was on the screen last was not followed by another: how long after the graphics card was done with it.
    // true = the system had held it back: no Count for it
    bool  CountHeld(float time);
    int   MostWaiting() const { return (m_numQueued > 0) + m_isHeld; }      // so many pictures may be on their way to the screen
    bool  IsQueuing() const { return m_numQueued > 0; }         // it cannot be done in time
    float GetPause() const;             // between the moment when the screen took the last picture and the keys

private:
    float m_period;
    float m_work;           // the most lately
    float m_spare;          // so much is left for what is not known
    int   m_numGood;        // since the last one that came too late
    int   m_lateness;       // grows with each late one that no pause was to blame for
    int   m_numQueued;      // for so many pictures one still waits
    int   m_patience;       // for how many the next time
    int   m_isHeld;         // the system keeps each picture until the next
    int   m_numHeld;        // so many in a row were held back
    int   m_untilTry;       // pictures until it is tried without one on its way
    int   m_tryPatience;    // how many the next time
};

#endif // LR2_SCREENPACE_H
