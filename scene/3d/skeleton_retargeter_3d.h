#pragma once

#include "scene/main/node.h"

#include <utility>
#include <vector>

class Skeleton3D;

// Transfers a source pose to a target rig by matching bone names and applying
// source animation deltas on top of the target rig's rest pose.
class SkeletonRetargeter3D : public Node {
	GDCLASS(SkeletonRetargeter3D, Node)

	String source_path = "../SourceSkeleton";
	String target_path = "../TargetSkeleton";
	bool copy_position = true;
	bool copy_rotation = true;
	bool copy_scale = false;
	bool active = true;
	real_t weight = 1.0f;
	std::vector<std::pair<String, String>> bone_map;

	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_source_path(const String &p_path) { source_path = p_path; }
	String get_source_path() const { return source_path; }
	void set_target_path(const String &p_path) { target_path = p_path; }
	String get_target_path() const { return target_path; }
	void set_copy_position(bool p_enabled) { copy_position = p_enabled; }
	bool is_copying_position() const { return copy_position; }
	void set_copy_rotation(bool p_enabled) { copy_rotation = p_enabled; }
	bool is_copying_rotation() const { return copy_rotation; }
	void set_copy_scale(bool p_enabled) { copy_scale = p_enabled; }
	bool is_copying_scale() const { return copy_scale; }
	void set_weight(real_t p_weight);
	real_t get_weight() const { return weight; }
	void set_active(bool p_enabled);
	bool is_active() const { return active; }
	void set_bone_mapping(const String &p_source_bone, const String &p_target_bone);
	bool remove_bone_mapping(const String &p_source_bone);
	void clear_bone_mappings() { bone_map.clear(); }
	bool retarget_pose();
};
