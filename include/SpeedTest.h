// SpeedTest.h -- how fast is this graphics card? For the level that the modern renderer takes by itself. Port only.
#ifndef LR2_SPEEDTEST_H
#define LR2_SPEEDTEST_H

#include "VulkanDevice.h"
#include "VulkanScreen.h"
#include "VulkanTextures.h"

// Milliseconds that a fixed piece of work takes for a picture of this size (speed.frag). Needs about a quarter of a second, between two pictures. 0 = failed
float MeasureSpeed(cVulkanDevice &device, cVulkanScreen &window, cVulkanTextures &textures, int width, int height);

#endif // LR2_SPEEDTEST_H
