#include "editor/profiler/editor_profiler.h"
#include "core/profiling/profiler.h"
#include "core/debug_monitor.h"
#include "imgui.h"
#include <algorithm>
#include <cstdio>
namespace mex::editor {
void draw_profiler(ProfilerEditorState&s){if(!ImGui::Begin("Profileur CPU###EditorProfiler")){ImGui::End();return;}ImGui::TextDisabled("CPU PERFORMANCE");ImGui::SameLine();if(ImGui::Button(s.recording?"Arrêter la capture":"Démarrer la capture"))s.recording=!s.recording;ImGui::SameLine();if(ImGui::Button("Effacer"))mex::profiling::Profiler::instance().clear();auto samples=mex::profiling::Profiler::instance().snapshot();ImGui::Separator();ImGui::Text("Zones mesurées : %zu",samples.size());if(ImGui::BeginTable("##profile_samples",5,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerV|ImGuiTableFlags_SizingStretchProp)){ImGui::TableSetupColumn("Zone");ImGui::TableSetupColumn("Appels");ImGui::TableSetupColumn("Dernier (ms)");ImGui::TableSetupColumn("Moyenne (ms)");ImGui::TableSetupColumn("Maximum (ms)");ImGui::TableHeadersRow();for(const auto&v:samples){ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextUnformatted(v.name.c_str());ImGui::TableNextColumn();ImGui::Text("%llu",(unsigned long long)v.calls);ImGui::TableNextColumn();ImGui::Text("%.3f",v.last_ms);ImGui::TableNextColumn();ImGui::Text("%.3f",v.calls?v.total_ms/(double)v.calls:0);ImGui::TableNextColumn();ImGui::Text("%.3f",v.max_ms);}ImGui::EndTable();}ImGui::Separator();ImGui::TextDisabled("Les mesures apparaissent lorsque le code utilise MEX_PROFILE_SCOPE ou ProfileScope.");ImGui::End();}
}
