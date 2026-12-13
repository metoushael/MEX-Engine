#include "servers/physics_server_3d.h"

#include <cassert>
#include <cmath>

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
	const RID thin_fast_body = physics.body_create();
	const RID thin_wall = physics.body_create();
	physics.collision_object_set_space(thin_fast_body, space);
	physics.collision_object_set_space(thin_wall, space);
	physics.body_set_mode(thin_fast_body, PhysicsServer3D::BODY_MODE_RIGID);
	physics.collision_object_set_transform(thin_fast_body, Transform3D(Basis(), Vector3(0, 4, 0)));
	physics.collision_object_set_transform(thin_wall, Transform3D(Basis(), Vector3(0.025f, 4, 0)));
	PhysicsServer3D::ShapeData tiny_sphere;
	tiny_sphere.type = PhysicsServer3D::SHAPE_SPHERE;
	tiny_sphere.radius = 0.001f;
	physics.collision_object_add_shape(thin_fast_body, tiny_sphere, Transform3D());
	physics.collision_object_add_shape(thin_wall, tiny_sphere, Transform3D());
	physics.body_set_continuous_collision_detection(thin_fast_body, true);
	physics.body_set_linear_velocity(thin_fast_body, Vector3(10, 0, 0));
	physics.space_step(space, 0.01f);
	assert(physics.collision_object_get_transform(thin_fast_body).origin.x < 0.025f);
	physics.free_rid(thin_fast_body);
	physics.free_rid(thin_wall);
	const RID rotating_body = physics.body_create();
	const RID rotating_obstacle = physics.body_create();
	physics.collision_object_set_space(rotating_body, space);
	physics.collision_object_set_space(rotating_obstacle, space);
	physics.body_set_mode(rotating_body, PhysicsServer3D::BODY_MODE_RIGID);
	physics.collision_object_set_transform(rotating_body, Transform3D(Basis(), Vector3(0, 10, 0)));
	physics.collision_object_set_transform(rotating_obstacle, Transform3D(Basis(), Vector3(0, 10.8f, 0)));
	PhysicsServer3D::ShapeData rod;
	rod.type = PhysicsServer3D::SHAPE_BOX;
	rod.half_extents = Vector3(1.0f, 0.01f, 0.01f);
	PhysicsServer3D::ShapeData pivot_obstacle;
	pivot_obstacle.type = PhysicsServer3D::SHAPE_SPHERE;
	pivot_obstacle.radius = 0.1f;
	physics.collision_object_add_shape(rotating_body, rod, Transform3D());
	physics.collision_object_add_shape(rotating_obstacle, pivot_obstacle, Transform3D());
	physics.body_set_continuous_collision_detection(rotating_body, true);
	physics.body_set_linear_velocity(rotating_body, Vector3());
	physics.body_set_angular_velocity(rotating_body, Vector3(0, 0, 628.3185f));
	physics.space_step(space, 0.01f);
	const real_t swept_angle = physics.collision_object_get_transform(rotating_body).basis.get_euler().z;
	assert(swept_angle > 0.1f && swept_angle < 1.0f); // rotation sweep stops the rod before the obstacle
	assert(std::fabs(physics.body_get_angular_velocity(rotating_body).z) < 628.3185f);
	physics.free_rid(rotating_body);
	physics.free_rid(rotating_obstacle);
	physics.free_rid(space);
	return 0;
}
