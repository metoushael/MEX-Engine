#include "scene/3d/node_3d.h"
#include "scene/animation/animation_player.h"

#include <cassert>

int main() {
	Node3D root;
	Node3D target;
	AnimationPlayer player;
	root.add_child(&target);
	root.add_child(&player);
	player.add_animation("walk", 1.0f, true);
	player.track_insert_key("walk", "Target:position", 0.0f, Variant(Vector3(0, 0, 0)));
	player.track_insert_key("walk", "Target:position", 1.0f, Variant(Vector3(4, 0, 0)));
	player.set_root_motion_track("Target:position");
	player.play("walk");
	player.advance(0.25);
	assert(player.get_root_motion_delta().is_equal_approx(Vector3(1, 0, 0)));
	assert(target.get_position().is_equal_approx(Vector3()));
	player.advance(0.25);
	assert(player.get_root_motion_delta().is_equal_approx(Vector3(1, 0, 0)));
	assert(target.get_position().is_equal_approx(Vector3()));
	player.advance(0.75);
	assert(player.get_root_motion_delta().is_equal_approx(Vector3(3, 0, 0)));
	player.advance(2.25);
	assert(player.get_root_motion_delta().is_equal_approx(Vector3(9, 0, 0)));
	player.add_animation("blend_a", 1.0f, true);
	player.add_animation("blend_b", 1.0f, true);
	player.track_insert_key("blend_a", "Target:position", 0.0f, Variant(Vector3()));
	player.track_insert_key("blend_a", "Target:position", 1.0f, Variant(Vector3(4, 0, 0)));
	player.track_insert_key("blend_b", "Target:position", 0.0f, Variant(Vector3()));
	player.track_insert_key("blend_b", "Target:position", 1.0f, Variant(Vector3(8, 0, 0)));
	player.apply_blend({ { "blend_a", 0.25f }, { "blend_b", 0.75f } }, 0.25f);
	player.apply_blend({ { "blend_a", 0.25f }, { "blend_b", 0.75f } }, 0.5f);
	assert(player.get_root_motion_delta().is_equal_approx(Vector3(1.75f, 0, 0)));
	player.apply_blend({ { "blend_a", 0.25f }, { "blend_b", 0.75f } }, 0.25f);
	assert(player.get_root_motion_delta().is_equal_approx(Vector3(5.25f, 0, 0)));
	return 0;
}
