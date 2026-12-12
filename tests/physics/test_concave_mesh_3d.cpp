#include "servers/physics_server_3d.h"

#include <cassert>

int main() {
	PhysicsServer3D::ShapeData floor_mesh;
	floor_mesh.type = PhysicsServer3D::SHAPE_CONCAVE_MESH;
	floor_mesh.vertices = { Vector3(-2, 0, -2), Vector3(2, 0, -2), Vector3(2, 0, 2), Vector3(-2, 0, 2) };
	floor_mesh.indices = { 0, 1, 2, 0, 2, 3 };
	PhysicsServer3D::ShapeData sphere;
	sphere.type = PhysicsServer3D::SHAPE_SPHERE;
	sphere.radius = 0.5f;
	PhysicsServer3D::Manifold manifold;
	assert(PhysicsServer3D::collide_shapes(sphere, Transform3D(Basis(), Vector3(0, 0.4f, 0)), floor_mesh, Transform3D(), manifold));
	assert(manifold.count > 0 && manifold.max_depth() > 0);
	assert(!PhysicsServer3D::collide_shapes(sphere, Transform3D(Basis(), Vector3(0, 1.0f, 0)), floor_mesh, Transform3D(), manifold));
	PhysicsServer3D::ShapeData box;
	box.type = PhysicsServer3D::SHAPE_BOX;
	box.half_extents = Vector3(0.5f, 0.5f, 0.5f);
	assert(PhysicsServer3D::collide_shapes(box, Transform3D(Basis(), Vector3(0, 0.4f, 0)), floor_mesh, Transform3D(), manifold));
	PhysicsServer3D::ShapeData capsule;
	capsule.type = PhysicsServer3D::SHAPE_CAPSULE;
	capsule.radius = 0.25f;
	capsule.height = 1.0f;
	assert(PhysicsServer3D::collide_shapes(capsule, Transform3D(Basis(), Vector3(0, 0.35f, 0)), floor_mesh, Transform3D(), manifold));
	PhysicsServer3D::ShapeData malformed = floor_mesh;
	malformed.indices.pop_back();
	assert(!PhysicsServer3D::collide_shapes(sphere, Transform3D(), malformed, Transform3D(), manifold));
	return 0;
}
