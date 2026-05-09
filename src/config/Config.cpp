#include "config/Config.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <regex>
#include <sstream>

#if defined(__linux__)
#include <unistd.h>
#endif

namespace frameforge_vk {

namespace {

std::string ReadFile(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (!file) {
        return {};
    }
    std::ostringstream stream;
    stream << file.rdbuf();
    return stream.str();
}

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

bool ReadBool(const std::string& json, const char* key, bool& value)
{
    const std::regex pattern("\"" + std::string(key) + "\"\\s*:\\s*(true|false)");
    std::smatch match;
    if (!std::regex_search(json, match, pattern)) {
        return false;
    }
    value = match[1] == "true";
    return true;
}

bool ReadInt(const std::string& json, const char* key, int& value)
{
    const std::regex pattern("\"" + std::string(key) + "\"\\s*:\\s*(-?[0-9]+)");
    std::smatch match;
    if (!std::regex_search(json, match, pattern)) {
        return false;
    }
    value = std::stoi(match[1]);
    return true;
}

bool ReadSize(const std::string& json, const char* key, std::size_t& value)
{
    int parsed = 0;
    if (!ReadInt(json, key, parsed) || parsed < 0) {
        return false;
    }
    value = static_cast<std::size_t>(parsed);
    return true;
}

bool ReadString(const std::string& json, const char* key, std::string& value)
{
    const std::regex pattern("\"" + std::string(key) + "\"\\s*:\\s*\"([^\"]*)\"");
    std::smatch match;
    if (!std::regex_search(json, match, pattern)) {
        return false;
    }
    value = match[1];
    return true;
}

void ApplyConfigFile(Config& config)
{
    if (config.configPath.empty() || !std::filesystem::exists(config.configPath)) {
        return;
    }

    const std::string json = ReadFile(config.configPath);
    if (json.empty()) {
        return;
    }

    std::string stringValue;
    ReadBool(json, "enabled", config.enabled);
    ReadInt(json, "log_level", config.logLevel);
    if (ReadString(json, "report_path", stringValue)) {
        config.reportPath = stringValue;
    }
    ReadInt(json, "summary_interval_ms", config.summaryIntervalMs);
    if (ReadString(json, "app_name_filter", stringValue)) {
        config.appNameFilter = stringValue;
    }
    ReadSize(json, "max_samples_per_swapchain", config.maxSamplesPerSwapchain);
}

std::string DetectProcessName()
{
#if defined(__linux__)
    char path[4096] = {};
    const ssize_t count = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (count > 0) {
        return std::filesystem::path(std::string(path, static_cast<std::size_t>(count))).filename().string();
    }

    std::ifstream comm("/proc/self/comm");
    std::string name;
    if (std::getline(comm, name) && !name.empty()) {
        return name;
    }
#endif
    return "unknown";
}

void ApplyEnvironment(Config& config)
{
    if (const char* path = std::getenv("FRAMEFORGE_VK_CONFIG")) {
        config.configPath = path;
        config.configPathExplicit = true;
    }

    ApplyConfigFile(config);

    if (const char* log = std::getenv("FRAMEFORGE_VK_LOG")) {
        const std::string value(log);
        config.logLevel = value == "2" ? 2 : (value == "1" ? 1 : 0);
    }

    if (const char* report = std::getenv("FRAMEFORGE_VK_REPORT")) {
        config.reportPath = report;
    }

    if (const char* benchmark = std::getenv("FRAMEFORGE_VK_BENCHMARK")) {
        config.benchmarkMode = std::string(benchmark) == "1";
    }
}

} // namespace

Config ConfigLoader::LoadDefault()
{
    Config config;
    if (const char* path = std::getenv("FRAMEFORGE_VK_CONFIG")) {
        config.configPath = path;
        config.configPathExplicit = true;
    }
    ApplyEnvironment(config);
    config.enableLogging = config.logLevel > 0;
    config.processName = DetectProcessName();

    if (!config.appNameFilter.empty() &&
        config.processName.find(config.appNameFilter) == std::string::npos) {
        config.enabled = false;
        config.enableLogging = false;
        config.logLevel = 0;
    }

    return config;
}

bool ConfigLoader::Validate(const Config& config, std::string& message)
{
    if (config.configPathExplicit && !config.configPath.empty() && !std::filesystem::exists(config.configPath)) {
        message = "config path is set but does not exist: " + config.configPath.string();
        return false;
    }
    if (config.logLevel < 0 || config.logLevel > 2) {
        message = "log_level must be 0, 1, or 2";
        return false;
    }
    if (config.summaryIntervalMs < 100) {
        message = "summary_interval_ms must be at least 100";
        return false;
    }
    if (config.maxSamplesPerSwapchain < 2) {
        message = "max_samples_per_swapchain must be at least 2";
        return false;
    }

    message = "configuration is valid";
    return true;
}

bool ConfigLoader::WriteDefaultConfig(const std::filesystem::path& path, std::string& message)
{
    std::ofstream file(path);
    if (!file) {
        message = "failed to write config: " + path.string();
        return false;
    }
    file << DefaultConfigJson();
    message = "wrote default config: " + path.string();
    return true;
}

std::string ConfigLoader::ToJson(const Config& config)
{
    std::ostringstream stream;
    stream << "{\n";
    stream << "  \"enabled\": " << (config.enabled ? "true" : "false") << ",\n";
    stream << "  \"log_level\": " << config.logLevel << ",\n";
    stream << "  \"report_path\": \"" << JsonEscape(config.reportPath.string()) << "\",\n";
    stream << "  \"summary_interval_ms\": " << config.summaryIntervalMs << ",\n";
    stream << "  \"app_name_filter\": \"" << JsonEscape(config.appNameFilter) << "\",\n";
    stream << "  \"max_samples_per_swapchain\": " << config.maxSamplesPerSwapchain << ",\n";
    stream << "  \"config_path\": \"" << JsonEscape(config.configPath.string()) << "\",\n";
    stream << "  \"config_path_explicit\": " << (config.configPathExplicit ? "true" : "false") << ",\n";
    stream << "  \"process_name\": \"" << JsonEscape(config.processName) << "\"\n";
    stream << "}\n";
    return stream.str();
}

std::string ConfigLoader::DefaultConfigJson()
{
    return "{\n"
        "  \"enabled\": true,\n"
        "  \"log_level\": 1,\n"
        "  \"report_path\": \"frameforge_vk_report.json\",\n"
        "  \"summary_interval_ms\": 1000,\n"
        "  \"app_name_filter\": \"\",\n"
        "  \"max_samples_per_swapchain\": 10000\n"
        "}\n";
}

} // namespace frameforge_vk
