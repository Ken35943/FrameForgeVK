#include "pipeline/PresentTracker.h"

#include "diagnostics/Diagnostics.h"

#include <chrono>
#include <sstream>

namespace frameforge_vk {

void PresentTracker::BeforePresent(VkQueue, const VkPresentInfoKHR* presentInfo, bool perFrameLog)
{
    if (!perFrameLog || presentInfo == nullptr) {
        return;
    }

    std::ostringstream stream;
    stream << "vkQueuePresentKHR: swapchains=" << presentInfo->swapchainCount;
    Diagnostics::Instance().Log(stream.str());
}

void PresentTracker::AfterPresent(
    VkQueue,
    const VkPresentInfoKHR* presentInfo,
    VkResult result,
    bool summaryLog,
    bool perFrameLog)
{
    Diagnostics::Instance().RecordPresent(
        presentInfo,
        result,
        std::chrono::steady_clock::now(),
        summaryLog);
    if (!perFrameLog) {
        return;
    }

    const auto stats = Diagnostics::Instance().Snapshot();

    std::ostringstream stream;
    stream << "vkQueuePresentKHR result=" << result
           << " fps=" << stats.presentFps
           << " avg_ms=" << stats.averageFrameMs
           << " jitter_ms=" << stats.jitterMs
           << " count=" << stats.presentCount;
    Diagnostics::Instance().Log(stream.str());
}

} // namespace frameforge_vk
