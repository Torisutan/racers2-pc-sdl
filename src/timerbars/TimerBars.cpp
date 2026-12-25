// Timer bars.cpp -- the profiling time bars: up to ten named bars, each as long as the time between its
// TimeBar_Start and TimeBar_Stop, over marks at 60, 120 and 240 Hz. PS2 twin Timer bars.cpp.

#include "TimerBars.h"
#include "MathsConstants.h"
#include "File.h"        // sFileName
#include "Fonts.h"
#include "Overlay.h"
#include "Timing.h"

// Where the bars sit on the screen, and the time marks in milliseconds. Names [inferred].
static const float TimeBarTop = 0.25f;                    // 0x00536ccc
static const float TimeBarSpacing = 0.07f;                // 0x00536cd0
static const float TimeBarLeft = 0.05f;                   // 0x00536cd4
static const float TimeBarRight = 0.95f;                  // 0x00536cd8
static const float TimeBarHalf120Hz = 1000.0f / 240.0f;   // 0x00536cdc
static const float TimeBar120Hz = 1000.0f / 120.0f;       // 0x00536ce0
static const float TimeBar60Hz = 1000.0f / 60.0f;         // 0x00536ce4

// cTimeBar::SetScale(float)  (PS2 0x002fde60, inlined on PC) -- set the time shown across the screen and move the
// marks to match.
inline void cTimeBar::SetScale(float scale)
{
    timeScale = scale;
    int i;
    for (i = 0; i < 4; i++) {
        marks[i]->SetPosition(sPoint((float)i * TimeBar60Hz / timeScale * (TimeBarRight - TimeBarLeft) + TimeBarLeft, TimeBarTop));
        marks[i]->SetSize(sPoint(0.01f, 0.02f));
    }
    for (i = 0; i < 4; i++) {
        marks[4 + i]->SetPosition(sPoint(((float)i * TimeBar60Hz + TimeBar120Hz) / timeScale * (TimeBarRight - TimeBarLeft) + TimeBarLeft, TimeBarTop));
        marks[4 + i]->SetSize(sPoint(0.005f, 0.02f));
    }
    for (i = 0; i < 4; i++) {
        float time60 = (float)i * TimeBar60Hz;
        for (int j = 0; j < 2; j++) {
            float time120 = time60 + (float)j * TimeBar120Hz;
            marks[8 + i * 2 + j]->SetPosition(sPoint((time120 + TimeBarHalf120Hz) / timeScale * (TimeBarRight - TimeBarLeft) + TimeBarLeft, TimeBarTop));
            marks[8 + i * 2 + j]->SetSize(sPoint(0.005f, 0.01f));
        }
    }
}

// The one set of bars, made on first use; 0 when the application switches them off. Name [inferred].
static inline cTimeBar *GetTimeBar()
{
    float scale;
    int enabled;
    sFileName fontName;
    TimeBar_UserFunc_SetParams(scale, enabled, fontName);
    if (enabled == 0)
        return 0;

    static cTimeBar timeBar;   // 0x007025a0
    timeBar.SetScale(scale);
    return &timeBar;
}

// TimeBar_Start(const String24&)  (0x004e71c0, PS2 0x002fdca0) -- start the named bar, taking a free one the first
// time the name is seen.
sTimeBarHandle *TimeBar_Start(const String24 &name)
{
    cTimeBar *timeBar = GetTimeBar();
    if (timeBar != 0) {
        sTimeBarHandle *handle = 0;
        for (int i = 0; i < MAX_TIME_BARS; i++) {
            if (timeBar->bars[i].inUse != 0 && timeBar->bars[i].name == name) {
                handle = &timeBar->bars[i];
                break;
            }
        }
        if (handle == 0) {
            for (int j = 0; j < MAX_TIME_BARS; j++) {
                if (timeBar->bars[j].inUse == 0) {
                    handle = &timeBar->bars[j];
                    handle->inUse = 1;
                    handle->name = name;
                    break;
                }
            }
        }
        if (handle->text != 0)
            handle->text->SetText((const unsigned char *)handle->name.d, 0, 0.0f);
        gpTimer()->GetTimeInMicroSeconds(&handle->startSeconds, &handle->startMicros);
        handle->running = 1;
        return handle;
    }
    return 0;
}

// cTimeBar::cTimeBar()  (0x004e74c0, PS2 0x002fe100) -- load the small print font and make the overlays and texts.
cTimeBar::cTimeBar()
{
    float scale;
    int enabled;
    sFileName fontName;
    TimeBar_UserFunc_SetParams(scale, enabled, fontName);

    cFont *smallFont = new cFont(0x62, fontName.name, 0, 0x2e, 0);
    font = smallFont;
    smallFont->scaleX = 0.3f * (1.0f / 640.0f);
    smallFont->scaleY = 0.3f * (1.0f / 480.0f);

    sOverlayProps props;
    props.texture.m_handle = -1;
    props.colour = cBGRA(0x80, 0x80, 0xff, 0x10);
    props.i44 = 2;

    sTextStringProps textProps;
    textProps.font = font;

    float y = TimeBarTop + 0.05f;
    sPoint textPosition;
    textPosition.x = 0.05f;
    int i;
    for (i = 0; i < MAX_TIME_BARS; i++) {
        bars[i].overlay = gOverlayManager.GetOverlay(props);
        bars[i].overlay->SetVisibility(0);
        bars[i].overlay->SetPosition(sPoint(TimeBarLeft, y));
        bars[i].overlay->SetSize(sPoint(0.0f, TimeBarSpacing * 0.5f));
        textPosition.y = y - TimeBarSpacing * 0.5f;
        textProps.position = textPosition;
        bars[i].text = gOverlayManager.GetTextString(textProps, -1);
        y += TimeBarSpacing;
    }

    scale = 1000.0f / 30.0f;   // not read again, in retail too (0x004e776d)
    for (i = 0; i < MAX_TIME_BAR_MARKS; i++) {
        marks[i] = gOverlayManager.GetOverlay(props);
        marks[i]->SetVisibility(1);
        marks[i]->SetPosition(sPoint(0.0f, TimeBarTop));
        marks[i]->SetSize(sPoint(0.01f, 0.01f));
    }
}

// TimeBar_Stop(sTimeBarHandle*)  (0x004e77f0, PS2 0x002fe460) -- stop a bar and show how long it ran.
void TimeBar_Stop(sTimeBarHandle *handle)
{
    cTimeBar *timeBar = GetTimeBar();
    if (timeBar != 0) {
        unsigned int seconds, micros;
        gpTimer()->GetTimeInMicroSeconds(&seconds, &micros);
        int elapsed = (int)((seconds - handle->startSeconds) * 1000000 - handle->startMicros + micros);
        handle->length = (float)elapsed / (timeBar->timeScale * 1000.0f);
        handle->length *= TimeBarRight - TimeBarLeft;
        handle->running = 0;
        handle->overlay->SetSize(sPoint(handle->length, TimeBarSpacing * 0.5f));
        handle->overlay->SetVisibility(1);
    }
}
