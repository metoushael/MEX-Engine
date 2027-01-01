#include "scene/physics/joints/hinge_joint_3d.h"
#include "scene/3d/deformable_body_3d.h"
#include "scene/animation/physical_animation_controller.h"
#include "editor/physics/editor_physics.h"
#include "scene/3d/physics_body_3d.h"
#include "scene/main/node.h"
#include "imgui.h"

namespace mex::editor {
void draw_physics_editor(PhysicsEditorState &s, Node *selected) {
    if(!ImGui::Begin("Physique 3D###PhysicsEditor")){ImGui::End();return;}
    ImGui::TextDisabled("INSPECTEUR PHYSIQUE — API RUNTIME");
    if(auto *object=Object::cast_to<CollisionObject3D>(selected)) {
        PhysicsServer3D::SpaceStats stats;
        auto *server=PhysicsServer3D::get_singleton();
        if(server && server->object_get_space_stats(object->get_rid(),stats)) {
            if(ImGui::CollapsingHeader("Profil de simulation",ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::Text("Corps : %zu | sommeil : %zu",stats.bodies,stats.sleeping_bodies);
                ImGui::Text("Paires AABB : %zu",stats.broad_phase_pairs);
                ImGui::Text("Manifolds : %zu | points : %zu",stats.manifolds,stats.contact_points);
                ImGui::Text("Dernier pas hors callbacks : %.3f ms",stats.step_ms);
            }
        }
        if(ImGui::CollapsingHeader("Filtrage des collisions")) {
            int layer=object->get_collision_layer(), mask=object->get_collision_mask();
            if(ImGui::InputInt("Couche (bits)",&layer)) object->set_collision_layer(layer);
            if(ImGui::InputInt("Masque (bits)",&mask)) object->set_collision_mask(mask);
            for(int i=1;i<=32;++i) {
                ImGui::PushID(i);
                bool l=object->get_collision_layer_value(i), m=object->get_collision_mask_value(i);
                if(ImGui::Checkbox("Couche",&l)) object->set_collision_layer_value(i,l);
                ImGui::SameLine();
                if(ImGui::Checkbox("Masque",&m)) object->set_collision_mask_value(i,m);
                ImGui::SameLine(); ImGui::Text("%d",i);
                ImGui::PopID();
            }
        }
    }
    if(auto *joint=Object::cast_to<HingeJoint3D>(selected)) {
        ImGui::Text("Charniere : %s",joint->is_joint_valid()?"active":"incomplete");
        bool limit=joint->is_limit_enabled(), motor=joint->is_motor_enabled();
        if(ImGui::Checkbox("Limites angulaires",&limit)) joint->set_limit_enabled(limit);
        float lo=joint->get_lower_limit(), hi=joint->get_upper_limit();
        if(ImGui::DragFloat("Angle minimum (rad)",&lo,.01f,-3.14159f,hi)) joint->set_lower_limit(lo);
        if(ImGui::DragFloat("Angle maximum (rad)",&hi,.01f,lo,3.14159f)) joint->set_upper_limit(hi);
        if(ImGui::Checkbox("Moteur",&motor)) joint->set_motor_enabled(motor);
        float speed=joint->get_motor_speed(), torque=joint->get_max_torque();
        if(ImGui::DragFloat("Vitesse cible (rad/s)",&speed,.05f)) joint->set_motor_speed(speed);
        if(ImGui::DragFloat("Couple maximal",&torque,.1f,0,10000)) joint->set_max_torque(torque);
        ImGui::End(); return;
    }
    if(auto *deform=Object::cast_to<DeformableBody3D>(selected)) {
        const char *modes[]={"Corde","Tissu","Volume"};
        int mode=deform->get_mode(), width=deform->get_width(), height=deform->get_height();
        if(ImGui::Combo("Simulation",&mode,modes,3)) deform->set_mode(mode);
        if(ImGui::InputInt("Largeur",&width)) deform->set_width(width);
        if(ImGui::InputInt("Hauteur",&height)) deform->set_height(height);
        float compliance=deform->get_compliance();
        if(ImGui::DragFloat("Compliance",&compliance,.0001f,0,1,"%.5f")) deform->set_compliance(compliance);
        bool pin=deform->is_pin_top(), floor=deform->is_floor_enabled();
        if(ImGui::Checkbox("Fixer le bord",&pin)) deform->set_pin_top(pin);
        if(ImGui::Checkbox("Sol local",&floor)) deform->set_floor_enabled(floor);
        if(ImGui::Button("Reinitialiser")) deform->reset_simulation();
        ImGui::End(); return;
    }
    if(auto *controller=Object::cast_to<PhysicalAnimationController>(selected)) {
        float weight=controller->get_physical_weight(), stiffness=controller->get_stiffness(), damping=controller->get_damping();
        if(ImGui::SliderFloat("Poids physique",&weight,0,1)) controller->set_physical_weight(weight);
        if(ImGui::DragFloat("Raideur",&stiffness,.1f,0,1000)) controller->set_stiffness(stiffness);
        if(ImGui::DragFloat("Amortissement",&damping,.1f,0,1000)) controller->set_damping(damping);
        ImGui::End(); return;
    }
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
