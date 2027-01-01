#pragma once
#include <string>
namespace mex::editor {
struct AudioMixerState { int selected_bus=0; char rename_buffer[128]{}; bool rename_initialized=false; bool show_effects=true; };
void draw_audio_mixer(AudioMixerState &state);
}
