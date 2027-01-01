#include "editor/terrain/editor_terrain.h"
#include "scene/3d/terrain/terrain_3d.h"
#include "scene/3d/terrain/terrain_data.h"
#include "scene/main/node.h"
#include "imgui.h"
#include <algorithm>
#include <cmath>

namespace mex::editor {
namespace {
std::vector<float> snapshot(const Ref<TerrainData> &data) {
    const auto &source = data->get_heights();
    return std::vector<float>(source.begin(), source.end());
}
void restore(const Ref<TerrainData> &data, const std::vector<float> &values) {
    const int width = data->get_width();
    const int depth = data->get_depth();
    if (values.size() != static_cast<size_t>(width) * static_cast<size_t>(depth)) return;
    for (int z = 0; z < depth; ++z)
        for (int x = 0; x < width; ++x)
            data->set_height(x, z, values[static_cast<size_t>(z) * width + x]);
}
void commit(TerrainEditorState &state, const Ref<TerrainData> &data, std::vector<float> before) {
    TerrainHistoryEntry entry;
    entry.before = std::move(before);
    entry.after = snapshot(data);
    if (entry.before == entry.after) return;
    state.undo_stack.push_back(std::move(entry));
    if (state.undo_stack.size() > 64) state.undo_stack.erase(state.undo_stack.begin());
    state.redo_stack.clear();
}
void apply_brush(TerrainEditorState &state, const Ref<TerrainData> &data, int mode) {
    const int width = data->get_width(), depth = data->get_depth();
    if (width <= 0 || depth <= 0 || state.brush_radius <= 0.0f) return;
    auto before = snapshot(data);
    const int radius = static_cast<int>(std::ceil(state.brush_radius));
    const int min_x = std::max(0, state.sample_x - radius), max_x = std::min(width - 1, state.sample_x + radius);
    const int min_z = std::max(0, state.sample_z - radius), max_z = std::min(depth - 1, state.sample_z + radius);
    for (int z = min_z; z <= max_z; ++z) {
        for (int x = min_x; x <= max_x; ++x) {
            const float dx = static_cast<float>(x - state.sample_x);
            const float dz = static_cast<float>(z - state.sample_z);
            const float distance = std::sqrt(dx * dx + dz * dz);
            if (distance > state.brush_radius) continue;
            const float falloff = 1.0f - distance / state.brush_radius;
            const float current = static_cast<float>(data->get_height(x, z));
            if (mode == 0) data->set_height(x, z, current + state.brush_strength * falloff);
            else if (mode == 1) data->set_height(x, z, current - state.brush_strength * falloff);
            else {
                float sum = 0.0f;
                int count = 0;
                for (int oz = -1; oz <= 1; ++oz) for (int ox = -1; ox <= 1; ++ox) {
                    const int sx = x + ox, sz = z + oz;
                    if (sx >= 0 && sz >= 0 && sx < width && sz < depth) { sum += static_cast<float>(data->get_height(sx, sz)); ++count; }
                }
                const float average = count ? sum / static_cast<float>(count) : current;
                data->set_height(x, z, current + (average - current) * std::clamp(state.brush_strength * 0.1f * falloff, 0.0f, 1.0f));
            }
        }
    }
    commit(state, data, std::move(before));
}
}

void draw_terrain_editor(TerrainEditorState &s, Node *selected) {
    if (!ImGui::Begin("Terrain 3D###TerrainEditor")) { ImGui::End(); return; }
    Terrain3D *terrain = Object::cast_to<Terrain3D>(selected);
    ImGui::TextDisabled("TERRAIN WORKSPACE · DONNÉES, SCULPTURE ET HISTORIQUE");
    if (!terrain) { ImGui::TextWrapped("Sélectionnez un nœud Terrain3D dans l'arbre de scène."); ImGui::End(); return; }
    Ref<TerrainData> data = terrain->get_terrain_data();
    if (data.is_null()) { ImGui::TextWrapped("Aucune ressource TerrainData n'est assignée."); ImGui::End(); return; }
    if (s.history_target != terrain || s.history_data != data.ptr()) {
        s.undo_stack.clear(); s.redo_stack.clear(); s.point_edit_active = false; s.point_edit_before.clear();
        s.history_target = terrain; s.history_data = data.ptr();
    }
    const int width = data->get_width(), depth = data->get_depth();
    ImGui::Text("%d × %d échantillons | %d chunks", width, depth, terrain->get_chunk_count());
    int chunk = terrain->get_chunk_size();
    if (ImGui::SliderInt("Taille des chunks", &chunk, 8, 128)) terrain->set_chunk_size(chunk);
    if (ImGui::Button("Reconstruire les chunks")) terrain->regenerate();
    ImGui::SameLine();
    if (ImGui::Button("Annuler") && !s.undo_stack.empty()) {
        TerrainHistoryEntry entry = std::move(s.undo_stack.back()); s.undo_stack.pop_back();
        restore(data, entry.before); s.redo_stack.push_back(std::move(entry)); terrain->regenerate();
    }
    ImGui::SameLine();
    if (ImGui::Button("Rétablir") && !s.redo_stack.empty()) {
        TerrainHistoryEntry entry = std::move(s.redo_stack.back()); s.redo_stack.pop_back();
        restore(data, entry.after); s.undo_stack.push_back(std::move(entry)); terrain->regenerate();
    }
    ImGui::TextDisabled("Historique : %d annulation(s), %d rétablissement(s)", (int)s.undo_stack.size(), (int)s.redo_stack.size());
    ImGui::Separator();
    if (ImGui::CollapsingHeader("Génération procédurale", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::SliderFloat("Amplitude", &s.noise_amplitude, 0.1f, 100.0f);
        ImGui::SliderFloat("Fréquence", &s.noise_frequency, 0.001f, 0.2f, "%.3f");
        ImGui::InputInt("Graine", &s.noise_seed);
        if (ImGui::Button("Générer le relief")) { auto before = snapshot(data); data->generate_noise(s.noise_seed, s.noise_amplitude, s.noise_frequency); commit(s, data, std::move(before)); terrain->regenerate(); }
    }
    ImGui::Separator();
    ImGui::Text("Sculpture de hauteur");
    ImGui::SliderFloat("Rayon", &s.brush_radius, 0.5f, 32.0f);
    ImGui::SliderFloat("Intensité", &s.brush_strength, 0.01f, 10.0f);
    const char *modes[] = {"Relever", "Abaisser", "Lisser"};
    ImGui::Combo("Mode de brosse", &s.brush_mode, modes, 3);
    s.sample_x = std::clamp(s.sample_x, 0, std::max(0, width - 1));
    s.sample_z = std::clamp(s.sample_z, 0, std::max(0, depth - 1));
    ImGui::SliderInt("Échantillon X", &s.sample_x, 0, std::max(0, width - 1));
    ImGui::SliderInt("Échantillon Z", &s.sample_z, 0, std::max(0, depth - 1));
    float height = static_cast<float>(data->get_height(s.sample_x, s.sample_z));
    const bool point_changed = ImGui::DragFloat("Hauteur ponctuelle", &height, 0.1f);
    if (ImGui::IsItemActivated()) {
        s.point_edit_before = snapshot(data);
        s.point_edit_original_height = height;
        s.point_edit_active = true;
    }
    if (point_changed && data->set_height(s.sample_x, s.sample_z, height)) terrain->regenerate();
    if (s.point_edit_active && ImGui::IsItemDeactivatedAfterEdit()) {
        const size_t index = static_cast<size_t>(s.sample_z) * static_cast<size_t>(width) + static_cast<size_t>(s.sample_x);
        if (index < s.point_edit_before.size()) s.point_edit_before[index] = s.point_edit_original_height;
        commit(s, data, std::move(s.point_edit_before));
        s.point_edit_active = false;
    }
    if (ImGui::Button("Appliquer la brosse")) { apply_brush(s, data, s.brush_mode); terrain->regenerate(); }
    ImGui::TextWrapped("La brosse agit sur les échantillons de TerrainData. Le pinceau interactif directement sous le curseur du viewport, les couches de matériaux et la génération automatique de collision ne sont pas encore reliés.");
    ImGui::End();
}
}
