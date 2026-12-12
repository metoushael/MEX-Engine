#include "navigation_agent_3d.h"

#include "scene/navigation/navigation_region_3d.h"

NavigationRegion3D *NavigationAgent3D::find_region() const {
	for (Node *node = get_parent(); node; node = node->get_parent())
		if (NavigationRegion3D *region = Object::cast_to<NavigationRegion3D>(node)) return region;
	return nullptr;
}

void NavigationAgent3D::update_path() const {
	NavigationRegion3D *region = find_region();
	if (!region) { cached_path.clear(); next_path_index = 0; cached_region_id = 0; path_dirty = false; return; }
	const Transform3D transform = region->get_global_transform();
	if (!path_dirty && cached_region_id == region->get_instance_id() && cached_region_revision == region->get_navigation_revision() &&
			cached_region_transform == transform && cached_target == target_position) return;
	cached_path = region->find_path(get_global_position(), target_position);
	cached_region_id = region->get_instance_id();
	cached_region_revision = region->get_navigation_revision();
	cached_region_transform = transform;
	cached_target = target_position;
	next_path_index = 0;
	path_dirty = false;
}

void NavigationAgent3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_target_position", "target"), &NavigationAgent3D::set_target_position);
	ClassDB::bind_method(D_METHOD("get_target_position"), &NavigationAgent3D::get_target_position);
	ClassDB::bind_method(D_METHOD("set_speed", "speed"), &NavigationAgent3D::set_speed);
	ClassDB::bind_method(D_METHOD("get_speed"), &NavigationAgent3D::get_speed);
	ClassDB::bind_method(D_METHOD("set_target_tolerance", "tolerance"), &NavigationAgent3D::set_target_tolerance);
	ClassDB::bind_method(D_METHOD("get_target_tolerance"), &NavigationAgent3D::get_target_tolerance);
	ClassDB::bind_method(D_METHOD("get_next_path_position"), &NavigationAgent3D::get_next_path_position);
	ClassDB::bind_method(D_METHOD("get_desired_velocity"), &NavigationAgent3D::get_desired_velocity);
	ClassDB::bind_method(D_METHOD("is_navigation_finished"), &NavigationAgent3D::is_navigation_finished);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "target_position"), "set_target_position", "get_target_position");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "speed", PROPERTY_HINT_RANGE, "0,10000,0.1"), "set_speed", "get_speed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "target_tolerance", PROPERTY_HINT_RANGE, "0,1000,0.01"), "set_target_tolerance", "get_target_tolerance");
}

void NavigationAgent3D::set_target_position(const Vector3 &p_target) { if (target_position != p_target) { target_position = p_target; path_dirty = true; } }
void NavigationAgent3D::set_speed(float p_speed) { if (std::isfinite(p_speed)) speed = std::max(0.0f, p_speed); }
void NavigationAgent3D::set_target_tolerance(float p_tolerance) { if (std::isfinite(p_tolerance)) target_tolerance = std::max(0.0f, p_tolerance); }

Vector3 NavigationAgent3D::get_next_path_position() const {
	update_path();
	while (next_path_index < cached_path.size()) {
		const Vector3 point = cached_path[next_path_index].as_vector3();
		if ((point - get_global_position()).length() > target_tolerance) return point;
		++next_path_index;
	}
	return target_position;
}

Vector3 NavigationAgent3D::get_desired_velocity() const {
	const Vector3 offset = get_next_path_position() - get_global_position();
	const real_t distance = offset.length();
	return distance <= target_tolerance || distance <= (real_t)CMP_EPSILON ? Vector3() : offset / distance * speed;
}

bool NavigationAgent3D::is_navigation_finished() const {
	update_path();
	return cached_path.is_empty() || next_path_index >= cached_path.size() || (target_position - get_global_position()).length() <= target_tolerance;
}
