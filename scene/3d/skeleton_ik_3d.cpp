#include "skeleton_ik_3d.h"

#include "scene/3d/node_3d.h"
#include "scene/3d/skeleton_3d.h"

#include <algorithm>
#include <cmath>

void SkeletonIK3D::_resolve() {
	skeleton = Object::cast_to<Skeleton3D>(get_node_or_null(skeleton_path));
	target = Object::cast_to<Node3D>(get_node_or_null(target_path));
}

void SkeletonIK3D::_notification(int p_what) {
	if (p_what == NOTIFICATION_ENTER_TREE) {
		_resolve();
		set_process(active);
	} else if (p_what == NOTIFICATION_EXIT_TREE) {
		skeleton = nullptr;
		target = nullptr;
	} else if (p_what == NOTIFICATION_PROCESS && active) {
		solve();
	}
}

void SkeletonIK3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_skeleton_path", "path"), &SkeletonIK3D::set_skeleton_path);
	ClassDB::bind_method(D_METHOD("get_skeleton_path"), &SkeletonIK3D::get_skeleton_path);
	ClassDB::bind_method(D_METHOD("set_target_path", "path"), &SkeletonIK3D::set_target_path);
	ClassDB::bind_method(D_METHOD("get_target_path"), &SkeletonIK3D::get_target_path);
	ClassDB::bind_method(D_METHOD("set_root_bone", "bone"), &SkeletonIK3D::set_root_bone);
	ClassDB::bind_method(D_METHOD("get_root_bone"), &SkeletonIK3D::get_root_bone);
	ClassDB::bind_method(D_METHOD("set_tip_bone", "bone"), &SkeletonIK3D::set_tip_bone);
	ClassDB::bind_method(D_METHOD("get_tip_bone"), &SkeletonIK3D::get_tip_bone);
	ClassDB::bind_method(D_METHOD("set_iterations", "iterations"), &SkeletonIK3D::set_iterations);
	ClassDB::bind_method(D_METHOD("get_iterations"), &SkeletonIK3D::get_iterations);
	ClassDB::bind_method(D_METHOD("set_tolerance", "tolerance"), &SkeletonIK3D::set_tolerance);
	ClassDB::bind_method(D_METHOD("get_tolerance"), &SkeletonIK3D::get_tolerance);
	ClassDB::bind_method(D_METHOD("set_active", "active"), &SkeletonIK3D::set_active);
	ClassDB::bind_method(D_METHOD("is_active"), &SkeletonIK3D::is_active);
	ClassDB::bind_method(D_METHOD("solve"), &SkeletonIK3D::solve);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "skeleton_path"), "set_skeleton_path", "get_skeleton_path");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "target_path"), "set_target_path", "get_target_path");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "root_bone", PROPERTY_HINT_RANGE, "0,1024,1"), "set_root_bone", "get_root_bone");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "tip_bone", PROPERTY_HINT_RANGE, "0,1024,1"), "set_tip_bone", "get_tip_bone");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "iterations", PROPERTY_HINT_RANGE, "1,128,1"), "set_iterations", "get_iterations");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "tolerance", PROPERTY_HINT_RANGE, "0.0001,1,0.0001"), "set_tolerance", "get_tolerance");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "active"), "set_active", "is_active");
}

void SkeletonIK3D::set_skeleton_path(const String &p_path) { skeleton_path = p_path; if (is_inside_tree()) _resolve(); }
void SkeletonIK3D::set_target_path(const String &p_path) { target_path = p_path; if (is_inside_tree()) _resolve(); }
void SkeletonIK3D::set_tolerance(real_t p_tolerance) { if (std::isfinite(p_tolerance) && p_tolerance > 0) tolerance = p_tolerance; }
void SkeletonIK3D::set_active(bool p_active) { active = p_active; set_process(active); }

bool SkeletonIK3D::solve() {
	if (!skeleton || !target) _resolve();
	if (!skeleton || !target || root_bone < 0 || tip_bone < 0 ||
			root_bone >= skeleton->get_bone_count() || tip_bone >= skeleton->get_bone_count() || root_bone == tip_bone) return false;
	int chain[256];
	int count = 0;
	for (int bone = tip_bone; bone >= 0 && count < 256; bone = skeleton->get_bone_parent(bone)) {
		if (bone == root_bone) break;
		chain[count++] = bone;
	}
	if (count == 0 || skeleton->get_bone_parent(chain[count - 1]) != root_bone) return false;
	const Vector3 goal = skeleton->to_local(target->get_global_position());
	for (int iteration = 0; iteration < iterations; ++iteration) {
		const Vector3 end = skeleton->get_bone_global_position(tip_bone);
		if ((goal - end).length() <= tolerance) return true;
		for (int i = 0; i < count; ++i) {
			const int bone = chain[i];
			const Vector3 origin = skeleton->get_bone_global_position(bone);
			const Vector3 from = end - origin;
			const Vector3 to = goal - origin;
			const Vector3 cross = from.cross(to);
			const real_t cross_length = cross.length();
			if (cross_length <= 1e-7f || from.length_squared() <= 1e-12f || to.length_squared() <= 1e-12f) continue;
			const real_t angle = std::min((real_t)0.5f, std::atan2(cross_length, from.dot(to)));
			const Quaternion delta(cross / cross_length, angle);
			const int parent = skeleton->get_bone_parent(bone);
			Quaternion parent_rotation;
			if (parent >= 0) parent_rotation = Quaternion(skeleton->get_bone_global_poses()[parent].basis);
			const Quaternion local_delta = parent_rotation.inverse() * delta * parent_rotation;
			skeleton->set_bone_pose_quaternion(bone, (local_delta * skeleton->get_bone_pose_quaternion(bone)).normalized());
			if (bone == root_bone) break;
		}
	}
	return (goal - skeleton->get_bone_global_position(tip_bone)).length() <= tolerance;
}
