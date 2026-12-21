#include "servers/physics_server_3d.h"

#include <cassert>
#include <limits>

int main() {
	PhysicsServer3D physics;
	const RID space = physics.space_create();
	physics.space_set_gravity(space, Vector3());
	const RID fixed = physics.body_create();
	const RID moving = physics.body_create();
	physics.body_set_mode(fixed, PhysicsServer3D::BODY_MODE_STATIC);
	physics.body_set_mode(moving, PhysicsServer3D::BODY_MODE_RIGID);
	physics.collision_object_set_space(fixed, space);
	physics.collision_object_set_space(moving, space);
	physics.collision_object_set_transform(fixed, Transform3D(Basis(), Vector3()));
	physics.collision_object_set_transform(moving, Transform3D(Basis(), Vector3(2, 0, 0)));
	PhysicsServer3D::ShapeData sphere;
	sphere.type = PhysicsServer3D::SHAPE_SPHERE;
	sphere.radius = 0.2f;
	physics.collision_object_add_shape(moving, sphere, Transform3D());
	const RID joint = physics.pin_joint_create(fixed, moving, Vector3(), Vector3());
	assert(joint.is_valid());
	assert(!physics.pin_joint_create(fixed, moving, Vector3(std::numeric_limits<real_t>::quiet_NaN(), 0, 0), Vector3()).is_valid());
	physics.space_step(space, 1.0f / 60.0f);
	assert(physics.body_get_linear_velocity(moving).x < 0.0f);
	assert(physics.collision_object_get_transform(moving).origin.x < 2.0f);
	physics.free_rid(joint);
	physics.free_rid(moving);
	physics.free_rid(fixed);
	physics.free_rid(space);
	return 0;
}
