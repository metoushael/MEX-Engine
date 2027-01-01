#pragma once
#include "core/plugin/plugin_manager.h"
#include <memory>
#include <string>
namespace mex::editor {
struct PluginManagerState { std::unique_ptr<mex::plugin::PluginManager> manager; char path[512]{}; std::string message; bool success=false; PluginManagerState(); };
void draw_plugin_manager(PluginManagerState &state);
}
