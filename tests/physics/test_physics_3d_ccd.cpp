#include "servers/physics_server_3d.h"

#include <cassert>

int main() {
	PhysicsServer3D physics;
	const RID space = physics.space_create();
	physics.space_set_gravity(space, Vector3());
	const RID fast_body = physics.body_create();
	const RID wall = physics.body_create();
	physics.collision_object_set_space(fast_body, space);
	physics.collision_object_set_space(wall, space);
	physics.body_set_mode(fast_body, PhysicsServer3D::BODY_MODE_RIGID);
	physics.collision_object_set_transform(fast_body, Transform3D(Basis(), Vector3(0, 0, 0)));
	physics.collision_object_set_transform(wall, Transform3D(Basis(), Vector3(10, 0, 0)));
	PhysicsServer3D::ShapeData sphere;
	sphere.type = PhysicsServer3D::SHAPE_SPHERE;
	sphere.radius = 1;
	physics.collision_object_add_shape(fast_body, sphere, Transform3D());
	physics.collision_object_add_shape(wall, sphere, Transform3D());
	physics.body_set_continuous_collision_detection(fast_body, true);
	assert(physics.body_is_continuous_collision_detection_enabled(fast_body));
	physics.body_set_linear_velocity(fast_body, Vector3(1000, 0, 0));
	physics.space_step(space, 0.02f);
	assert(physics.collision_object_get_transform(fast_body).origin.x < 10.0f);
	assert(physics.body_get_linear_velocity(fast_body).x <= 0.01f);
	physics.free_rid(fast_body);
	physics.free_rid(wall);
	physics.free_rid(space);
	return 0;
}
