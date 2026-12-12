#include "animation_tree.h"

#include "scene/animation/animation_player.h"
#include "scene/3d/skeleton_3d.h"

AnimationPlayer *AnimationTree::resolve_animation_player() const {
	if (animation_player_path.empty()) {
		return nullptr;
	}
	return Object::cast_to<AnimationPlayer>(get_node_or_null(animation_player_path));
}

Skeleton3D *AnimationTree::resolve_skeleton() const {
	if (skeleton_path.empty()) return nullptr;
	return Object::cast_to<Skeleton3D>(get_node_or_null(skeleton_path));
}

void AnimationTree::_notification(int p_what) {
	if (p_what == NOTIFICATION_ENTER_TREE) {
		animation_player = resolve_animation_player();
		skeleton = resolve_skeleton();
		if (animation_player) animation_player->set_tree_driven(active);
		set_process(active);
	} else if (p_what == NOTIFICATION_EXIT_TREE) {
		if (animation_player) animation_player->set_tree_driven(false);
		animation_player = nullptr;
		skeleton = nullptr;
	} else if (p_what == NOTIFICATION_PROCESS && active) {
		advance(get_process_delta_time());
	}
}

void AnimationTree::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_animation_player_path", "path"), &AnimationTree::set_animation_player_path);
	ClassDB::bind_method(D_METHOD("get_animation_player_path"), &AnimationTree::get_animation_player_path);
	ClassDB::bind_method(D_METHOD("set_skeleton_path", "path"), &AnimationTree::set_skeleton_path);
	ClassDB::bind_method(D_METHOD("get_skeleton_path"), &AnimationTree::get_skeleton_path);
	ClassDB::bind_method(D_METHOD("set_active", "active"), &AnimationTree::set_active);
	ClassDB::bind_method(D_METHOD("is_active"), &AnimationTree::is_active);
	ClassDB::bind_method(D_METHOD("add_state", "name"), &AnimationTree::add_state);
	ClassDB::bind_method(D_METHOD("remove_state", "name"), &AnimationTree::remove_state);
	ClassDB::bind_method(D_METHOD("set_initial_state", "name"), &AnimationTree::set_initial_state);
	ClassDB::bind_method(D_METHOD("add_transition", "from", "to", "parameter", "threshold", "greater_equal", "cross_fade"), &AnimationTree::add_transition, DEFVAL(true), DEFVAL(0.0f));
	ClassDB::bind_method(D_METHOD("set_parameter", "name", "value"), &AnimationTree::set_parameter);
	ClassDB::bind_method(D_METHOD("add_blend_space_sample_1d", "position", "animation"), &AnimationTree::add_blend_space_sample_1d);
	ClassDB::bind_method(D_METHOD("clear_blend_space_1d"), &AnimationTree::clear_blend_space_1d);
	ClassDB::bind_method(D_METHOD("set_blend_position_1d", "position"), &AnimationTree::set_blend_position_1d);
	ClassDB::bind_method(D_METHOD("get_blend_position_1d"), &AnimationTree::get_blend_position_1d);
	ClassDB::bind_method(D_METHOD("set_blend_space_1d_active", "active"), &AnimationTree::set_blend_space_1d_active);
	ClassDB::bind_method(D_METHOD("is_blend_space_1d_active"), &AnimationTree::is_blend_space_1d_active);
	ClassDB::bind_method(D_METHOD("add_blend_space_sample_2d", "x", "y", "animation"), &AnimationTree::add_blend_space_sample_2d);
	ClassDB::bind_method(D_METHOD("clear_blend_space_2d"), &AnimationTree::clear_blend_space_2d);
	ClassDB::bind_method(D_METHOD("set_blend_position_2d", "position"), &AnimationTree::set_blend_position_2d);
	ClassDB::bind_method(D_METHOD("get_blend_position_2d"), &AnimationTree::get_blend_position_2d);
	ClassDB::bind_method(D_METHOD("set_blend_space_2d_active", "active"), &AnimationTree::set_blend_space_2d_active);
	ClassDB::bind_method(D_METHOD("is_blend_space_2d_active"), &AnimationTree::is_blend_space_2d_active);
	ClassDB::bind_method(D_METHOD("get_current_state"), &AnimationTree::get_current_state);
	ClassDB::bind_method(D_METHOD("advance", "delta"), &AnimationTree::advance);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "animation_player_path"), "set_animation_player_path", "get_animation_player_path");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "skeleton_path"), "set_skeleton_path", "get_skeleton_path");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "active"), "set_active", "is_active");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "blend_space_1d_active"), "set_blend_space_1d_active", "is_blend_space_1d_active");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "blend_position_1d"), "set_blend_position_1d", "get_blend_position_1d");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "blend_space_2d_active"), "set_blend_space_2d_active", "is_blend_space_2d_active");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "blend_position_2d"), "set_blend_position_2d", "get_blend_position_2d");
}

