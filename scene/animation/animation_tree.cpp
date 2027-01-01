#include "animation_tree.h"

#include "scene/animation/animation_player.h"
#include "scene/3d/skeleton_3d.h"
#include <cmath>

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

AnimationPlayer *AnimationTree::get_animation_player() const {
	return Object::cast_to<AnimationPlayer>(ObjectDB::get_instance(animation_player_id));
}

Skeleton3D *AnimationTree::get_skeleton() const {
	return Object::cast_to<Skeleton3D>(ObjectDB::get_instance(skeleton_id));
}

void AnimationTree::_notification(int p_what) {
	if (p_what == NOTIFICATION_ENTER_TREE) {
		AnimationPlayer *player = resolve_animation_player();
		Skeleton3D *target_skeleton = resolve_skeleton();
		animation_player_id = player ? player->get_instance_id() : 0;
		skeleton_id = target_skeleton ? target_skeleton->get_instance_id() : 0;
		if (player) player->set_tree_driven(active);
		set_process(active);
	} else if (p_what == NOTIFICATION_EXIT_TREE) {
        if (auto *skeleton=get_skeleton()) skeleton->set_tree_driven(false);
		if (AnimationPlayer *player = get_animation_player()) {
			player->set_tree_driven(false);
			player->reset_blend_root_motion();
		}
		blend_mode_was_active = false;
		animation_player_id = 0;
		skeleton_id = 0;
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
	ClassDB::bind_method(D_METHOD("get_initial_state"), &AnimationTree::get_initial_state);
	ClassDB::bind_method(D_METHOD("add_transition", "from", "to", "parameter", "threshold", "greater_equal", "cross_fade"), &AnimationTree::add_transition, DEFVAL(true), DEFVAL(0.0f));
	ClassDB::bind_method(D_METHOD("remove_transition", "from", "to", "parameter"), &AnimationTree::remove_transition);
	ClassDB::bind_method(D_METHOD("set_parameter", "name", "value"), &AnimationTree::set_parameter);
    ClassDB::bind_method(D_METHOD("set_pose_graph_data","data"), &AnimationTree::set_pose_graph_data);
    ClassDB::bind_method(D_METHOD("get_pose_graph_data"), &AnimationTree::get_pose_graph_data);
    ClassDB::bind_method(D_METHOD("set_pose_graph_enabled","enabled"), &AnimationTree::set_pose_graph_enabled);
    ClassDB::bind_method(D_METHOD("is_pose_graph_enabled"), &AnimationTree::is_pose_graph_enabled);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY,"pose_graph_data",PROPERTY_HINT_NONE,"",PROPERTY_USAGE_NO_EDITOR),"set_pose_graph_data","get_pose_graph_data");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL,"pose_graph_enabled"),"set_pose_graph_enabled","is_pose_graph_enabled");
	ClassDB::bind_method(D_METHOD("set_graph_layout", "layout"), &AnimationTree::set_graph_layout);
	ClassDB::bind_method(D_METHOD("get_graph_layout"), &AnimationTree::get_graph_layout);
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "graph_layout"), "set_graph_layout", "get_graph_layout");
	ClassDB::bind_method(D_METHOD("get_state_machine_data"), &AnimationTree::get_state_machine_data);
	ClassDB::bind_method(D_METHOD("set_state_machine_data", "data"), &AnimationTree::set_state_machine_data);
	ClassDB::bind_method(D_METHOD("add_blend_space_sample_1d", "position", "animation"), &AnimationTree::add_blend_space_sample_1d);
	ClassDB::bind_method(D_METHOD("remove_blend_space_sample_1d", "animation"), &AnimationTree::remove_blend_space_sample_1d);
	ClassDB::bind_method(D_METHOD("clear_blend_space_1d"), &AnimationTree::clear_blend_space_1d);
	ClassDB::bind_method(D_METHOD("set_blend_position_1d", "position"), &AnimationTree::set_blend_position_1d);
	ClassDB::bind_method(D_METHOD("get_blend_position_1d"), &AnimationTree::get_blend_position_1d);
	ClassDB::bind_method(D_METHOD("set_blend_space_1d_active", "active"), &AnimationTree::set_blend_space_1d_active);
	ClassDB::bind_method(D_METHOD("is_blend_space_1d_active"), &AnimationTree::is_blend_space_1d_active);
	ClassDB::bind_method(D_METHOD("add_blend_space_sample_2d", "x", "y", "animation"), &AnimationTree::add_blend_space_sample_2d);
	ClassDB::bind_method(D_METHOD("remove_blend_space_sample_2d", "animation"), &AnimationTree::remove_blend_space_sample_2d);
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
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "state_machine_data"), "set_state_machine_data", "get_state_machine_data");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "blend_space_1d_active"), "set_blend_space_1d_active", "is_blend_space_1d_active");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "blend_position_1d"), "set_blend_position_1d", "get_blend_position_1d");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "blend_space_2d_active"), "set_blend_space_2d_active", "is_blend_space_2d_active");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "blend_position_2d"), "set_blend_position_2d", "get_blend_position_2d");
}

