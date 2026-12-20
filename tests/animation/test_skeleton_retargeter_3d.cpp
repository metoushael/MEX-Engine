#include "scene/3d/node_3d.h"
#include "scene/3d/skeleton_3d.h"
#include "scene/3d/skeleton_retargeter_3d.h"

#include <cassert>
#include <cmath>

int main() {
	Node3D root;
	Skeleton3D source;
	Skeleton3D target;
	SkeletonRetargeter3D retargeter;
	source.set_name("SourceSkeleton");
	target.set_name("TargetSkeleton");
	root.add_child(&source);
	root.add_child(&target);
	root.add_child(&retargeter);
	const int source_arm = source.add_bone("upper_arm");
	const int target_arm = target.add_bone("arm.L");
	source.set_bone_rest(source_arm, Vector3(1, 0, 0), Vector3(), Vector3(1, 1, 1));
	target.set_bone_rest(target_arm, Vector3(3, 0, 0), Vector3(), Vector3(1, 1, 1));
	source.set_bone_pose_position(source_arm, Vector3(2, 0, 0));
	source.set_bone_pose_rotation(source_arm, Vector3(0, 0, 0.8f));
	source.set_bone_pose_scale(source_arm, Vector3(2, 1, 1));
	retargeter.set_source_path("SourceSkeleton");
	retargeter.set_target_path("TargetSkeleton");
	retargeter.set_bone_mapping("upper_arm", "arm.L");
	retargeter.set_copy_scale(true);
	retargeter.set_weight(0.5f);
	assert(retargeter.retarget_pose());
	assert(std::fabs(target.get_bone_pose_position(target_arm).x - 3.5f) < 1e-4f);
	assert(std::fabs(target.get_bone_pose_scale(target_arm).x - 1.5f) < 1e-4f);
	assert(std::fabs(target.get_bone_pose_quaternion(target_arm).get_euler().z - 0.4f) < 1e-3f);
	assert(retargeter.remove_bone_mapping("upper_arm"));
	assert(!retargeter.remove_bone_mapping("upper_arm"));
	retargeter.set_weight(0.0f);
	assert(!retargeter.retarget_pose());
	return 0;
}
