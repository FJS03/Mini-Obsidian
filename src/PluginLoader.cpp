#include "../include/PluginLoader.h"
#include "../include/SimpleJson.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

namespace {

bool isValidPluginId(const std::string& id) {
    if (id.empty() || id.size() > 64) return false;
    for (unsigned char c : id) {
        if (!std::isalnum(c) && c != '-' && c != '_') return false;
    }
    return true;
}

bool isValidEntryFile(const std::string& entry) {
    if (entry.empty() || entry.size() > 64) return false;
    if (entry.find("..") != std::string::npos) return false;
    for (unsigned char c : entry) {
        if (!std::isalnum(c) && c != '-' && c != '_' && c != '.') return false;
    }
    return entry.size() > 3 && entry.compare(entry.size() - 3, 3, ".js") == 0;
}

std::string readWholeFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f.is_open()) return "";
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

} // namespace

std::vector<PluginInfo> PluginLoader::listPlugins(const std::string& baseDir) {
    std::vector<PluginInfo> out;
    std::error_code ec;
    if (!fs::is_directory(baseDir, ec)) return out;

    for (const auto& dir : fs::directory_iterator(baseDir, ec)) {
        if (!dir.is_directory(ec)) continue;
        std::string id = dir.path().filename().string();
        if (!isValidPluginId(id)) continue;

        fs::path manifestPath = dir.path() / "plugin.json";
        if (!fs::is_regular_file(manifestPath, ec)) continue;

        std::string raw = readWholeFile(manifestPath);
        if (raw.empty()) continue;

        PluginInfo info;
        info.id = id;
        if (!jsonStringField(raw, "name", info.name) || info.name.empty()) info.name = id;
        if (!jsonStringField(raw, "version", info.version) || info.version.empty()) info.version = "1.0.0";
        jsonStringField(raw, "description", info.description);
        if (!jsonStringField(raw, "entry", info.entry) || info.entry.empty()) info.entry = "main.js";
        if (!isValidEntryFile(info.entry)) continue;
        if (!fs::is_regular_file(dir.path() / info.entry, ec)) continue;

        out.push_back(info);
    }

    std::sort(out.begin(), out.end(), [](const PluginInfo& a, const PluginInfo& b) {
        return a.id < b.id;
    });
    return out;
}

bool PluginLoader::readPluginCode(const std::string& id, std::string& outCode, const std::string& baseDir) {
    outCode.clear();
    if (!isValidPluginId(id)) return false;

    std::error_code ec;
    fs::path dir = fs::path(baseDir) / id;
    fs::path manifestPath = dir / "plugin.json";
    if (!fs::is_regular_file(manifestPath, ec)) return false;

    std::string raw = readWholeFile(manifestPath);
    std::string entry = "main.js";
    std::string declared;
    if (jsonStringField(raw, "entry", declared) && !declared.empty()) entry = declared;
    if (!isValidEntryFile(entry)) return false;

    fs::path codePath = dir / entry;
    if (!fs::is_regular_file(codePath, ec)) return false;
    outCode = readWholeFile(codePath);
    return true;
}
