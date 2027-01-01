#pragma once
class Node;
namespace mex::editor {
struct NavigationEditorState { unsigned int polygon_id=1; float half_extent=10.0f; float target_x=5.0f; float target_z=5.0f; };
void draw_navigation_editor(NavigationEditorState &state, Node *selected);
}
