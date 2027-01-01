#include "scene/animation/animation_player.h"
#include "scene/animation/animation_tree.h"

#include <cassert>
#include <cmath>

int main() {
	AnimationPlayer *player = memnew(AnimationPlayer);
	AnimationTree tree;
	player->add_animation("idle", 1.0, true);
	player->add_animation("run", 0.5, true);
	player->add_child(&tree);
	assert(tree.add_state("idle"));
	assert(tree.add_state("run"));
	assert(tree.set_initial_state("idle"));
	assert(tree.add_transition("idle", "run", "speed", 0.5f, true, 0.2f));
	assert(tree.add_blend_space_sample_1d(0.0f, "idle"));
	assert(tree.add_blend_space_sample_1d(1.0f, "run"));
	assert(tree.add_blend_space_sample_2d(0.0f, 0.0f, "idle"));
	assert(tree.add_blend_space_sample_2d(1.0f, 0.0f, "run"));
	const auto weights_1d = tree.get_blend_space_1d().evaluate(0.25f);
	assert(weights_1d.size() == 2 && std::fabs(weights_1d[0].weight - 0.75f) < 1e-5f);
	const auto weights_2d = tree.get_blend_space_2d().evaluate(0.5f, 0.0f);
	assert(weights_2d.size() == 2 && std::fabs(weights_2d[0].weight + weights_2d[1].weight - 1.0f) < 1e-5f);
	assert(tree.get_state_machine().state_names().size() == 2);
	assert(tree.get_state_machine().transition_list().size() == 1);
	AnimationTree restored_tree;
	restored_tree.set_state_machine_data(tree.get_state_machine_data());
	assert(restored_tree.get_state_machine().state_names().size() == 2);
	assert(restored_tree.get_state_machine().transition_list().size() == 1);
	assert(restored_tree.get_current_state() == tree.get_current_state());
	assert(restored_tree.get_blend_space_1d().sample_list().size() == 2);
	assert(restored_tree.get_blend_space_2d().sample_list().size() == 2);
	const auto &restored_transition = restored_tree.get_state_machine().transition_list().front();
	assert(restored_transition.from == "idle" && restored_transition.to == "run" && restored_transition.parameter == "speed");
	assert(restored_transition.threshold == 0.5f && restored_transition.greater_equal && restored_transition.cross_fade == 0.2f);
	assert(restored_tree.get_blend_space_1d().sample_list()[1].position == 1.0f);
	assert(restored_tree.get_blend_space_2d().sample_list()[1].x == 1.0f);
	Dictionary invalid_state_data;
	Array invalid_states;
	invalid_states.push_back(Variant("only_state"));
	invalid_state_data[Variant("states")] = Variant(invalid_states);
	invalid_state_data[Variant("initial_state")] = Variant("missing_state");
	restored_tree.set_state_machine_data(invalid_state_data);
	assert(restored_tree.get_state_machine().state_names().size() == 2); // invalid data is rejected atomically
	assert(restored_tree.remove_transition("idle", "run", "speed"));
	assert(restored_tree.get_state_machine().transition_list().empty());
	assert(restored_tree.remove_blend_space_sample_1d("idle"));
	assert(restored_tree.remove_blend_space_sample_2d("run"));
	assert(restored_tree.get_blend_space_1d().sample_list().size() == 1);
	assert(restored_tree.get_blend_space_2d().sample_list().size() == 1);
	assert(tree.set_parameter("speed", 0.75f));
	assert(tree.get_current_state() == "idle");
	assert(tree.advance(1.0 / 60.0));
	assert(tree.get_current_state() == "run");
	assert(tree.get_initial_state() == "idle");
	assert(player->is_playing());
	assert(player->get_current_animation() == "run");
	const double run_position = player->get_current_animation_position();
	assert(tree.advance(1.0 / 60.0));
	assert(player->get_current_animation_position() > run_position);
	const Dictionary runtime_state_data = tree.get_state_machine_data();
	AnimationTree restarted_tree;
	restarted_tree.set_state_machine_data(runtime_state_data);
	assert(restarted_tree.get_state_machine().initial_state() == "idle");
	assert(restarted_tree.get_current_state() == "idle"); // loading restores the configured initial state, not the last transient state
	assert(!tree.add_transition("missing", "run", "speed", 0.0f));
	tree.set_active(false);
	assert(!tree.advance(1.0 / 60.0));
	tree.set_active(true);
	tree.set_blend_position_1d(0.5f);
	tree.set_blend_space_1d_active(true);
	assert(tree.advance(1.0 / 60.0));
	assert(player->get_current_animation_position() > run_position);
	player->remove_child(&tree);
	memdelete(player);
	assert(!tree.advance(1.0 / 60.0)); // stale ObjectID must resolve to null, never a freed player
	return 0;
}
