#include "editor/import/editor_import_dock.h"
#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"
#include <algorithm>
namespace mex::editor {
void draw_import_dock(ImportDockState &s) {
 if (!ImGui::Begin("Importation###ImportDock")) { ImGui::End(); return; }
 ImGui::TextDisabled("ASSET PIPELINE"); ImGui::SameLine(); ImGui::Text("%zu ressource(s) en attente",s.items.size()); ImGui::Separator();
 ImGui::SetNextItemWidth(-92); ImGui::InputTextWithHint("##import_path","Chemin du fichier à importer…",&s.path_buffer); ImGui::SameLine();
 if(ImGui::Button("Ajouter")&&!s.path_buffer.empty()){ auto it=std::find_if(s.items.begin(),s.items.end(),[&](const ImportItem&i){return i.path==s.path_buffer;}); if(it==s.items.end())s.items.push_back({s.path_buffer,true,true}); s.path_buffer.clear(); }
 ImGui::Spacing(); ImGui::BeginChild("##import_queue",ImVec2(0,ImGui::GetContentRegionAvail().y*0.58f),true);
 if(s.items.empty()){ ImGui::Spacing(); ImGui::TextDisabled("Déposez des fichiers depuis le dock Fichiers ou ajoutez un chemin ci-dessus."); ImGui::Dummy(ImVec2(0,18)); ImGui::TextDisabled("Textures  ·  Modèles  ·  Audio  ·  Polices"); }
 for(int i=0;i<(int)s.items.size();++i){ImGui::PushID(i); bool sel=s.selected==i; if(ImGui::Selectable(s.items[i].path.c_str(),sel)){s.selected=i;} ImGui::SameLine(ImGui::GetContentRegionAvail().x-42); if(ImGui::SmallButton("×")){s.items.erase(s.items.begin()+i);if(s.selected>=i)s.selected=-1;ImGui::PopID();break;} ImGui::PopID();}
 if(ImGui::BeginDragDropTarget()){if(const ImGuiPayload*p=ImGui::AcceptDragDropPayload("MEX_FILE")){std::string path((const char*)p->Data);s.items.push_back({path,true,true});}ImGui::EndDragDropTarget();} ImGui::EndChild();
 ImGui::Separator(); ImGui::Text("Paramètres d'importation"); ImGui::Checkbox("Générer les mipmaps",&s.generate_mipmaps); ImGui::SameLine(); ImGui::Checkbox("Compression des textures",&s.compress_textures); ImGui::Checkbox("Générer les niveaux de détail (LOD)",&s.generate_lods); ImGui::SliderFloat("Qualité",&s.quality,0.1f,1.0f,"%.2f");
 ImGui::Checkbox("Options avancées",&s.show_advanced); if(s.show_advanced){ImGui::Indent();ImGui::TextDisabled("Les options spécifiques aux formats seront proposées par les importeurs enregistrés.");ImGui::Unindent();}
 ImGui::Spacing(); ImGui::BeginDisabled(s.items.empty()); if(ImGui::Button("Préparer la réimportation",ImVec2(-1,0))){for(auto &item:s.items)item.reimport=true;} ImGui::EndDisabled();
 ImGui::End();
}
}
