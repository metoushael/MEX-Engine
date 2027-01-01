#pragma once

#include "core/plugin/plugin_api.h"

#include <string>
#include <vector>

namespace mex::plugin {

struct PluginInfo {
    std::string name;
    std::string path;
};

class PluginManager final {
public:
    PluginManager() = default;
    ~PluginManager();
    PluginManager(const PluginManager &) = delete;
    PluginManager &operator=(const PluginManager &) = delete;

    bool load(const std::string &path, std::string *error = nullptr);
    bool unload(const std::string &name, std::string *error = nullptr);
    void unload_all() noexcept;
    bool is_loaded(const std::string &name) const noexcept;
    std::vector<PluginInfo> loaded_plugins() const;

private:
    struct LoadedPlugin {
        void *library = nullptr;
        const MexPluginDescriptor *descriptor = nullptr;
        std::string name;
        std::string path;
    };
    std::vector<LoadedPlugin> plugins;
};

} // namespace mex::plugin
