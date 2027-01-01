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
	bool scale_translation = false;
	bool active = true;
	real_t weight = 1.0f;
	std::vector<std::pair<String, String>> bone_map;
    Dictionary rotation_corrections;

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
	Dictionary get_bone_mappings() const;
	void set_bone_mappings(const Dictionary &mappings);
	void set_scale_translation(bool enabled) { scale_translation=enabled; }
	bool is_scaling_translation() const { return scale_translation; }
    void set_rotation_corrections(const Dictionary &data) { rotation_corrections=data.duplicate(); }
    Dictionary get_rotation_corrections() const { return rotation_corrections.duplicate(); }
    static Dictionary match_bone_names(const Skeleton3D &source,const Skeleton3D &target);
    static bool transfer_pose(Skeleton3D &source,Skeleton3D &target,const Dictionary &mappings,
            const Dictionary &corrections,bool position=true,bool rotation=true,bool scale=false,
            bool scale_translation=false,real_t weight=1);
	bool retarget_pose();
};
