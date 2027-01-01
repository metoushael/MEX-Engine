#pragma once
#include <vector>
class Node;
class TerrainData;
namespace mex::editor {
struct TerrainHistoryEntry {
    std::vector<float> before;
    std::vector<float> after;
};
struct TerrainEditorState {
    float brush_radius=4.0f;
    float brush_strength=1.0f;
    float noise_amplitude=12.0f;
    float noise_frequency=0.035f;
    int noise_seed=42;
    int selected_chunk_size=32;
    int brush_mode=0; // 0: relever, 1: abaisser, 2: lisser
    int sample_x=0;
    int sample_z=0;
    float point_edit_original_height=0.0f;
    bool point_edit_active=false;
    std::vector<float> point_edit_before;
    Node *history_target=nullptr;
    TerrainData *history_data=nullptr;
    std::vector<TerrainHistoryEntry> undo_stack;
    std::vector<TerrainHistoryEntry> redo_stack;
};
void draw_terrain_editor(TerrainEditorState &state, Node *selected);
}
