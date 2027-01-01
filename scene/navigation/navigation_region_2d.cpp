#include "navigation_region_2d.h"

void NavigationRegion2D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("add_navigation_polygon", "id", "vertices"), &NavigationRegion2D::add_navigation_polygon);
	ClassDB::bind_method(D_METHOD("remove_navigation_polygon", "id"), &NavigationRegion2D::remove_navigation_polygon);
	ClassDB::bind_method(D_METHOD("set_navigation_polygon_enabled", "id", "enabled"), &NavigationRegion2D::set_navigation_polygon_enabled);
	ClassDB::bind_method(D_METHOD("find_path", "start_global", "target_global"), &NavigationRegion2D::find_path);
}

bool NavigationRegion2D::add_navigation_polygon(uint32_t p_id, const Array &p_vertices) {
	std::vector<mex::navigation::Point2> vertices;
	vertices.reserve((size_t)p_vertices.size());
	for (const Variant &value : p_vertices.vec()) {
		if (value.get_type() != Variant::VECTOR2) {
			return false;
		}
		const Vector2 point = value.as_vector2();
		vertices.push_back({ (float)point.x, (float)point.y });
	}
	if (!navigation_mesh.add_polygon(p_id, std::move(vertices))) {
		return false;
	}
	++revision;
	return true;
}

bool NavigationRegion2D::remove_navigation_polygon(uint32_t p_id) {
	if (!navigation_mesh.remove_polygon(p_id)) {
		return false;
	}
	++revision;
	return true;
}

bool NavigationRegion2D::set_navigation_polygon_enabled(uint32_t p_id, bool p_enabled) {
	if (!navigation_mesh.set_polygon_enabled(p_id, p_enabled)) {
		return false;
	}
	++revision;
	return true;
}

Array NavigationRegion2D::find_path(const Vector2 &p_start_global, const Vector2 &p_target_global) const {
	const Vector2 start = to_local(p_start_global);
	const Vector2 target = to_local(p_target_global);
	const mex::navigation::MeshPath path = navigation_mesh.find_path(
		{ (float)start.x, (float)start.y }, { (float)target.x, (float)target.y });
	Array result;
	if (!path.found) {
		return result;
	}
	for (const mex::navigation::Point2 &point : path.points) {
		result.push_back(Variant(to_global(Vector2(point.x, point.y))));
	}
	return result;
}
