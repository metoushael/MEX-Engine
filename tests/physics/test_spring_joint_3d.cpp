#include "servers/physics_server_3d.h"

#include <cassert>

int main() {
	PhysicsServer3D physics;
	const RID space = physics.space_create();
	physics.space_set_gravity(space, Vector3());
	const RID a = physics.body_create();
	const RID b = physics.body_create();
	physics.body_set_mode(a, PhysicsServer3D::BODY_MODE_RIGID);
	physics.body_set_mode(b, PhysicsServer3D::BODY_MODE_RIGID);
	physics.collision_object_set_space(a, space);
	physics.collision_object_set_space(b, space);
	physics.collision_object_set_transform(a, Transform3D(Basis(), Vector3(0, 0, 0)));
	physics.collision_object_set_transform(b, Transform3D(Basis(), Vector3(2, 0, 0)));
	PhysicsServer3D::ShapeData box;
	box.type = PhysicsServer3D::SHAPE_BOX;
	box.half_extents = Vector3(0.5f, 0.5f, 0.5f);
	physics.collision_object_add_shape(a, box, Transform3D());
	physics.collision_object_add_shape(b, box, Transform3D());
	const RID joint = physics.spring_joint_create(a, b, Vector3(0, 0.4f, 0), Vector3(0, -0.4f, 0), 1.0f, 10.0f, 0.0f);
	assert(joint.is_valid());
	assert(!physics.spring_joint_create(a, b, Vector3(), Vector3(), -1.0f, 10.0f, 0.0f).is_valid());
	const RID other_space = physics.space_create();
	const RID isolated = physics.body_create();
	physics.collision_object_set_space(isolated, other_space);
	physics.body_set_mode(isolated, PhysicsServer3D::BODY_MODE_RIGID);
	assert(!physics.spring_joint_create(a, isolated, Vector3(), Vector3(), 1.0f, 10.0f, 0.0f).is_valid());
	physics.space_step(space, 0.1f);
	assert(physics.body_get_linear_velocity(a).x > 0.0f);
	assert(physics.body_get_linear_velocity(b).x < 0.0f);
	assert(physics.body_get_angular_velocity(a).z < 0.0f);
	assert(physics.body_get_angular_velocity(b).z < 0.0f);
	physics.free_rid(joint);
	physics.free_rid(a);
	physics.free_rid(b);
	physics.free_rid(isolated);
	physics.free_rid(other_space);
	physics.free_rid(space);
	return 0;
}
