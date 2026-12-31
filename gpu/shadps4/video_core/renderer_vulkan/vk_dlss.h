// SPDX-License-Identifier: GPL-2.0-or-later
// Optional native Linux NGX backend. NVIDIA's SDK stays outside the source tree.
#pragma once

#include <vulkan/vulkan.h>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Vulkan {

class DlssUpscaler {
public:
    struct Image {
        VkImage image;
        VkImageView view;
        VkFormat format;
        uint32_t width, height;
        VkImageAspectFlags aspect = VK_IMAGE_ASPECT_COLOR_BIT;
    };
    struct Frame {
        Image color, depth, motion, output;
        uint32_t width, height;
        int preset;
        bool hdr, reset;
        float jitter_x, jitter_y;
        float frame_ms;
    };

    DlssUpscaler(VkInstance instance, VkPhysicalDevice physical, VkDevice device,
                 PFN_vkGetInstanceProcAddr gipa, PFN_vkGetDeviceProcAddr gdpa);
    ~DlssUpscaler();
    bool Available() const;
    const char* Problem() const;
    // The caller waits for GPU completion before resetting/changing dimensions or destruction.
    void Reset();
    // Called with an open command buffer and all images in GENERAL layout, with prior writes
    // made visible to compute. Motion is previous-current, in render pixels, without jitter.
    bool Record(VkCommandBuffer command, const Frame& frame);

    static std::vector<std::string> InstanceExtensions();
    static std::vector<std::string> DeviceExtensions(VkInstance instance,
                                                   VkPhysicalDevice physical);

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace Vulkan
