#include "diagnostics/Diagnostics.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <sstream>
#include <ctime>

namespace frameforge_vk {

namespace {

std::string JsonEscape(const std::string& value)
{
    std::string escaped;
    escaped.reserve(value.size());
    for (char c : value) {
        switch (c) {
        case '\\':
            escaped += "\\\\";
            break;
        case '"':
            escaped += "\\\"";
            break;
        case '\n':
            escaped += "\\n";
            break;
        case '\r':
            escaped += "\\r";
            break;
        case '\t':
            escaped += "\\t";
            break;
        default:
            escaped += c;
            break;
        }
    }
    return escaped;
}

} // namespace

Diagnostics& Diagnostics::Instance()
{
    static Diagnostics diagnostics;
    return diagnostics;
}

Diagnostics::~Diagnostics()
{
    WriteReport(reportPath_.string());
}

void Diagnostics::Configure(const Config& config, uint32_t vulkanApiVersion)
{
    std::scoped_lock lock(mutex_);
    enabled_ = config.enabled;
    reportPath_ = config.reportPath;
    summaryIntervalMs_ = config.summaryIntervalMs;
    maxSamplesPerSwapchain_ = config.maxSamplesPerSwapchain;
    processName_ = config.processName;
    vulkanApiVersion_ = vulkanApiVersion == 0 ? VK_API_VERSION_1_0 : vulkanApiVersion;
    if (startTimestamp_.empty()) {
        startTimestamp_ = CurrentTimestamp();
    }
}

void Diagnostics::Log(const std::string& message)
{
    std::cerr << "[FrameForgeVK] " << message << '\n';
}

std::uint64_t Diagnostics::SwapchainKey(VkSwapchainKHR swapchain)
{
#if VK_USE_64_BIT_PTR_DEFINES == 1
    return reinterpret_cast<std::uint64_t>(swapchain);
#else
    return static_cast<std::uint64_t>(swapchain);
#endif
}

void Diagnostics::RecordPresent(
    const VkPresentInfoKHR* presentInfo,
    VkResult result,
    std::chrono::steady_clock::time_point now,
    bool summaryLog)
{
    std::vector<std::string> summaries;
    std::scoped_lock lock(mutex_);
    if (!enabled_) {
        return;
    }

    const uint32_t swapchainCount = presentInfo != nullptr ? presentInfo->swapchainCount : 0;
    const VkSwapchainKHR* swapchains = presentInfo != nullptr ? presentInfo->pSwapchains : nullptr;
    const VkResult* perSwapchainResults = presentInfo != nullptr ? presentInfo->pResults : nullptr;
    if (swapchainCount == 0 || swapchains == nullptr) {
        return;
    }

    for (uint32_t index = 0; index < swapchainCount; ++index) {
        const VkResult swapchainResult = perSwapchainResults != nullptr ? perSwapchainResults[index] : result;
        const std::uint64_t key = SwapchainKey(swapchains[index]);
        auto& stats = swapchains_[key];

        if (stats.lastPresent.time_since_epoch().count() != 0) {
            const auto delta = std::chrono::duration<double, std::milli>(now - stats.lastPresent).count();
            stats.frameTimesMs.push_back(delta);
            if (stats.frameTimesMs.size() > maxSamplesPerSwapchain_) {
                stats.frameTimesMs.erase(stats.frameTimesMs.begin());
            }
        }
        stats.lastPresent = now;
        ++stats.presentCount;

        switch (swapchainResult) {
        case VK_SUCCESS:
            ++stats.successCount;
            break;
        case VK_SUBOPTIMAL_KHR:
            ++stats.suboptimalCount;
            break;
        case VK_ERROR_OUT_OF_DATE_KHR:
            ++stats.outOfDateCount;
            break;
        default:
            if (swapchainResult < 0) {
                ++stats.otherErrorCount;
            }
            break;
        }

        if (stats.lastSummary.time_since_epoch().count() == 0) {
            stats.lastSummary = now;
        } else if (summaryLog &&
            now - stats.lastSummary >= std::chrono::milliseconds(summaryIntervalMs_)) {
            stats.lastSummary = now;
            summaries.push_back(FormatSummary(key, BuildStats(stats)));
        }
    }

    for (const auto& summary : summaries) {
        std::cerr << "[FrameForgeVK] " << summary << '\n';
    }
}

void Diagnostics::RecordPhysicalDevice(const VkPhysicalDeviceProperties& properties)
{
    std::scoped_lock lock(mutex_);
    if (!enabled_) {
        return;
    }

    for (const auto& device : physicalDevices_) {
        if (device.vendorId == properties.vendorID &&
            device.deviceId == properties.deviceID &&
            device.name == properties.deviceName) {
            return;
        }
    }

    PhysicalDeviceMetadata metadata;
    metadata.name = properties.deviceName;
    metadata.vendorId = properties.vendorID;
    metadata.deviceId = properties.deviceID;
    metadata.deviceType = properties.deviceType;
    metadata.apiVersion = properties.apiVersion;
    physicalDevices_.push_back(metadata);
}

void Diagnostics::RecordSwapchain(VkSwapchainKHR swapchain, const VkSwapchainCreateInfoKHR& createInfo)
{
    std::scoped_lock lock(mutex_);
    if (!enabled_ || swapchain == VK_NULL_HANDLE) {
        return;
    }

    SwapchainMetadata metadata;
    metadata.minImageCount = createInfo.minImageCount;
    metadata.imageFormat = createInfo.imageFormat;
    metadata.colorSpace = createInfo.imageColorSpace;
    metadata.extent = createInfo.imageExtent;
    metadata.presentMode = createInfo.presentMode;
    swapchainMetadata_[SwapchainKey(swapchain)] = metadata;
}

PresentStats Diagnostics::BuildStats(const SwapchainStats& swapchain)
{
    PresentStats stats;
    stats.presentCount = swapchain.presentCount;
    stats.successCount = swapchain.successCount;
    stats.suboptimalCount = swapchain.suboptimalCount;
    stats.outOfDateCount = swapchain.outOfDateCount;
    stats.otherErrorCount = swapchain.otherErrorCount;

    if (swapchain.frameTimesMs.empty()) {
        return stats;
    }

    const auto& samples = swapchain.frameTimesMs;
    const double sum = std::accumulate(samples.begin(), samples.end(), 0.0);
    stats.averageFrameMs = sum / static_cast<double>(samples.size());
    stats.presentFps = stats.averageFrameMs > 0.0 ? 1000.0 / stats.averageFrameMs : 0.0;
    stats.minFrameMs = *std::min_element(samples.begin(), samples.end());
    stats.maxFrameMs = *std::max_element(samples.begin(), samples.end());

    std::vector<double> sorted = samples;
    std::sort(sorted.begin(), sorted.end());
    const auto p95Index = static_cast<std::size_t>(
        std::ceil(static_cast<double>(sorted.size()) * 0.95) - 1.0);
    stats.p95FrameMs = sorted[std::min(p95Index, sorted.size() - 1)];

    double variance = 0.0;
    for (double value : samples) {
        const double delta = value - stats.averageFrameMs;
        variance += delta * delta;
    }
    variance /= static_cast<double>(samples.size());
    stats.jitterMs = std::sqrt(variance);
    return stats;
}

PresentStats Diagnostics::Snapshot() const
{
    std::scoped_lock lock(mutex_);
    SwapchainStats aggregate;
    for (const auto& entry : swapchains_) {
        aggregate.frameTimesMs.insert(
            aggregate.frameTimesMs.end(),
            entry.second.frameTimesMs.begin(),
            entry.second.frameTimesMs.end());
        aggregate.presentCount += entry.second.presentCount;
        aggregate.successCount += entry.second.successCount;
        aggregate.suboptimalCount += entry.second.suboptimalCount;
        aggregate.outOfDateCount += entry.second.outOfDateCount;
        aggregate.otherErrorCount += entry.second.otherErrorCount;
    }
    return BuildStats(aggregate);
}

std::string Diagnostics::FormatSummary(std::uint64_t swapchainKey, const PresentStats& stats)
{
    std::ostringstream stream;
    stream << "summary swapchain=0x" << std::hex << swapchainKey << std::dec
           << " present_fps=" << stats.presentFps
           << " average_frame_ms=" << stats.averageFrameMs
           << " min_frame_ms=" << stats.minFrameMs
           << " max_frame_ms=" << stats.maxFrameMs
           << " p95_frame_ms=" << stats.p95FrameMs
           << " jitter_ms=" << stats.jitterMs
           << " present_count=" << stats.presentCount
           << " results={success:" << stats.successCount
           << ",suboptimal:" << stats.suboptimalCount
           << ",out_of_date:" << stats.outOfDateCount
           << ",other_errors:" << stats.otherErrorCount << "}";
    return stream.str();
}

std::string Diagnostics::CurrentTimestamp()
{
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    gmtime_s(&tm, &now);
#else
    gmtime_r(&now, &tm);
#endif
    std::ostringstream stream;
    stream << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
    return stream.str();
}

std::string Diagnostics::VersionString(uint32_t version)
{
    std::ostringstream stream;
    stream << VK_VERSION_MAJOR(version) << '.'
           << VK_VERSION_MINOR(version) << '.'
           << VK_VERSION_PATCH(version);
    return stream.str();
}

std::string Diagnostics::DeviceTypeString(VkPhysicalDeviceType type)
{
    switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
        return "integrated_gpu";
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
        return "discrete_gpu";
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
        return "virtual_gpu";
    case VK_PHYSICAL_DEVICE_TYPE_CPU:
        return "cpu";
    case VK_PHYSICAL_DEVICE_TYPE_OTHER:
    default:
        return "other";
    }
}