void AnimationTree::set_animation_player_path(const String &p_path) {
	if (AnimationPlayer *player = get_animation_player()) {
		player->set_tree_driven(false);
		player->reset_blend_root_motion();
	}
	blend_mode_was_active = false;
	animation_player_path = p_path;
	AnimationPlayer *player = resolve_animation_player();
	animation_player_id = player ? player->get_instance_id() : 0;
	if (player) player->set_tree_driven(active);
}

void AnimationTree::set_skeleton_path(const String &p_path) {
	skeleton_path = p_path;
	Skeleton3D *target_skeleton = resolve_skeleton();
	skeleton_id = target_skeleton ? target_skeleton->get_instance_id() : 0;
}

void AnimationTree::set_active(bool p_active) {
	active = p_active;
    if (auto *skeleton=get_skeleton()) skeleton->set_tree_driven(active);
	AnimationPlayer *player = get_animation_player();
	if (!player) {
		player = resolve_animation_player();
		animation_player_id = player ? player->get_instance_id() : 0;
	}
	if (player) {
		player->set_tree_driven(active);
		player->reset_blend_root_motion();
	}
	blend_mode_was_active = false;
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

bool AnimationTree::remove_transition(const String &p_from, const String &p_to, const String &p_parameter) {
	return state_machine.remove_transition(p_from, p_to, p_parameter);
}

bool AnimationTree::set_parameter(const String &p_name, float p_value) {
    if (!state_machine.set_parameter(p_name,p_value)) return false;
    pose_parameters[p_name]=p_value; return true;
}

Dictionary AnimationTree::get_state_machine_data() const {
	Dictionary data;
	Array states;
	for (const std::string &state : state_machine.state_names()) states.push_back(Variant(state));
	Array transitions;
	for (const mex::AnimationTransition &transition : state_machine.transition_list()) {
		Dictionary item;
		item[Variant("from")] = Variant(transition.from);
		item[Variant("to")] = Variant(transition.to);
		item[Variant("parameter")] = Variant(transition.parameter);
		item[Variant("threshold")] = Variant((double)transition.threshold);
		item[Variant("greater_equal")] = Variant(transition.greater_equal);
		item[Variant("cross_fade")] = Variant((double)transition.cross_fade);
		transitions.push_back(Variant(item));
	}
	Array samples_1d;
	for (const mex::BlendSample1D &sample : blend_space_1d.sample_list()) {
		Dictionary item;
		item[Variant("position")] = Variant((double)sample.position);
		item[Variant("animation")] = Variant(sample.animation);
		samples_1d.push_back(Variant(item));
	}
	Array samples_2d;
	for (const mex::BlendSample2D &sample : blend_space_2d.sample_list()) {
		Dictionary item;
		item[Variant("x")] = Variant((double)sample.x);
		item[Variant("y")] = Variant((double)sample.y);
		item[Variant("animation")] = Variant(sample.animation);
		samples_2d.push_back(Variant(item));
	}
	data[Variant("states")] = Variant(states);
    data[Variant("initial_state")] = Variant(state_machine.initial_state());
	data[Variant("transitions")] = Variant(transitions);
	data[Variant("blend_space_1d_samples")] = Variant(samples_1d);
	data[Variant("blend_space_2d_samples")] = Variant(samples_2d);
	return data;
}

void AnimationTree::set_state_machine_data(const Dictionary &p_data) {
	const Array state_data = p_data.get(Variant("states"), Variant(Array())).as_array();
	const Array transition_data = p_data.get(Variant("transitions"), Variant(Array())).as_array();
	const Array samples_1d_data = p_data.get(Variant("blend_space_1d_samples"), Variant(Array())).as_array();
	const Array samples_2d_data = p_data.get(Variant("blend_space_2d_samples"), Variant(Array())).as_array();
	const String initial_state = p_data.get(Variant("initial_state"), Variant(String())).as_string();
	mex::AnimationStateMachine replacement;
	mex::AnimationBlendSpace1D replacement_1d;
	mex::AnimationBlendSpace2D replacement_2d;
	for (const Variant &state : state_data.vec()) {
		if (!replacement.add_state(state.as_string())) return;
	}
	if (!initial_state.empty() && !replacement.set_initial_state(initial_state)) return;
	for (const Variant &value : transition_data.vec()) {
		if (value.get_type() != Variant::DICTIONARY) return;
		const Dictionary item = value.as_dictionary();
		mex::AnimationTransition transition;
		transition.from = item.get(Variant("from"), Variant(String())).as_string();
		transition.to = item.get(Variant("to"), Variant(String())).as_string();
		transition.parameter = item.get(Variant("parameter"), Variant(String())).as_string();
		transition.threshold = (float)item.get(Variant("threshold"), Variant(0.0)).as_float();
		transition.greater_equal = item.get(Variant("greater_equal"), Variant(true)).as_bool();
		transition.cross_fade = (float)item.get(Variant("cross_fade"), Variant(0.0)).as_float();
		if (!replacement.add_transition(std::move(transition))) return;
	}
	for (const Variant &value : samples_1d_data.vec()) {
		if (value.get_type() != Variant::DICTIONARY) return;
		const Dictionary item = value.as_dictionary();
		if (!replacement_1d.add_sample((float)item.get(Variant("position"), Variant(0.0)).as_float(),
				item.get(Variant("animation"), Variant(String())).as_string())) return;
	}
	for (const Variant &value : samples_2d_data.vec()) {
		if (value.get_type() != Variant::DICTIONARY) return;
		const Dictionary item = value.as_dictionary();
		if (!replacement_2d.add_sample((float)item.get(Variant("x"), Variant(0.0)).as_float(),
				(float)item.get(Variant("y"), Variant(0.0)).as_float(),
				item.get(Variant("animation"), Variant(String())).as_string())) return;
	}
	state_machine = std::move(replacement);
	blend_space_1d = std::move(replacement_1d);
	blend_space_2d = std::move(replacement_2d);
}

bool AnimationTree::add_blend_space_sample_2d(float p_x, float p_y, const String &p_animation) {
	return blend_space_2d.add_sample(p_x, p_y, p_animation);
}

bool AnimationTree::remove_blend_space_sample_2d(const String &p_animation) {
	return blend_space_2d.remove_sample(p_animation);
}

bool AnimationTree::add_blend_space_sample_1d(float p_position, const String &p_animation) {
	return blend_space_1d.add_sample(p_position, p_animation);
}

bool AnimationTree::remove_blend_space_sample_1d(const String &p_animation) {
	return blend_space_1d.remove_sample(p_animation);
}

bool AnimationTree::advance(double p_delta) {
	if (!active) return false;
    if (pose_graph_enabled) {
        auto *skeleton=resolve_skeleton();
        if (!skeleton || !std::isfinite(p_delta)) return false;
        pose_graph_time+=p_delta;
        mex::AnimationPose pose;
        return pose_graph.evaluate(*skeleton,pose_graph_time,pose_parameters,pose) && skeleton->apply_pose(pose);
    }
	AnimationPlayer *player = get_animation_player();
	AnimationPlayer *resolved_player = resolve_animation_player();
	if (player != resolved_player) {
		if (player) {
			player->set_tree_driven(false);
			player->reset_blend_root_motion();
		}
		player = resolved_player;
		animation_player_id = player ? player->get_instance_id() : 0;
		if (player) player->set_tree_driven(true);
	}
	Skeleton3D *target_skeleton = get_skeleton();
	Skeleton3D *resolved_skeleton = resolve_skeleton();
	if (target_skeleton != resolved_skeleton) {
		target_skeleton = resolved_skeleton;
		skeleton_id = target_skeleton ? target_skeleton->get_instance_id() : 0;
	}
	if (!player && !target_skeleton) return false;
    if (target_skeleton && !player) target_skeleton->set_tree_driven(true);
	if (blend_space_1d_active || blend_space_2d_active) {
		if (!blend_mode_was_active && player) player->reset_blend_root_motion();
		blend_mode_was_active = true;
		std::vector<std::pair<String, real_t>> clips;
		if (blend_space_2d_active) {
			const auto weights = blend_space_2d.evaluate(blend_position_2d.x, blend_position_2d.y);
			for (const auto &weight : weights) clips.emplace_back(weight.animation, weight.weight);
		} else {
			const auto weights = blend_space_1d.evaluate(blend_position_1d);
			for (const auto &weight : weights) clips.emplace_back(weight.animation, weight.weight);
		}
		if (clips.empty()) return false;
		if (player) {
			if (!player->has_animation(player->get_current_animation())) {
				for (const auto &clip : clips) if (player->has_animation(clip.first)) { player->play(clip.first); break; }
			}
			const String clock_clip = player->get_current_animation();
			if (!player->has_animation(clock_clip)) return false;
			player->advance(p_delta);
			const String advanced_clock_clip = player->get_current_animation();
			const real_t length = player->get_animation_length(advanced_clock_clip);
			if (length <= 0) return false;
			player->apply_blend(clips, (real_t)(player->get_current_animation_position() / length));
		} else {
			if (!target_skeleton->has_animation(target_skeleton->get_current_animation())) {
				for (const auto &clip : clips) if (target_skeleton->has_animation(clip.first)) { target_skeleton->play(clip.first); break; }
			}
			const String clock_clip = target_skeleton->get_current_animation();
			if (!target_skeleton->has_animation(clock_clip)) return false;
			const real_t length = target_skeleton->get_animation_length(clock_clip);
			if (length <= 0) return false;
            target_skeleton->advance_animation(p_delta);
			target_skeleton->apply_blend(clips, (real_t)(target_skeleton->get_current_animation_position() / length));
		}
		return true;
	}
	if (blend_mode_was_active) {
		if (player) player->reset_blend_root_motion();
		blend_mode_was_active = false;
	}
	auto has_clip = [&](const String &name) { return player ? player->has_animation(name) : (target_skeleton && target_skeleton->has_animation(name)); };
	String playing = player ? player->get_current_animation() : target_skeleton->get_current_animation();
	if (state_machine.current_state().empty()) {
		if (player && player->is_playing()) {
			player->advance(p_delta);
			return true;
		}
		return false;
	}
	if (!state_machine.current_state().empty() && !has_clip(state_machine.current_state())) return false;
	if (!state_machine.current_state().empty() && playing != state_machine.current_state()) {
		if (player) player->play(state_machine.current_state());
		else target_skeleton->play(state_machine.current_state());
	}
	state_machine.update((float)p_delta);
	if (!has_clip(state_machine.current_state())) {
		const String previous = state_machine.previous_state();
		if (!previous.empty()) state_machine.force_state(previous);
		return false;
	}
	if (player) player->play(state_machine.current_state(), state_machine.cross_fade_remaining());
	else { target_skeleton->set_blend_time(state_machine.cross_fade_remaining()); target_skeleton->play(state_machine.current_state()); }
	if (player) player->advance(p_delta);
    else if (target_skeleton) target_skeleton->advance_animation(p_delta);
	return true;
}
