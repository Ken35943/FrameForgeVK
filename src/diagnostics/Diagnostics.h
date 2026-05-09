#pragma once

#include <chrono>
#include <cstdint>
#include <unordered_map>
#include <mutex>
#include <string>
#include <vector>

#include <vulkan/vulkan.h>

#include "config/Config.h"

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

struct PhysicalDeviceMetadata {
    std::string name;
    uint32_t vendorId = 0;
    uint32_t deviceId = 0;
    VkPhysicalDeviceType deviceType = VK_PHYSICAL_DEVICE_TYPE_OTHER;
    uint32_t apiVersion = VK_API_VERSION_1_0;
};

struct SwapchainMetadata {
    uint32_t minImageCount = 0;
    VkFormat imageFormat = VK_FORMAT_UNDEFINED;
    VkColorSpaceKHR colorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
    VkExtent2D extent{};
    VkPresentModeKHR presentMode = VK_PRESENT_MODE_FIFO_KHR;
};

class Diagnostics {
public:
    static Diagnostics& Instance();
    ~Diagnostics();

    void Configure(const Config& config, uint32_t vulkanApiVersion);
    void Log(const std::string& message);
    void RecordPresent(
        const VkPresentInfoKHR* presentInfo,
        VkResult result,
        std::chrono::steady_clock::time_point now,
        bool summaryLog);
    void RecordPhysicalDevice(const VkPhysicalDeviceProperties& properties);
    void RecordSwapchain(VkSwapchainKHR swapchain, const VkSwapchainCreateInfoKHR& createInfo);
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
    static std::string CurrentTimestamp();
    static std::string VersionString(uint32_t version);
    static std::string DeviceTypeString(VkPhysicalDeviceType type);

    mutable std::mutex mutex_;
    std::unordered_map<std::uint64_t, SwapchainStats> swapchains_;
    std::vector<PhysicalDeviceMetadata> physicalDevices_;
    std::unordered_map<std::uint64_t, SwapchainMetadata> swapchainMetadata_;
    bool reportWritten_ = false;
    std::filesystem::path reportPath_ = "frameforge_vk_report.json";
    int summaryIntervalMs_ = 1000;
    std::size_t maxSamplesPerSwapchain_ = 10000;
    std::string processName_ = "unknown";
    std::string startTimestamp_;
    uint32_t vulkanApiVersion_ = VK_API_VERSION_1_0;
    bool enabled_ = true;
};

} // namespace frameforge_vk
