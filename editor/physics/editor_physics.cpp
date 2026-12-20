#include "editor/physics/editor_physics.h"
#include "scene/3d/physics_body_3d.h"
#include "scene/main/node.h"
#include "imgui.h"

namespace mex::editor {
void draw_physics_editor(PhysicsEditorState &s, Node *selected) {
    if(!ImGui::Begin("Physique 3D###PhysicsEditor")){ImGui::End();return;}
    ImGui::TextDisabled("INSPECTEUR PHYSIQUE — API RUNTIME");
    if(RigidBody3D *body=Object::cast_to<RigidBody3D>(selected)) {
        float mass=body->get_mass(), gravity=body->get_gravity_scale(), friction=body->get_friction(), bounce=body->get_bounce();
        if(ImGui::DragFloat("Masse (kg)",&mass,0.05f,0.01f,10000.0f)) body->set_mass(mass);
        if(ImGui::SliderFloat("Échelle de gravité",&gravity,-4.0f,4.0f)) body->set_gravity_scale(gravity);
        if(ImGui::SliderFloat("Friction",&friction,0.0f,2.0f)) body->set_friction(friction);
        if(ImGui::SliderFloat("Rebond",&bounce,0.0f,1.0f)) body->set_bounce(bounce);
        bool freeze=body->is_freeze_enabled(); if(ImGui::Checkbox("Geler le corps",&freeze)) body->set_freeze(freeze);
        bool ccd=body->is_continuous_collision_detection_enabled(); if(ImGui::Checkbox("Détection continue (CCD)",&ccd)) body->set_continuous_collision_detection_enabled(ccd);
        bool sleep=body->is_able_to_sleep(); if(ImGui::Checkbox("Autoriser le sommeil",&sleep)) body->set_can_sleep(sleep);
        bool contacts=body->is_contact_monitor_enabled(); if(ImGui::Checkbox("Surveillance des contacts",&contacts)) body->set_contact_monitor(contacts);
        ImGui::Separator();
        Vector3 lv=body->get_linear_velocity();
        ImGui::Text("Vitesse linéaire : %.2f / %.2f / %.2f",lv.x,lv.y,lv.z);
        ImGui::Text("État : %s",body->is_sleeping()?"endormi":"actif");
        ImGui::SliderFloat("Impulsion verticale",&s.impulse,0.1f,100.0f);
        if(ImGui::Button("Appliquer une impulsion vers le haut")) body->apply_central_impulse(Vector3(0,s.impulse,0));
        ImGui::SameLine();
        if(ImGui::Button("Réveiller")) body->wake_up();
    } else if(CharacterBody3D *body=Object::cast_to<CharacterBody3D>(selected)) {
        Vector3 v=body->get_velocity();
        ImGui::Text("Vitesse : %.2f / %.2f / %.2f",v.x,v.y,v.z);
        ImGui::Text("Sol : %s | Mur : %s | Plafond : %s",body->is_on_floor()?"oui":"non",body->is_on_wall()?"oui":"non",body->is_on_ceiling()?"oui":"non");
        ImGui::Text("Collisions de glissement : %d",body->get_slide_collision_count());
        ImGui::TextWrapped("CharacterBody3D est contrôlé par le gameplay : le script ou le contrôleur doit définir velocity puis appeler move_and_slide() pendant le pas physique.");
    } else if(StaticBody3D *body=Object::cast_to<StaticBody3D>(selected)) {
        float friction=body->get_friction(), bounce=body->get_bounce();
        if(ImGui::SliderFloat("Friction",&friction,0.0f,2.0f)) body->set_friction(friction);
        if(ImGui::SliderFloat("Rebond",&bounce,0.0f,1.0f)) body->set_bounce(bounce);
        ImGui::TextWrapped("StaticBody3D ne subit pas la gravité. Ajoutez un CollisionShape3D enfant pour que sa géométrie participe aux collisions.");
    } else {
        ImGui::TextWrapped("Sélectionnez un RigidBody3D, CharacterBody3D ou StaticBody3D. Les paramètres affichés modifient directement l'objet sélectionné.");
    }
    ImGui::End();
}
}
