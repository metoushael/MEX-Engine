#pragma once
namespace mex::editor {
struct ProfilerEditorState { bool recording=true; bool paused=false; float history[120]{}; int history_index=0; };
void draw_profiler(ProfilerEditorState &state);
}
