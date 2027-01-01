#include "servers/physics_server_2d.h"

#include <cassert>

int main() {
	PhysicsServer2D physics;
	const RID space = physics.space_create();
	const RID fast_body = physics.body_create();
	const RID wall = physics.body_create();
	physics.collision_object_set_space(fast_body, space);
	physics.collision_object_set_space(wall, space);
	physics.body_set_mode(fast_body, PhysicsServer2D::BODY_MODE_RIGID);
	physics.collision_object_set_transform(fast_body, Transform2D(0, Vector2(0, 0)));
	physics.collision_object_set_transform(wall, Transform2D(0, Vector2(10, 0)));
	PhysicsServer2D::ShapeData circle;
	circle.type = PhysicsServer2D::SHAPE_CIRCLE;
	circle.radius = 1;
	physics.collision_object_add_shape(fast_body, circle, Transform2D());
	physics.collision_object_add_shape(wall, circle, Transform2D());
	physics.body_set_continuous_collision_detection(fast_body, true);
	assert(physics.body_is_continuous_collision_detection_enabled(fast_body));
	physics.body_set_linear_velocity(fast_body, Vector2(1000, 0));
	physics.space_step(space, 0.02f);
	assert(physics.collision_object_get_transform(fast_body).origin.x < 10.0f);
	assert(physics.body_get_linear_velocity(fast_body).x <= 0.01f);
	physics.free_rid(fast_body);
	physics.free_rid(wall);
	physics.free_rid(space);
	return 0;
}
