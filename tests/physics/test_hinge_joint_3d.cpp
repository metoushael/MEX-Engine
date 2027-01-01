#include "servers/physics_server_3d.h"

#include <cassert>
#include <cmath>
#include <limits>

int main() {
	PhysicsServer3D physics;
	const RID space = physics.space_create();
	physics.space_set_gravity(space, Vector3());
	const RID frame = physics.body_create();
	const RID rotor = physics.body_create();
	physics.body_set_mode(frame, PhysicsServer3D::BODY_MODE_STATIC);
	physics.body_set_mode(rotor, PhysicsServer3D::BODY_MODE_RIGID);
	physics.collision_object_set_space(frame, space);
	physics.collision_object_set_space(rotor, space);
	physics.collision_object_set_transform(frame, Transform3D());
	physics.collision_object_set_transform(rotor, Transform3D(Basis(), Vector3(1, 0, 0)));
	const RID joint = physics.hinge_joint_create(frame, rotor, Vector3(1, 0, 0), Vector3(), Vector3(0, 0, 1), Vector3(0, 0, 1));
	assert(joint.is_valid());
	assert(!physics.hinge_joint_create(frame, rotor, Vector3(), Vector3(), Vector3(), Vector3(0, 0, 1)).is_valid());
	assert(!physics.hinge_joint_create(frame, rotor, Vector3(std::numeric_limits<real_t>::infinity(), 0, 0), Vector3(), Vector3(0, 0, 1), Vector3(0, 0, 1)).is_valid());
	physics.body_set_angular_velocity(rotor, Vector3(1, 0, 2));
	physics.space_step(space, 1.0f / 60.0f);
	const Vector3 angular = physics.body_get_angular_velocity(rotor);
	assert(std::fabs(angular.x) < 0.01f && std::fabs(angular.y) < 0.01f);
	assert(std::fabs(angular.z - 2.0f) < 0.01f);
	assert(physics.collision_object_get_transform(rotor).origin.distance_to(Vector3(1, 0, 0)) < 0.01f);
	assert(physics.hinge_joint_set_limits(joint, true, -0.5f, 0.5f));
	assert(!physics.hinge_joint_set_limits(joint, true, 0.5f, -0.5f));
	assert(!physics.hinge_joint_set_limits(joint, true, -4.0f, 0.5f));
	assert(physics.hinge_joint_set_motor(joint, true, 2.0f, 10.0f));
	assert(!physics.hinge_joint_set_motor(joint, true, 2.0f, -1.0f));
	physics.space_step(space, 1.0f / 60.0f);
	physics.free_rid(joint);
	physics.free_rid(rotor);
	physics.free_rid(frame);
	physics.free_rid(space);
	return 0;
}
