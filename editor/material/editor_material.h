#pragma once
class Node;
namespace mex::editor {
struct MaterialEditorState {
    float base_color[4]{0.72f,0.72f,0.72f,1.0f};
    float metallic=0.0f;
    float roughness=0.55f;
    float emission=0.0f;
    float normal_scale=1.0f;
    bool alpha_clip=false;
    bool two_sided=false;
    int workflow=0;
};
void draw_material_editor(MaterialEditorState &state, Node *selected);
}
