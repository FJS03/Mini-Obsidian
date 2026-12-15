#pragma once
#include <string>
#include <vector>

struct PluginInfo {
    std::string id;
    std::string name;
    std::string version;
    std::string description;
    std::string entry;
};

class PluginLoader {
public:
    // Lists valid plugins under baseDir/<id>/plugin.json.
    static std::vector<PluginInfo> listPlugins(const std::string& baseDir = "plugins");
    // Reads the JS entry file for a validated plugin id.
    static bool readPluginCode(const std::string& id, std::string& outCode,
                               const std::string& baseDir = "plugins");
};
