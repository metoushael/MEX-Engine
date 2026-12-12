#pragma once

#include <cstdint>

#if defined(_WIN32)
#define MEX_PLUGIN_EXPORT __declspec(dllexport)
#else
#define MEX_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

inline constexpr std::uint32_t MEX_PLUGIN_ABI_VERSION = 1;

// ABI C stable : aucune classe C++/std::string ne traverse la frontière DLL/so.
struct MexPluginDescriptor {
    std::uint32_t abi_version;
    const char *name;
    void *user_data;
    bool (*on_load)(void *user_data);
    void (*on_unload)(void *user_data);
};

using MexPluginGetDescriptor = const MexPluginDescriptor *(*)();

// Chaque module natif exporte cette fonction avec le nom exact :
// extern "C" MEX_PLUGIN_EXPORT const MexPluginDescriptor *mex_plugin_get_descriptor();
