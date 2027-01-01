// QualityTest.h -- "Quality: automatic": which level suits this graphics card? For Vulkan and Metal. Port only.
#ifndef LR2_QUALITYTEST_H
#define LR2_QUALITYTEST_H

#include <functional>

enum { QUALITY_LOW = 1, QUALITY_MIDDLE, QUALITY_HIGH, QUALITY_HIGHEST };       // as in OPTION_QUALITY

// `card`: numbers that say which graphics card and picture it is. `most`: the highest level that it can have. `testToLow`: milliseconds of the low level for each that
// `measure` returns for a fixed piece of work (speed.frag), which is less than 0.5 s long and returns 0 if it failed.
// It is asked once and kept in settings.ini. Returns 0 if nothing is known, as in tests, whose pictures must not depend on the clock; "/speedtest" asks there as well, and again.
int TestQuality(const unsigned (&card)[4], int most, float testToLow, const std::function<float()> &measure);

#endif // LR2_QUALITYTEST_H
