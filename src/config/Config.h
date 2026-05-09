#pragma once

#include <filesystem>
#include <string>

namespace frameforge_vk {

struct Config {
    bool enableLogging = false;
    int logLevel = 0;
    bool benchmarkMode = false;
    std::filesystem::path configPath;
};

class ConfigLoader {
public:
    static Config LoadDefault();
    static bool Validate(const Config& config, std::string& message);
};

} // namespace frameforge_vk
