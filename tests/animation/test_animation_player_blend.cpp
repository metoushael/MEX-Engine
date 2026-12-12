#include "scene/2d/node_2d.h"
#include "scene/animation/animation_player.h"

#include <cassert>

int main() {
	Node root;
	Node2D target;
	AnimationPlayer player;
	root.add_child(&target);
	root.add_child(&player);
	player.add_animation("left", 1.0f, true);
	player.add_animation("right", 2.0f, true);
	player.track_insert_key("left", "Target:position", 0.0f, Variant(Vector2(0, 0)));
	player.track_insert_key("left", "Target:position", 1.0f, Variant(Vector2(10, 0)));
	player.track_insert_key("right", "Target:position", 0.0f, Variant(Vector2(10, 0)));
	player.track_insert_key("right", "Target:position", 2.0f, Variant(Vector2(30, 0)));
	player.apply_blend({{"left", 0.5f}, {"right", 0.5f}}, 0.5f);
	assert(target.get_position().is_equal_approx(Vector2(10, 0)));
	return 0;
}
