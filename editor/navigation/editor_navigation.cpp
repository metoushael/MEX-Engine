#include "editor/navigation/editor_navigation.h"
#include "scene/navigation/navigation_region_3d.h"
#include "scene/navigation/navigation_agent_3d.h"
#include "scene/main/node.h"
#include "core/variant/variant.h"
#include "imgui.h"
#include <algorithm>

namespace mex::editor {
void draw_navigation_editor(NavigationEditorState &s, Node *selected) {
    if(!ImGui::Begin("Navigation 3D###NavigationEditor")){ImGui::End();return;}
    NavigationRegion3D *region=Object::cast_to<NavigationRegion3D>(selected);
    NavigationAgent3D *agent=Object::cast_to<NavigationAgent3D>(selected);
    ImGui::TextDisabled("NAVIGATION — REGION POLYGONALE XZ");
    if(region) {
        ImGui::Text("Révision du maillage : %llu",(unsigned long long)region->get_navigation_revision());
        int polygon_id = (int)s.polygon_id;
        if (ImGui::InputInt("ID du polygone", &polygon_id)) s.polygon_id = (unsigned int)std::max(1, polygon_id);
        ImGui::SliderFloat("Demi-étendue", &s.half_extent, 1.0f, 500.0f);
        if(ImGui::Button("Créer une surface rectangulaire")) {
            const float h=s.half_extent;
            Array vertices;
            vertices.push_back(Vector3(-h,0,-h)); vertices.push_back(Vector3(h,0,-h));
            vertices.push_back(Vector3(h,0,h)); vertices.push_back(Vector3(-h,0,h));
            region->add_navigation_polygon(s.polygon_id,vertices);
            ++s.polygon_id;
        }
        if(ImGui::Button("Activer le dernier ID")) region->set_navigation_polygon_enabled(s.polygon_id>1?s.polygon_id-1:1,true);
        ImGui::SameLine();
        if(ImGui::Button("Supprimer le dernier ID")) region->remove_navigation_polygon(s.polygon_id>1?s.polygon_id-1:1);
        ImGui::Separator();
        ImGui::TextWrapped("Les régions actuelles utilisent des polygones sur le plan local XZ. La génération automatique de NavMesh depuis les meshes, le baking, les liens et l'évitement multi-agents ne sont pas encore implémentés.");
        ImGui::TextWrapped("Pour vérifier un chemin, utilisez un NavigationAgent3D enfant/associé à cette région et contrôlez que départ et cible sont à l'intérieur d'un polygone actif.");
    } else if(agent) {
        Vector3 target=agent->get_target_position();
        float x=target.x,z=target.z;
        if(ImGui::DragFloat("Cible X",&x,0.1f) || ImGui::DragFloat("Cible Z",&z,0.1f)) agent->set_target_position(Vector3(x,target.y,z));
        float speed=agent->get_speed();
        if(ImGui::SliderFloat("Vitesse",&speed,0.1f,30.0f)) agent->set_speed(speed);
        Vector3 next=agent->get_next_path_position(), desired=agent->get_desired_velocity();
        ImGui::Text("Prochaine position : %.2f, %.2f, %.2f",next.x,next.y,next.z);
        ImGui::Text("Vitesse souhaitée : %.2f, %.2f, %.2f",desired.x,desired.y,desired.z);
        ImGui::Text("Navigation terminée : %s",agent->is_navigation_finished()?"oui":"non");
        ImGui::TextWrapped("L'agent calcule le chemin et la vitesse souhaitée ; le contrôleur du personnage doit appliquer cette vitesse au corps physique.");
    } else {
        ImGui::TextWrapped("Sélectionnez un NavigationRegion3D pour créer et gérer des polygones, ou un NavigationAgent3D pour tester une cible et consulter le chemin calculé.");
    }
    ImGui::End();
}
}
