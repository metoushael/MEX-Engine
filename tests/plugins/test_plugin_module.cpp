#include "core/plugin/plugin_api.h"
namespace {
bool loaded = false;
bool on_load(void *) { loaded = true; return true; }
void on_unload(void *) { loaded = false; }
const MexPluginDescriptor descriptor{MEX_PLUGIN_ABI_VERSION, "MEX_TestPlugin", nullptr, on_load, on_unload};
}
extern "C" MEX_PLUGIN_EXPORT const MexPluginDescriptor *mex_plugin_get_descriptor() { return &descriptor; }
