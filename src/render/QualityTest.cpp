// QualityTest.cpp -- see QualityTest.h. Port only.
#include "QualityTest.h"
#include "CmdLine.h"
#include "GameControl.h"
#include "Log.h"

static const float MOST_TIME = 16.7f;           // milliseconds for a picture: 60 in a second

// How long each level would take on this graphics card, as the parts of the picture cost nearly the same compared to each other on all of them (RASTER.md E3).
int TestQuality(const unsigned (&card)[4], int most, float testToLow, const std::function<float()> &measure)
{
    const int asks = CmdLine_HasArg("/speedtest");
    const int isTest = CmdLine_HasArg("/fast") || CmdLine_HasArg("/between") || CmdLine_HasArg("/statehash") || CmdLine_HasArg("/pictures") || CmdLine_HasArg("/times");
    if (isTest && !asks)
        return 0;
    unsigned about = 1;                 // another number here makes everybody ask again
    for (const unsigned part : card)
        about = about * 16777619u + part;
    const int thisCard = (int)(about & 0x7fffffffu);
    int quality, forCard;
    if (!asks && cGameManager::ReadSetting("Rendering", "TestedFor", &forCard) && forCard == thisCard &&
        cGameManager::ReadSetting("Rendering", "TestedQuality", &quality) && quality >= QUALITY_LOW && quality <= QUALITY_HIGHEST)
        return quality;
    const float time = measure();
    if (time <= 0.0f)
        return 0;
    static const float costs[QUALITY_HIGHEST] = { 1.0f, 1.55f, 2.75f, 4.2f };       // compared to low
    quality = QUALITY_LOW;
    for (int i = QUALITY_MIDDLE; i <= most; i++)
        if (time * testToLow * costs[i - 1] <= MOST_TIME)
            quality = i;
    Log("The graphics card needs %.2f ms for the test at %u x %u, so the quality is %d of 4", (double)time, card[2], card[3], quality);
    if (!isTest) {
        cGameManager::WriteSetting("Rendering", "TestedQuality", quality);
        cGameManager::WriteSetting("Rendering", "TestedFor", thisCard);
    }
    return quality;
}
