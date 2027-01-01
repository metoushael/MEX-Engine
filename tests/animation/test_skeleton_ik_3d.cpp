#include "scene/3d/node_3d.h"
#include "scene/3d/skeleton_3d.h"
#include "scene/3d/skeleton_ik_3d.h"

#include <cassert>

int main() {
	Node3D root;
	Skeleton3D skeleton;
	Node3D target;
	SkeletonIK3D ik;
	skeleton.set_name("Skeleton");
	target.set_name("Target");
	root.add_child(&skeleton);
	root.add_child(&target);
	root.add_child(&ik);
	const int hip = skeleton.add_bone("hip");
	const int knee = skeleton.add_bone("knee");
	const int ankle = skeleton.add_bone("ankle");
	skeleton.set_bone_parent(knee, hip);
	skeleton.set_bone_parent(ankle, knee);
	skeleton.set_bone_rest(hip, Vector3(0, 0, 0), Vector3(), Vector3(1, 1, 1));
	skeleton.set_bone_rest(knee, Vector3(1, 0, 0), Vector3(), Vector3(1, 1, 1));
	skeleton.set_bone_rest(ankle, Vector3(1, 0, 0), Vector3(), Vector3(1, 1, 1));
	target.set_position(Vector3(0, 1.5f, 0));
	ik.set_skeleton_path("Skeleton");
	ik.set_target_path("Target");
	ik.set_root_bone(hip);
	ik.set_tip_bone(ankle);
	ik.set_iterations(24);
	ik.set_tolerance(0.02f);
	assert(ik.solve());
	assert((skeleton.get_bone_global_position(ankle) - target.get_position()).length() <= 0.02f);
	skeleton.reset_bone_poses();
	ik.set_solver(2); target.set_position(Vector3(-1.5f, .2f, 0)); assert(ik.solve());
	skeleton.reset_bone_poses();
	ik.set_solver(1); target.set_position(Vector3(0, 1.5f, 0)); assert(ik.solve());
	ik.set_root_bone(ankle);
	assert(!ik.solve());
	return 0;
}
