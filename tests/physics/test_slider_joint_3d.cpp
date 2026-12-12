#include "servers/physics_server_3d.h"

#include <cassert>
#include <cmath>

int main() {
	PhysicsServer3D physics;
	const RID space = physics.space_create();
	physics.space_set_gravity(space, Vector3());
	const RID rail = physics.body_create();
	const RID carriage = physics.body_create();
	physics.body_set_mode(rail, PhysicsServer3D::BODY_MODE_STATIC);
	physics.body_set_mode(carriage, PhysicsServer3D::BODY_MODE_RIGID);
	physics.collision_object_set_space(rail, space);
	physics.collision_object_set_space(carriage, space);
	physics.collision_object_set_transform(rail, Transform3D());
	physics.collision_object_set_transform(carriage, Transform3D(Basis(), Vector3(3, 2, 0)));
	const RID joint = physics.slider_joint_create(rail, carriage, Vector3(), Vector3(), Vector3(1, 0, 0));
	assert(joint.is_valid());
	assert(!physics.slider_joint_create(rail, carriage, Vector3(), Vector3(), Vector3()).is_valid());
	physics.body_apply_torque_impulse(carriage, Vector3(0, 0, 1));
	physics.space_step(space, 1.0f / 60.0f);
	assert(physics.body_get_linear_velocity(carriage).y < 0.0f);
	assert(std::fabs(physics.body_get_linear_velocity(carriage).x) < 1e-5f);
	assert(physics.body_get_angular_velocity(carriage).length() < 1e-5f);
	physics.free_rid(joint);
	physics.free_rid(carriage);
	physics.free_rid(rail);
	physics.free_rid(space);
	return 0;
}
