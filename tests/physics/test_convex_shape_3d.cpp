#include "servers/physics_server_3d.h"

#include <cassert>

int main() {
	PhysicsServer3D::ShapeData tetrahedron;
	tetrahedron.type = PhysicsServer3D::SHAPE_CONVEX_MESH;
	tetrahedron.vertices = { Vector3(-1, -1, -1), Vector3(1, -1, -1), Vector3(0, 1, -1), Vector3(0, 0, 1) };
	tetrahedron.indices = { 0, 2, 1, 0, 1, 3, 1, 2, 3, 2, 0, 3 };
	PhysicsServer3D::ShapeData sphere;
	sphere.type = PhysicsServer3D::SHAPE_SPHERE;
	sphere.radius = 0.5f;
	PhysicsServer3D::Manifold manifold;
	assert(PhysicsServer3D::collide_shapes(tetrahedron, Transform3D(), sphere,
			Transform3D(Basis(), Vector3(0, 0, 1.2f)), manifold));
	assert(manifold.count > 0 && manifold.max_depth() > 0);
	assert(!PhysicsServer3D::collide_shapes(tetrahedron, Transform3D(), sphere,
			Transform3D(Basis(), Vector3(0, 0, 2.0f)), manifold));
	PhysicsServer3D::ShapeData malformed = tetrahedron;
	malformed.indices.pop_back();
	assert(!PhysicsServer3D::collide_shapes(malformed, Transform3D(), sphere, Transform3D(), manifold));
	return 0;
}
