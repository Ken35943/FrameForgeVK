#include "config/Config.h"
#include "diagnostics/Diagnostics.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

using namespace frameforge_vk;

namespace {

int Validate()
{
    Config config = ConfigLoader::LoadDefault();
    std::string message;
    const bool valid = ConfigLoader::Validate(config, message);
    std::cout << message << '\n';
    return valid ? 0 : 1;
}

int Doctor()
{
    Config config = ConfigLoader::LoadDefault();
    std::string message;
    const bool valid = ConfigLoader::Validate(config, message);

    std::cout << "FrameForgeVK doctor\n";
    std::cout << "config_path=" << config.configPath << '\n';
    std::cout << "config_exists=" << (std::filesystem::exists(config.configPath) ? "yes" : "no") << '\n';
    std::cout << "report_path=" << config.reportPath << '\n';
    std::cout << "process_name=" << config.processName << '\n';
    std::cout << "enabled=" << (config.enabled ? "true" : "false") << '\n';
    std::cout << "log_level=" << config.logLevel << '\n';
    std::cout << "summary_interval_ms=" << config.summaryIntervalMs << '\n';
    std::cout << "max_samples_per_swapchain=" << config.maxSamplesPerSwapchain << '\n';
    std::cout << "validation=" << message << '\n';
    return valid ? 0 : 1;
}

int PrintConfig()
{
    std::cout << ConfigLoader::ToJson(ConfigLoader::LoadDefault());
    return 0;
}

int WriteDefaultConfig()
{
    Config config = ConfigLoader::LoadDefault();
    std::string message;
    const bool ok = ConfigLoader::WriteDefaultConfig(config.configPath, message);
    std::cout << message << '\n';
    return ok ? 0 : 1;
}

int Benchmark()
{
    Config config = ConfigLoader::LoadDefault();
    auto& diagnostics = Diagnostics::Instance();
    diagnostics.Configure(config, VK_API_VERSION_1_0);
    const VkSwapchainKHR syntheticSwapchain = (VkSwapchainKHR)0x1;
    const VkPresentInfoKHR presentInfo{
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .pNext = nullptr,
        .waitSemaphoreCount = 0,
        .pWaitSemaphores = nullptr,
        .swapchainCount = 1,
        .pSwapchains = &syntheticSwapchain,
        .pImageIndices = nullptr,
        .pResults = nullptr,
    };
    for (int i = 0; i < 120; ++i) {
        diagnostics.RecordPresent(&presentInfo, VK_SUCCESS, std::chrono::steady_clock::now(), false);
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }

    const auto stats = diagnostics.Snapshot();
    std::cout << "Synthetic present benchmark\n";
    std::cout << "present_count=" << stats.presentCount << '\n';
    std::cout << "present_fps=" << stats.presentFps << '\n';
    std::cout << "average_frame_ms=" << stats.averageFrameMs << '\n';
    std::cout << "jitter_ms=" << stats.jitterMs << '\n';
    return 0;
}

int SelfTest()
{
    Config config = ConfigLoader::LoadDefault();
    config.reportPath = "frameforge_vk_self_test_report.json";

    std::string message;
    if (!ConfigLoader::Validate(config, message)) {
        std::cerr << message << '\n';
        return 1;
    }

    auto& diagnostics = Diagnostics::Instance();
    diagnostics.Configure(config, VK_API_VERSION_1_3);

    VkPhysicalDeviceProperties properties{};
    properties.apiVersion = VK_API_VERSION_1_3;
    properties.vendorID = 0x1234;
    properties.deviceID = 0x5678;
    properties.deviceType = VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
    std::snprintf(properties.deviceName, sizeof(properties.deviceName), "FrameForgeVK Self-Test GPU");
    diagnostics.RecordPhysicalDevice(properties);

    const VkSwapchainKHR syntheticSwapchain = (VkSwapchainKHR)0x2;
    const VkSwapchainCreateInfoKHR swapchainInfo{
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .pNext = nullptr,
        .flags = 0,
        .surface = VK_NULL_HANDLE,
        .minImageCount = 3,
        .imageFormat = VK_FORMAT_B8G8R8A8_SRGB,
        .imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR,
        .imageExtent = {1280, 720},
        .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = nullptr,
        .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = VK_PRESENT_MODE_FIFO_KHR,
        .clipped = VK_TRUE,
        .oldSwapchain = VK_NULL_HANDLE,
    };
    diagnostics.RecordSwapchain(syntheticSwapchain, swapchainInfo);

    const VkPresentInfoKHR presentInfo{
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .pNext = nullptr,
        .waitSemaphoreCount = 0,
        .pWaitSemaphores = nullptr,
        .swapchainCount = 1,
        .pSwapchains = &syntheticSwapchain,
        .pImageIndices = nullptr,
        .pResults = nullptr,
    };
    for (int i = 0; i < 16; ++i) {
        diagnostics.RecordPresent(&presentInfo, VK_SUCCESS, std::chrono::steady_clock::now(), false);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    diagnostics.WriteReport(config.reportPath.string());
    const auto stats = diagnostics.Snapshot();
    const bool ok = stats.presentCount == 16 && std::filesystem::exists(config.reportPath);
    std::cout << "FrameForgeVK self-test " << (ok ? "passed" : "failed") << '\n';
    std::cout << "report_path=" << config.reportPath << '\n';
    std::cout << "present_count=" << stats.presentCount << '\n';
    return ok ? 0 : 1;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::cout << "usage: frameforge-vk-cli <validate|doctor|print-config|write-default-config|benchmark|self-test>\n";
        return 2;
    }

    const std::string command = argv[1];
    if (command == "validate") {
        return Validate();
    }
    if (command == "doctor") {
        return Doctor();
    }
    if (command == "print-config") {
        return PrintConfig();
    }
    if (command == "write-default-config") {
        return WriteDefaultConfig();
    }
    if (command == "benchmark") {
        return Benchmark();
    }
    if (command == "self-test") {
        return SelfTest();
    }

    std::cerr << "unknown command: " << command << '\n';
    return 2;
}
