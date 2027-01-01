#include "editor/debugger/editor_debugger.h"
#include "imgui.h"
#include <algorithm>
namespace mex::editor {
void draw_debugger(DebuggerState&s){if(!ImGui::Begin("Débogueur###Debugger")){ImGui::End();return;}ImGui::TextDisabled("DEBUG SESSION");ImGui::SameLine();ImGui::TextColored(s.attached?ImVec4(.25f,.8f,.5f,1):ImVec4(.65f,.68f,.73f,1),s.attached?"CONNECTÉ":"EN ATTENTE");ImGui::Separator();if(!s.attached){if(ImGui::Button("Attacher à une session")){s.attached=true;s.messages.push_back("Interface debugger attachée. Le protocole runtime reste à connecter.");}}else{if(ImGui::Button(s.paused?"Reprendre":"Pause"))s.paused=!s.paused;ImGui::SameLine();if(ImGui::Button("Détacher")){s.attached=false;s.paused=false;}}ImGui::SameLine();ImGui::Checkbox("Pause sur erreur",&s.break_on_error);ImGui::Separator();ImGui::InputTextWithHint("##debug_filter","Filtrer les messages…",s.filter,sizeof(s.filter));ImGui::BeginChild("##debug_log",ImVec2(0,0),true);for(const auto&m:s.messages){if(s.filter[0]&&m.find(s.filter)==std::string::npos)continue;ImGui::BulletText("%s",m.c_str());}ImGui::EndChild();ImGui::End();}
}