void Diagnostics::WriteReport(const std::string& path)
{
    std::scoped_lock lock(mutex_);
    if (!enabled_ || reportWritten_ || swapchains_.empty()) {
        return;
    }
    reportWritten_ = true;

    std::ofstream file(path);
    if (!file) {
        return;
    }

    SwapchainStats aggregateSource;
    for (const auto& entry : swapchains_) {
        aggregateSource.frameTimesMs.insert(
            aggregateSource.frameTimesMs.end(),
            entry.second.frameTimesMs.begin(),
            entry.second.frameTimesMs.end());
        aggregateSource.presentCount += entry.second.presentCount;
        aggregateSource.successCount += entry.second.successCount;
        aggregateSource.suboptimalCount += entry.second.suboptimalCount;
        aggregateSource.outOfDateCount += entry.second.outOfDateCount;
        aggregateSource.otherErrorCount += entry.second.otherErrorCount;
    }
    const PresentStats aggregate = BuildStats(aggregateSource);
    file << "{\n";
    file << "  \"metadata\": {\n";
    file << "    \"app_process_name\": \"" << JsonEscape(processName_) << "\",\n";
    file << "    \"timestamp\": \"" << (startTimestamp_.empty() ? CurrentTimestamp() : startTimestamp_) << "\",\n";
    file << "    \"layer_version\": \"0.1.5\",\n";
    file << "    \"vulkan_api_version\": \"" << VersionString(vulkanApiVersion_) << "\"\n";
    file << "  },\n";
    file << "  \"physical_devices\": [\n";
    for (std::size_t index = 0; index < physicalDevices_.size(); ++index) {
        const auto& device = physicalDevices_[index];
        if (index > 0) {
            file << ",\n";
        }
        file << "    {\n";
        file << "      \"name\": \"" << JsonEscape(device.name) << "\",\n";
        file << "      \"vendor_id\": " << device.vendorId << ",\n";
        file << "      \"device_id\": " << device.deviceId << ",\n";
        file << "      \"device_type\": \"" << DeviceTypeString(device.deviceType) << "\",\n";
        file << "      \"vulkan_api_version\": \"" << VersionString(device.apiVersion) << "\"\n";
        file << "    }";
    }
    file << "\n  ],\n";
    file << "  \"aggregate\": {\n";
    file << "    \"present_fps\": " << aggregate.presentFps << ",\n";
    file << "    \"average_frame_ms\": " << aggregate.averageFrameMs << ",\n";
    file << "    \"min_frame_ms\": " << aggregate.minFrameMs << ",\n";
    file << "    \"max_frame_ms\": " << aggregate.maxFrameMs << ",\n";
    file << "    \"p95_frame_ms\": " << aggregate.p95FrameMs << ",\n";
    file << "    \"jitter_ms\": " << aggregate.jitterMs << ",\n";
    file << "    \"present_count\": " << aggregate.presentCount << ",\n";
    file << "    \"results\": {\n";
    file << "      \"VK_SUCCESS\": " << aggregate.successCount << ",\n";
    file << "      \"VK_SUBOPTIMAL_KHR\": " << aggregate.suboptimalCount << ",\n";
    file << "      \"VK_ERROR_OUT_OF_DATE_KHR\": " << aggregate.outOfDateCount << ",\n";
    file << "      \"other_errors\": " << aggregate.otherErrorCount << "\n";
    file << "    }\n";
    file << "  },\n";
    file << "  \"swapchains\": [\n";

    bool first = true;
    for (const auto& entry : swapchains_) {
        const PresentStats stats = BuildStats(entry.second);
        if (!first) {
            file << ",\n";
        }
        first = false;
        file << "    {\n";
        file << "      \"handle\": \"0x" << std::hex << entry.first << std::dec << "\",\n";
        auto metadata = swapchainMetadata_.find(entry.first);
        if (metadata != swapchainMetadata_.end()) {
            file << "      \"metadata\": {\n";
            file << "        \"image_count\": " << metadata->second.minImageCount << ",\n";
            file << "        \"surface_format\": {\n";
            file << "          \"format\": " << static_cast<int>(metadata->second.imageFormat) << ",\n";
            file << "          \"color_space\": " << static_cast<int>(metadata->second.colorSpace) << "\n";
            file << "        },\n";
            file << "        \"extent\": {\n";
            file << "          \"width\": " << metadata->second.extent.width << ",\n";
            file << "          \"height\": " << metadata->second.extent.height << "\n";
            file << "        },\n";
            file << "        \"present_mode\": " << static_cast<int>(metadata->second.presentMode) << "\n";
            file << "      },\n";
        }
        file << "      \"present_fps\": " << stats.presentFps << ",\n";
        file << "      \"average_frame_ms\": " << stats.averageFrameMs << ",\n";
        file << "      \"min_frame_ms\": " << stats.minFrameMs << ",\n";
        file << "      \"max_frame_ms\": " << stats.maxFrameMs << ",\n";
        file << "      \"p95_frame_ms\": " << stats.p95FrameMs << ",\n";
        file << "      \"jitter_ms\": " << stats.jitterMs << ",\n";
        file << "      \"present_count\": " << stats.presentCount << ",\n";
        file << "      \"results\": {\n";
        file << "        \"VK_SUCCESS\": " << stats.successCount << ",\n";
        file << "        \"VK_SUBOPTIMAL_KHR\": " << stats.suboptimalCount << ",\n";
        file << "        \"VK_ERROR_OUT_OF_DATE_KHR\": " << stats.outOfDateCount << ",\n";
        file << "        \"other_errors\": " << stats.otherErrorCount << "\n";
        file << "      }\n";
        file << "    }";
    }

    file << "\n  ]\n";
    file << "}\n";
}

} // namespace frameforge_vk
