#include "plugin_manager.h"

#include <algorithm>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace mex::plugin {
namespace {
void set_error(std::string *out, const char *message) { if (out) *out = message; }
void *open_library(const char *path) {
#if defined(_WIN32)
    return reinterpret_cast<void *>(LoadLibraryA(path));
#else
    return dlopen(path, RTLD_NOW | RTLD_LOCAL);
#endif
}
void *find_symbol(void *library, const char *name) {
#if defined(_WIN32)
    return reinterpret_cast<void *>(GetProcAddress(reinterpret_cast<HMODULE>(library), name));
#else
    return dlsym(library, name);
#endif
}
void close_library(void *library) {
    if (!library) return;
#if defined(_WIN32)
    FreeLibrary(reinterpret_cast<HMODULE>(library));
#else
    dlclose(library);
#endif
}
}

PluginManager::~PluginManager() { unload_all(); }

bool PluginManager::load(const std::string &path, std::string *error) {
    if (path.empty()) { set_error(error, "Chemin du plugin vide"); return false; }
    void *library = open_library(path.c_str());
    if (!library) { set_error(error, "Impossible de charger la bibliothèque native"); return false; }
    auto get_descriptor = reinterpret_cast<MexPluginGetDescriptor>(find_symbol(library, "mex_plugin_get_descriptor"));
    if (!get_descriptor) { close_library(library); set_error(error, "Symbole mex_plugin_get_descriptor absent"); return false; }
    const MexPluginDescriptor *descriptor = get_descriptor();
    if (!descriptor || !descriptor->name || descriptor->name[0] == '\0' || !descriptor->on_load || !descriptor->on_unload) {
        close_library(library); set_error(error, "Descripteur de plugin invalide"); return false;
    }
    if (descriptor->abi_version != MEX_PLUGIN_ABI_VERSION) {
        close_library(library); set_error(error, "Version ABI du plugin incompatible"); return false;
    }
    if (is_loaded(descriptor->name)) {
        close_library(library); set_error(error, "Un plugin portant ce nom est déjà chargé"); return false;
    }
    if (!descriptor->on_load(descriptor->user_data)) {
        close_library(library); set_error(error, "Le plugin a refusé son initialisation"); return false;
    }
    plugins.push_back({library, descriptor, descriptor->name, path});
    if (error) error->clear();
    return true;
}

bool PluginManager::unload(const std::string &name, std::string *error) {
    const auto it = std::find_if(plugins.begin(), plugins.end(), [&](const LoadedPlugin &p) { return p.name == name; });
    if (it == plugins.end()) { set_error(error, "Plugin non chargé"); return false; }
    it->descriptor->on_unload(it->descriptor->user_data);
    close_library(it->library);
    plugins.erase(it);
    if (error) error->clear();
    return true;
}

void PluginManager::unload_all() noexcept {
    for (auto it = plugins.rbegin(); it != plugins.rend(); ++it) {
        it->descriptor->on_unload(it->descriptor->user_data);
        close_library(it->library);
    }
    plugins.clear();
}

bool PluginManager::is_loaded(const std::string &name) const noexcept {
    return std::any_of(plugins.begin(), plugins.end(), [&](const LoadedPlugin &p) { return p.name == name; });
}

std::vector<PluginInfo> PluginManager::loaded_plugins() const {
    std::vector<PluginInfo> result;
    result.reserve(plugins.size());
    for (const LoadedPlugin &p : plugins) result.push_back({p.name, p.path});
    return result;
}

} // namespace mex::plugin
