#pragma once

#include <vulkan/vulkan.h>

namespace frameforge_vk {

class PresentTracker {
public:
    static void BeforePresent(VkQueue queue, const VkPresentInfoKHR* presentInfo, bool perFrameLog);
    static void AfterPresent(
        VkQueue queue,
        const VkPresentInfoKHR* presentInfo,
        VkResult result,
        bool summaryLog,
        bool perFrameLog);
};

} // namespace frameforge_vk
