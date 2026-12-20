#pragma once
class Node;
namespace mex::editor {
struct PhysicsEditorState { float impulse=5.0f; };
void draw_physics_editor(PhysicsEditorState &state, Node *selected);
}
