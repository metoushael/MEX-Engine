#include "scene/animation/animation_player.h"
#include "scene/animation/animation_tree.h"

#include <cassert>

int main() {
	AnimationPlayer player;
	AnimationTree tree;
	player.add_animation("idle", 1.0, true);
	player.add_animation("run", 0.5, true);
	player.add_child(&tree);
	assert(tree.add_state("idle"));
	assert(tree.add_state("run"));
	assert(tree.set_initial_state("idle"));
	assert(tree.add_transition("idle", "run", "speed", 0.5f, true, 0.2f));
	assert(tree.set_parameter("speed", 0.75f));
	assert(tree.get_current_state() == "idle");
	assert(tree.advance(1.0 / 60.0));
	assert(tree.get_current_state() == "run");
	assert(player.is_playing());
	assert(player.get_current_animation() == "run");
	assert(!tree.add_transition("missing", "run", "speed", 0.0f));
	tree.set_active(false);
	assert(!tree.advance(1.0 / 60.0));
	tree.set_active(true);
	assert(tree.add_blend_space_sample_1d(0.0f, "idle"));
	assert(tree.add_blend_space_sample_1d(1.0f, "run"));
	tree.set_blend_position_1d(0.5f);
	tree.set_blend_space_1d_active(true);
	assert(tree.advance(1.0 / 60.0));
	return 0;
}
