#ifndef LR2_TIMERBARS_H
#define LR2_TIMERBARS_H

// Timer bars.cpp -- the profiling time bars. PS2 compiland "Timer bars.cpp": TimeBar_Start 0x002fdca0,
// cTimeBar::SetScale(float) 0x002fde60 (inlined on PC), cTimeBar::cTimeBar() 0x002fe100, TimeBar_Stop 0x002fe460.
#include "String24.h"

struct cOverlay;
struct cTextString;
struct cFont;
struct sFileName;

// One bar: its name, when it was started, how long it ran, and the overlay and text it is drawn with.
// Member names [inferred]; offsets from TimeBar_Start / TimeBar_Stop and the constructor.
struct sTimeBarHandle {
    String24      name;           // +0x00
    unsigned int  startSeconds;   // +0x18  cTimer::GetTimeInMicroSeconds
    unsigned int  startMicros;    // +0x1c
    float         length;         // +0x20  share of the screen width
    int           running;        // +0x24
    int           inUse;          // +0x28
    cOverlay     *overlay;        // +0x2c
    cTextString  *text;           // +0x30

    sTimeBarHandle() : inUse(0) {}
};

enum { MAX_TIME_BARS = 10, MAX_TIME_BAR_MARKS = 20 };   // [inferred]

struct cTimeBar {
    sTimeBarHandle bars[MAX_TIME_BARS];          // +0x000
    float          timeScale;                    // +0x208  milliseconds across the whole width [inferred]
    cFont         *font;                         // +0x20c  [inferred]
    cOverlay      *marks[MAX_TIME_BAR_MARKS];    // +0x210  60 Hz, 120 Hz, then 240 Hz marks [inferred]

    cTimeBar();                                  // 0x004e74c0
    ~cTimeBar() {}
    void SetScale(float scale);
};

sTimeBarHandle *TimeBar_Start(const String24 &name);   // 0x004e71c0 (PS2 0x002fdca0)
void TimeBar_Stop(sTimeBarHandle *handle);             // 0x004e77f0 (PS2 0x002fe460)

// The application's answer to "are the bars on, how much time do they show, in which font" (Load World.cpp).
void TimeBar_UserFunc_SetParams(float &scale, int &flag, sFileName &font);   // 0x0049adc0

#endif // LR2_TIMERBARS_H
