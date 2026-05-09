#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace frameforge_vk {

struct Config {
    bool enabled = true;
    bool enableLogging = false;
    int logLevel = 0;
    bool benchmarkMode = false;
    std::filesystem::path configPath = "frameforge_vk_config.json";
    bool configPathExplicit = false;
    std::filesystem::path reportPath = "frameforge_vk_report.json";
    int summaryIntervalMs = 1000;
    std::string appNameFilter;
    std::size_t maxSamplesPerSwapchain = 10000;
    std::string processName;
};

class ConfigLoader {
public:
    static Config LoadDefault();
    static bool Validate(const Config& config, std::string& message);
    static bool WriteDefaultConfig(const std::filesystem::path& path, std::string& message);
    static std::string ToJson(const Config& config);
    static std::string DefaultConfigJson();
};

} // namespace frameforge_vk
