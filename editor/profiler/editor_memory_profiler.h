#pragma once
namespace mex::editor {
struct MemoryProfilerState { bool auto_refresh=true; bool show_categories=false; };
void draw_memory_profiler(MemoryProfilerState &state);
}
