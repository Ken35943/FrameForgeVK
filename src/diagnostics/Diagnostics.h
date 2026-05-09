#pragma once

#include <chrono>
#include <cstdint>
#include <unordered_map>
#include <mutex>
#include <string>
#include <vector>

#include <vulkan/vulkan.h>

namespace frameforge_vk {

struct PresentStats {
    double presentFps = 0.0;
    double averageFrameMs = 0.0;
    double minFrameMs = 0.0;
    double maxFrameMs = 0.0;
    double p95FrameMs = 0.0;
    double jitterMs = 0.0;
    std::uint64_t presentCount = 0;
    std::uint64_t successCount = 0;
    std::uint64_t suboptimalCount = 0;
    std::uint64_t outOfDateCount = 0;
    std::uint64_t otherErrorCount = 0;
};

class Diagnostics {
public:
    static Diagnostics& Instance();
    ~Diagnostics();

    void Log(const std::string& message);
    void RecordPresent(
        const VkPresentInfoKHR* presentInfo,
        VkResult result,
        std::chrono::steady_clock::time_point now,
        bool summaryLog);
    PresentStats Snapshot() const;
    void WriteReport(const std::string& path = "frameforge_vk_report.json");

private:
    Diagnostics() = default;

    struct SwapchainStats {
        std::vector<double> frameTimesMs;
        std::chrono::steady_clock::time_point lastPresent{};
        std::chrono::steady_clock::time_point lastSummary{};
        std::uint64_t presentCount = 0;
        std::uint64_t successCount = 0;
        std::uint64_t suboptimalCount = 0;
        std::uint64_t outOfDateCount = 0;
        std::uint64_t otherErrorCount = 0;
    };

    static PresentStats BuildStats(const SwapchainStats& swapchain);
    static std::uint64_t SwapchainKey(VkSwapchainKHR swapchain);
    static std::string FormatSummary(std::uint64_t swapchainKey, const PresentStats& stats);

    mutable std::mutex mutex_;
    std::unordered_map<std::uint64_t, SwapchainStats> swapchains_;
    bool reportWritten_ = false;
};

} // namespace frameforge_vk
