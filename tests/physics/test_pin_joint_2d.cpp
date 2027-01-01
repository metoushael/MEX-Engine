#include "servers/physics_server_2d.h"

#include <cassert>
#include <limits>

int main() {
	PhysicsServer2D physics;
	const RID space = physics.space_create();
	physics.space_set_gravity(space, Vector2());
	const RID fixed = physics.body_create();
	const RID moving = physics.body_create();
	physics.body_set_mode(fixed, PhysicsServer2D::BODY_MODE_STATIC);
	physics.body_set_mode(moving, PhysicsServer2D::BODY_MODE_RIGID);
	physics.collision_object_set_space(fixed, space);
	physics.collision_object_set_space(moving, space);
	physics.collision_object_set_transform(fixed, Transform2D(0, Vector2()));
	physics.collision_object_set_transform(moving, Transform2D(0, Vector2(20, 0)));
	const RID joint = physics.pin_joint_create(fixed, moving, Vector2(), Vector2());
	assert(joint.is_valid());
	assert(!physics.pin_joint_create(fixed, moving, Vector2(std::numeric_limits<real_t>::infinity(), 0), Vector2()).is_valid());
	physics.space_step(space, 1.0f / 60.0f);
	assert(physics.body_get_linear_velocity(moving).x < 0.0f);
	assert(physics.collision_object_get_transform(moving).origin.x < 20.0f);
	physics.free_rid(joint);
	physics.free_rid(moving);
	physics.free_rid(fixed);
	physics.free_rid(space);
	return 0;
}
