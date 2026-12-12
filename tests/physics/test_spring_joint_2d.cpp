#include "servers/physics_server_2d.h"

#include <cassert>

int main() {
	PhysicsServer2D physics;
	const RID space = physics.space_create();
	physics.space_set_gravity(space, Vector2());
	const RID body_a = physics.body_create();
	const RID body_b = physics.body_create();
	physics.collision_object_set_space(body_a, space);
	physics.collision_object_set_space(body_b, space);
	physics.body_set_mode(body_a, PhysicsServer2D::BODY_MODE_RIGID);
	physics.body_set_mode(body_b, PhysicsServer2D::BODY_MODE_RIGID);
	physics.collision_object_set_transform(body_a, Transform2D(0, Vector2(0, 0)));
	physics.collision_object_set_transform(body_b, Transform2D(0, Vector2(20, 0)));
	const RID spring = physics.spring_joint_create(body_a, body_b, Vector2(), Vector2(), 10.0f, 20.0f, 0.0f);
	assert(spring.is_valid());
	assert(!physics.spring_joint_create(body_a, body_b, Vector2(), Vector2(), -1.0f, 20.0f, 0.0f).is_valid());
	physics.space_step(space, 0.1f);
	const real_t distance = (physics.collision_object_get_transform(body_b).origin - physics.collision_object_get_transform(body_a).origin).length();
	assert(distance < 20.0f);
	physics.free_rid(spring);
	physics.free_rid(body_a);
	physics.free_rid(body_b);
	physics.free_rid(space);
	return 0;
}