void AnimationTree::set_animation_player_path(const String &p_path) {
	if (animation_player) animation_player->set_tree_driven(false);
	animation_player_path = p_path;
	animation_player = resolve_animation_player();
	if (animation_player) animation_player->set_tree_driven(active);
}

void AnimationTree::set_skeleton_path(const String &p_path) {
	skeleton_path = p_path;
	skeleton = resolve_skeleton();
}

void AnimationTree::set_active(bool p_active) {
	active = p_active;
	if (!animation_player) animation_player = resolve_animation_player();
	if (animation_player) animation_player->set_tree_driven(active);
	set_process(active);
}

bool AnimationTree::add_state(const String &p_name) {
	return state_machine.add_state(p_name);
}

bool AnimationTree::remove_state(const String &p_name) {
	return state_machine.remove_state(p_name);
}

bool AnimationTree::set_initial_state(const String &p_name) {
	return state_machine.set_initial_state(p_name);
}

bool AnimationTree::add_transition(const String &p_from, const String &p_to, const String &p_parameter,
		float p_threshold, bool p_greater_equal, float p_cross_fade) {
	return state_machine.add_transition({ p_from, p_to, p_parameter, p_threshold, p_greater_equal, p_cross_fade });
}

bool AnimationTree::set_parameter(const String &p_name, float p_value) {
	return state_machine.set_parameter(p_name, p_value);
}

bool AnimationTree::add_blend_space_sample_2d(float p_x, float p_y, const String &p_animation) {
	return blend_space_2d.add_sample(p_x, p_y, p_animation);
}

bool AnimationTree::add_blend_space_sample_1d(float p_position, const String &p_animation) {
	return blend_space_1d.add_sample(p_position, p_animation);
}

bool AnimationTree::advance(double p_delta) {
	if (!active) return false;
	if (!animation_player) {
		animation_player = resolve_animation_player();
		if (animation_player) animation_player->set_tree_driven(true);
	}
	if (!skeleton) skeleton = resolve_skeleton();
	if (!animation_player && !skeleton) return false;
	if (blend_space_1d_active || blend_space_2d_active) {
		std::vector<std::pair<String, real_t>> clips;
		if (blend_space_2d_active) {
			const auto weights = blend_space_2d.evaluate(blend_position_2d.x, blend_position_2d.y);
			for (const auto &weight : weights) clips.emplace_back(weight.animation, weight.weight);
		} else {
			const auto weights = blend_space_1d.evaluate(blend_position_1d);
			for (const auto &weight : weights) clips.emplace_back(weight.animation, weight.weight);
		}
		if (clips.empty()) return false;
		if (animation_player) {
			if (!animation_player->has_animation(animation_player->get_current_animation())) {
				for (const auto &clip : clips) if (animation_player->has_animation(clip.first)) { animation_player->play(clip.first); break; }
			}
			const String clock_clip = animation_player->get_current_animation();
			if (!animation_player->has_animation(clock_clip)) return false;
			animation_player->advance(p_delta);
			const String advanced_clock_clip = animation_player->get_current_animation();
			const real_t length = animation_player->get_animation_length(advanced_clock_clip);
			if (length <= 0) return false;
			animation_player->apply_blend(clips, (real_t)(animation_player->get_current_animation_position() / length));
		} else {
			if (!skeleton->has_animation(skeleton->get_current_animation())) {
				for (const auto &clip : clips) if (skeleton->has_animation(clip.first)) { skeleton->play(clip.first); break; }
			}
			const String clock_clip = skeleton->get_current_animation();
			if (!skeleton->has_animation(clock_clip)) return false;
			const real_t length = skeleton->get_animation_length(clock_clip);
			if (length <= 0) return false;
			skeleton->apply_blend(clips, (real_t)(skeleton->get_current_animation_position() / length));
		}
		return true;
	}
	auto has_clip = [&](const String &name) { return animation_player ? animation_player->has_animation(name) : (skeleton && skeleton->has_animation(name)); };
	String playing = animation_player ? animation_player->get_current_animation() : skeleton->get_current_animation();
	if (!state_machine.current_state().empty() && !has_clip(state_machine.current_state())) return false;
	if (!state_machine.current_state().empty() && playing != state_machine.current_state()) {
		if (animation_player) animation_player->play(state_machine.current_state());
		else skeleton->play(state_machine.current_state());
	}
	state_machine.update((float)p_delta);
	if (!has_clip(state_machine.current_state())) {
		const String previous = state_machine.previous_state();
		if (!previous.empty()) state_machine.set_initial_state(previous);
		return false;
	}
	if (animation_player) animation_player->play(state_machine.current_state(), state_machine.cross_fade_remaining());
	else { skeleton->set_blend_time(state_machine.cross_fade_remaining()); skeleton->play(state_machine.current_state()); }
	if (animation_player) animation_player->advance(p_delta);
	return true;
}
