#pragma once
#include <string>
#include <vector>
namespace mex::editor {
struct DebuggerState { bool attached=false; bool paused=false; bool break_on_error=true; char filter[128]{}; std::vector<std::string> messages{"MEX Debugger prêt. Lancez le jeu pour commencer une session."}; };
void draw_debugger(DebuggerState &state);
}
