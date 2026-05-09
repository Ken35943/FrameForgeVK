#include "config/Config.h"

#include <cstdlib>

namespace frameforge_vk {

Config ConfigLoader::LoadDefault()
{
    Config config;

    if (const char* log = std::getenv("FRAMEFORGE_VK_LOG")) {
        const std::string value(log);
        config.enableLogging = value != "0";
        config.logLevel = value == "2" ? 2 : (config.enableLogging ? 1 : 0);
    }

    if (const char* benchmark = std::getenv("FRAMEFORGE_VK_BENCHMARK")) {
        config.benchmarkMode = std::string(benchmark) == "1";
    }

    if (const char* path = std::getenv("FRAMEFORGE_VK_CONFIG")) {
        config.configPath = path;
    }

    return config;
}

bool ConfigLoader::Validate(const Config& config, std::string& message)
{
    if (!config.configPath.empty() && !std::filesystem::exists(config.configPath)) {
        message = "config path is set but does not exist: " + config.configPath.string();
        return false;
    }

    message = "configuration placeholder is valid";
    return true;
}

} // namespace frameforge_vk
