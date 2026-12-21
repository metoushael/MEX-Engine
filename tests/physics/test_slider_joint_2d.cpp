#include "servers/physics_server_2d.h"

#include <cassert>
#include <cmath>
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
	physics.collision_object_set_transform(moving, Transform2D(0, Vector2(0, 20)));
	physics.body_set_linear_velocity(moving, Vector2(10, 0));
	physics.body_set_angular_velocity(moving, 1.0f);
	const RID joint = physics.slider_joint_create(fixed, moving, Vector2(), Vector2(), Vector2(1, 0));
	assert(joint.is_valid());
	assert(!physics.slider_joint_create(fixed, moving, Vector2(), Vector2(), Vector2()).is_valid());
	assert(!physics.slider_joint_create(fixed, moving, Vector2(std::numeric_limits<real_t>::infinity(), 0), Vector2(), Vector2(1, 0)).is_valid());
	physics.space_step(space, 1.0f / 60.0f);
	const Vector2 velocity = physics.body_get_linear_velocity(moving);
	assert(std::fabs(velocity.x - 10.0f) < 0.01f);
	assert(velocity.y < 0.0f);
	assert(std::fabs(physics.body_get_angular_velocity(moving)) < 0.01f);
	const Transform2D transform = physics.collision_object_get_transform(moving);
	assert(transform.origin.x > 0.0f && transform.origin.y < 20.0f);
	physics.free_rid(joint);
	physics.free_rid(moving);
	physics.free_rid(fixed);
	physics.free_rid(space);
	return 0;
}
