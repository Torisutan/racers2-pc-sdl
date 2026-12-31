// SpeedTest.cpp -- see SpeedTest.h. Port only.
#include "SpeedTest.h"
#include "PlatformTime.h"
#include "VulkanGraph.h"
#include "VulkanScreenPass.h"
#include "shaders/PassShaders.h"
#include <algorithm>
#include <vector>

// By the clock and not by the times of the chip, which not every one has. A chip that rests runs slowly, so the first half does not count.
static float Measure(cVulkanScreen &window, cVulkanGraph &graph)
{
    enum { FEWEST = 6, MOST = 400 };
    const float second = (float)PlatformTicksPerSecond();
    std::vector<float> times;
    float all = 0.0f;
    while (times.size() < MOST && (all < 0.25f || times.size() < FEWEST)) {
        const VkCommandBuffer commands = window.Commands();
        if (commands == VK_NULL_HANDLE)
            return 0.0f;
        const unsigned long long start = PlatformTicks();
        graph.Run(commands);
        if (!window.Finish())
            return 0.0f;
        times.push_back((float)(PlatformTicks() - start) / second);
        all += times.back();
    }
    times.erase(times.begin(), times.begin() + (std::ptrdiff_t)(times.size() / 2));
    const auto middle = times.begin() + (std::ptrdiff_t)(times.size() / 2);
    std::nth_element(times.begin(), middle, times.end());
    return *middle * 1000.0f;
}

float MeasureSpeed(cVulkanDevice &device, cVulkanScreen &window, cVulkanTextures &textures, int width, int height)
{
    enum { TURNS = 4 };
    const VkFormat format = VK_FORMAT_R16G16B16A16_SFLOAT;
    cVulkanGraph graph(device);
    cVulkanScreenPass work(device);
    int places[2] = { -1, -1 };
    const int none = -1;
    const int images[2] = { graph.AddImage("Speed 1", format, width, height), graph.AddImage("Speed 2", format, width, height) };
    const VkRect2D area = { { 0, 0 }, { (uint32_t)width, (uint32_t)height } };
    for (int i = 0; i <= TURNS; i++) {
        const int to = i & 1;
        std::vector<cVulkanGraph::sUse> uses = { { images[to], GRAPH_COLOUR } };
        if (i > 0)
            uses.push_back({ images[1 - to], GRAPH_SAMPLED });
        graph.AddPass("Speed", uses, [&, i, to](VkCommandBuffer commands) {
            work.Draw(commands, graph.GetView(images[to]), width, height, textures.m_set, { { area, i > 0 ? &places[1 - to] : &none } });
        });
    }
    float time = 0.0f;
    if (work.Start(sSpeedFragmentCode, sizeof(sSpeedFragmentCode), textures.m_layout, sizeof(int), format) && graph.Make()) {
        for (int i = 0; i < 2; i++)
            places[i] = textures.AddView(graph.GetView(images[i]));
        if (places[0] >= 0 && places[1] >= 0)
            time = Measure(window, graph);
        for (const int place : places)
            textures.RemoveView(place);
    }
    device.WaitIdle();
    work.Stop();
    graph.Stop();
    return time;
}
