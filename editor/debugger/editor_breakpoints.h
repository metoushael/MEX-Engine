#pragma once
#include <string>
#include <vector>
namespace mex::editor {
struct EditorBreakpoint { std::string file; int line=1; bool enabled=true; };
struct BreakpointsState { std::vector<EditorBreakpoint> items; int selected=-1; char file_buffer[256]{}; int line_buffer=1; };
void draw_breakpoints(BreakpointsState &state);
}
