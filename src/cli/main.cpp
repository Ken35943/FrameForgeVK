#include "config/Config.h"
#include "diagnostics/Diagnostics.h"

#include <chrono>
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

int Benchmark()
{
    auto& diagnostics = Diagnostics::Instance();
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

} // namespace

int main(int argc, char** argv)
{
    if (argc < 2) {
        std::cout << "usage: frameforge-vk-cli <validate|benchmark>\n";
        return 2;
    }

    const std::string command = argv[1];
    if (command == "validate") {
        return Validate();
    }
    if (command == "benchmark") {
        return Benchmark();
    }

    std::cerr << "unknown command: " << command << '\n';
    return 2;
}
