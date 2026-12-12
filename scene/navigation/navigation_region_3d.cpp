#include "navigation_region_3d.h"

void NavigationRegion3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("add_navigation_polygon", "id", "vertices"), &NavigationRegion3D::add_navigation_polygon);
	ClassDB::bind_method(D_METHOD("remove_navigation_polygon", "id"), &NavigationRegion3D::remove_navigation_polygon);
	ClassDB::bind_method(D_METHOD("set_navigation_polygon_enabled", "id", "enabled"), &NavigationRegion3D::set_navigation_polygon_enabled);
	ClassDB::bind_method(D_METHOD("find_path", "start_global", "target_global"), &NavigationRegion3D::find_path);
}

bool NavigationRegion3D::add_navigation_polygon(uint32_t p_id, const Array &p_vertices) {
	std::vector<mex::navigation::Point2> vertices;
	vertices.reserve((size_t)p_vertices.size());
	for (const Variant &value : p_vertices.vec()) {
		if (value.get_type() != Variant::VECTOR3) return false;
		const Vector3 point = value.as_vector3();
		if (!std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z) || std::fabs(point.y) > 0.001f) return false;
		vertices.push_back({ point.x, point.z });
	}
	if (!navigation_mesh.add_polygon(p_id, std::move(vertices))) return false;
	++revision;
	return true;
}

bool NavigationRegion3D::remove_navigation_polygon(uint32_t p_id) {
	if (!navigation_mesh.remove_polygon(p_id)) return false;
	++revision;
	return true;
}

bool NavigationRegion3D::set_navigation_polygon_enabled(uint32_t p_id, bool p_enabled) {
	if (!navigation_mesh.set_polygon_enabled(p_id, p_enabled)) return false;
	++revision;
	return true;
}

Array NavigationRegion3D::find_path(const Vector3 &p_start_global, const Vector3 &p_target_global) const {
	const Vector3 start = to_local(p_start_global), target = to_local(p_target_global);
	const mex::navigation::MeshPath path = navigation_mesh.find_path({ start.x, start.z }, { target.x, target.z });
	Array result;
	if (!path.found) return result;
	for (const mex::navigation::Point2 &point : path.points) result.push_back(Variant(to_global(Vector3(point.x, 0, point.y))));
	return result;
}
