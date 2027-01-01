#include "scene/animation/animation_player.h"
#include "scene/3d/visual_3d.h"
#include <cassert>
int main() {
    AnimationPlayer player;
    player.add_animation("walk", 2, true);
    assert(player.set_animation_marker("walk", "step", .5f));
    assert(!player.set_animation_marker("walk", "outside", 3));
    assert(!player.set_animation_marker("missing", "step", 0));
    assert(player.get_animation_markers("walk").has(Variant("step")));
    assert(player.remove_animation_marker("walk", "step"));
    assert(!player.remove_animation_marker("walk", "step"));
    MeshInstance3D mesh;
    Array rows, row;
    row.push_back(Variant(Vector2(2, .75f)));
    row.push_back(Variant(Vector2(3, .25f)));
    rows.push_back(Variant(row));
    mesh.set_skin_weights(rows);
    assert(mesh.get_skin_weight(0, 2) == .75f);
    assert(mesh.get_skin_weight(0, 9) == 0);
    Array copy=mesh.get_skin_weights();
    assert(copy.size()==1 && copy[0].as_array().size()==2);
}
