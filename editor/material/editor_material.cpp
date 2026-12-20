#include "editor/material/editor_material.h"
#include "scene/3d/visual_3d.h"
#include "scene/main/node.h"
#include "scene/resources/material.h"
#include "imgui.h"
#include <algorithm>

namespace mex::editor {
void draw_material_editor(MaterialEditorState &s, Node *selected) {
    if (!ImGui::Begin("Éditeur de matériau###MaterialEditor")) { ImGui::End(); return; }
    ImGui::TextDisabled("MATERIAL WORKSPACE · PBR");
    MeshInstance3D *mesh = Object::cast_to<MeshInstance3D>(selected);
    Ref<StandardMaterial3D> owned_material;
    StandardMaterial3D *material = nullptr;
    if (mesh) {
        Ref<Material> current = mesh->get_material_override();
        material = Object::cast_to<StandardMaterial3D>(current.ptr());
        if (!material) {
            owned_material.instantiate();
            mesh->set_material_override(owned_material);
            material = owned_material.ptr();
        }
        const Color albedo = material->get_albedo_color();
        s.base_color[0] = albedo.r; s.base_color[1] = albedo.g; s.base_color[2] = albedo.b; s.base_color[3] = albedo.a;
        s.metallic = static_cast<float>(material->get_metallic());
        s.roughness = static_cast<float>(material->get_roughness());
        s.emission = static_cast<float>(material->get_emission_energy());
        s.two_sided = material->get_cull_mode() == StandardMaterial3D::CULL_DISABLED;
    }
    ImGui::Separator();
    if (!mesh) ImGui::TextWrapped("Sélectionnez un MeshInstance3D pour appliquer les paramètres à son material_override.");
    else ImGui::Text("Cible : %s", mesh->get_name().c_str());
    ImGui::BeginChild("##material_preview", ImVec2(ImGui::GetContentRegionAvail().x, 150), true);
    ImVec2 p = ImGui::GetCursorScreenPos(), size = ImGui::GetContentRegionAvail();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), IM_COL32(24, 29, 38, 255), 8);
    ImVec2 center(p.x + size.x * 0.5f, p.y + size.y * 0.5f);
    draw->AddCircleFilled(center, 46, ImGui::ColorConvertFloat4ToU32(ImVec4(s.base_color[0], s.base_color[1], s.base_color[2], 1)), 64);
    draw->AddCircle(center, 46, IM_COL32(210, 220, 235, 100), 64, 1.5f);
    ImGui::Dummy(ImVec2(0, 112));
    ImGui::EndChild();
    ImGui::Spacing();
    ImGui::ColorEdit4("Couleur de base", s.base_color);
    ImGui::SliderFloat("Metallic", &s.metallic, 0.0f, 1.0f);
    ImGui::SliderFloat("Roughness", &s.roughness, 0.0f, 1.0f);
    ImGui::SliderFloat("Énergie d'émission", &s.emission, 0.0f, 8.0f);
    ImGui::Checkbox("Double face", &s.two_sided);
    if (material) {
        material->set_albedo_color(Color(s.base_color[0], s.base_color[1], s.base_color[2], s.base_color[3]));
        material->set_metallic(std::clamp(s.metallic, 0.0f, 1.0f));
        material->set_roughness(std::clamp(s.roughness, 0.0f, 1.0f));
        material->set_emission(Color(1.0f, 1.0f, 1.0f, 1.0f));
        material->set_emission_energy(std::clamp(s.emission, 0.0f, 8.0f));
        material->set_cull_mode(s.two_sided ? StandardMaterial3D::CULL_DISABLED : StandardMaterial3D::CULL_BACK);
    }
    ImGui::Separator();
    ImGui::TextDisabled("Le matériau standard est appliqué au MeshInstance3D sélectionné via Material::RID et le rendu du moteur. Les textures, le normal mapping, l'alpha clip et le workflow Specular ne sont pas encore pris en charge par StandardMaterial3D.");
    ImGui::End();
}
}
