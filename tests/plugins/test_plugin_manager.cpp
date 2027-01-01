#include "core/plugin/plugin_manager.h"
#include <cassert>
#include <string>
int main(int argc, char **argv) {
    assert(argc == 2);
    mex::plugin::PluginManager manager;
    std::string error;
    assert(manager.load(argv[1], &error));
    assert(error.empty());
    assert(manager.is_loaded("MEX_TestPlugin"));
    assert(manager.loaded_plugins().size() == 1);
    assert(!manager.load(argv[1], &error));
    assert(!error.empty());
    assert(manager.unload("MEX_TestPlugin", &error));
    assert(!manager.is_loaded("MEX_TestPlugin"));
    assert(!manager.unload("MEX_TestPlugin", &error));
    return 0;
}
