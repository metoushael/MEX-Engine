#pragma once

#include "scene/animation/animation_state_machine.h"
#include "scene/animation/animation_pose_graph.h"
#include "scene/main/node.h"

#include <utility>
#include <vector>

class AnimationPlayer;
class Skeleton3D;

// Relie les transitions logiques d'une machine à états aux clips d'AnimationPlayer.
class AnimationTree : public Node {
	GDCLASS(AnimationTree, Node)

	mex::AnimationStateMachine state_machine;
	mex::AnimationBlendSpace2D blend_space_2d;
	mex::AnimationBlendSpace1D blend_space_1d;
	float blend_position_1d = 0.0f;
	bool blend_space_1d_active = false;
	Vector2 blend_position_2d;
	bool blend_space_2d_active = false;
	String animation_player_path = "..";
	String skeleton_path;
	ObjectID animation_player_id = 0;
	ObjectID skeleton_id = 0;
	bool active = true;
	bool blend_mode_was_active = false;
	Dictionary graph_layout;
    mex::AnimationPoseGraph pose_graph;
    std::map<String,real_t> pose_parameters;
    double pose_graph_time=0;
    bool pose_graph_enabled=false;

	AnimationPlayer *resolve_animation_player() const;
	Skeleton3D *resolve_skeleton() const;
	AnimationPlayer *get_animation_player() const;
	Skeleton3D *get_skeleton() const;

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_animation_player_path(const String &p_path);
	String get_animation_player_path() const { return animation_player_path; }
	void set_skeleton_path(const String &p_path);
	String get_skeleton_path() const { return skeleton_path; }
	void set_active(bool p_active);
	bool is_active() const { return active; }
	bool add_state(const String &p_name);
	bool remove_state(const String &p_name);
	bool set_initial_state(const String &p_name);
	String get_initial_state() const { return state_machine.initial_state(); }
	bool add_transition(const String &p_from, const String &p_to, const String &p_parameter,
			float p_threshold, bool p_greater_equal = true, float p_cross_fade = 0.0f);
	bool remove_transition(const String &p_from, const String &p_to, const String &p_parameter);
	bool set_parameter(const String &p_name, float p_value);
    bool set_pose_graph_data(const Dictionary &data) { pose_graph_time=0; return pose_graph.set_data(data); }
    Dictionary get_pose_graph_data() const { return pose_graph.get_data(); }
    void set_pose_graph_enabled(bool enabled) { pose_graph_enabled=enabled; pose_graph_time=0; }
    bool is_pose_graph_enabled() const { return pose_graph_enabled; }
	Dictionary get_graph_layout() const { return graph_layout; }
	void set_graph_layout(const Dictionary &layout) { graph_layout = layout; }
	Dictionary get_state_machine_data() const;
	void set_state_machine_data(const Dictionary &p_data);
	bool add_blend_space_sample_2d(float p_x, float p_y, const String &p_animation);
	bool remove_blend_space_sample_2d(const String &p_animation);
	void clear_blend_space_2d() { blend_space_2d.clear(); }
	bool add_blend_space_sample_1d(float p_position, const String &p_animation);
	bool remove_blend_space_sample_1d(const String &p_animation);
	void clear_blend_space_1d() { blend_space_1d.clear(); }
	void set_blend_position_1d(float p_position) { blend_position_1d = p_position; }
	float get_blend_position_1d() const { return blend_position_1d; }
	void set_blend_space_1d_active(bool p_active) { blend_space_1d_active = p_active; }
	bool is_blend_space_1d_active() const { return blend_space_1d_active; }
	void set_blend_position_2d(const Vector2 &p_position) { blend_position_2d = p_position; }
	Vector2 get_blend_position_2d() const { return blend_position_2d; }
	void set_blend_space_2d_active(bool p_active) { blend_space_2d_active = p_active; }
	bool is_blend_space_2d_active() const { return blend_space_2d_active; }
	String get_current_state() const { return state_machine.current_state(); }
	const mex::AnimationStateMachine &get_state_machine() const { return state_machine; }
	const mex::AnimationBlendSpace1D &get_blend_space_1d() const { return blend_space_1d; }
	const mex::AnimationBlendSpace2D &get_blend_space_2d() const { return blend_space_2d; }
	bool advance(double p_delta);
};
