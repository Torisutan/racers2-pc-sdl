#ifndef LR2_VULKANPIPELINES_H
#define LR2_VULKANPIPELINES_H

// How something is drawn with Vulkan: a pipeline holds the shaders and most of sDrawState, and each combination that is used gets its own.
// Port only.
#include "ShaderRenderer.h"
#include "VulkanDevice.h"
#include <vector>

enum eVulkanShader { VULKAN_FLAT, VULKAN_FLAT_HOLES };      // HOLES: what is more transparent than the least alpha is left out

struct cVulkanPipelines {
    explicit cVulkanPipelines(cVulkanDevice &device);
    int  Start(VkRenderPass pass);          // 0 = failed
    void Stop();                            // nothing may be in use by the graphics card any more

    // Everything in `state` but the depth bias and the stencil value: those are set while drawing. VK_NULL_HANDLE = failed
    VkPipeline Get(eVulkanShader shader, const sDrawState &state);

    struct sFlatValues {                    // the push constants of the shader
        float transform[4][4];
        float leastAlpha;
    };
    VkDescriptorSetLayout m_textureSet;     // one texture with its sampler, for the shader for pixels
    VkPipelineLayout      m_flatLayout;

private:
    struct sPipeline {
        eVulkanShader shader;
        sDrawState    state;
        VkPipeline    pipeline;
    };
    VkPipeline     Make(eVulkanShader shader, const sDrawState &state);
    VkShaderModule MakeShader(const uint32_t *code, size_t size);

    cVulkanDevice         &m_device;
    VkRenderPass           m_pass;
    VkShaderModule         m_flatVertex, m_flatFragment;
    std::vector<sPipeline> m_pipelines;
};

#endif // LR2_VULKANPIPELINES_H
