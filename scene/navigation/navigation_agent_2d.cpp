#include "navigation_agent_2d.h"

#include "scene/navigation/navigation_region_2d.h"

#include <algorithm>
#include <cmath>

NavigationRegion2D *NavigationAgent2D::find_region() const {
	for (Node *node = get_parent(); node; node = node->get_parent()) {
		if (NavigationRegion2D *region = Object::cast_to<NavigationRegion2D>(node)) {
			return region;
		}
	}
	return nullptr;
}

void NavigationAgent2D::update_path() const {
	NavigationRegion2D *region = find_region();
	if (!region) {
		cached_path.clear();
		next_path_index = 0;
		cached_region_id = 0;
		path_dirty = false;
		return;
	}
	const uint64_t region_revision = region->get_navigation_revision();
	const Transform2D region_transform = region->get_global_transform();
	if (!path_dirty && cached_region_id == region->get_instance_id() && cached_region_revision == region_revision &&
		cached_region_transform == region_transform && cached_target == target_position) {
		return;
	}
	cached_path = region->find_path(get_global_position(), target_position);
	cached_region_id = region->get_instance_id();
	cached_region_revision = region_revision;
	cached_region_transform = region_transform;
	cached_target = target_position;
	next_path_index = 0;
	path_dirty = false;
}

void NavigationAgent2D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_target_position", "target"), &NavigationAgent2D::set_target_position);
	ClassDB::bind_method(D_METHOD("get_target_position"), &NavigationAgent2D::get_target_position);
	ClassDB::bind_method(D_METHOD("set_speed", "speed"), &NavigationAgent2D::set_speed);
	ClassDB::bind_method(D_METHOD("get_speed"), &NavigationAgent2D::get_speed);
	ClassDB::bind_method(D_METHOD("set_target_tolerance", "tolerance"), &NavigationAgent2D::set_target_tolerance);
	ClassDB::bind_method(D_METHOD("get_target_tolerance"), &NavigationAgent2D::get_target_tolerance);
	ClassDB::bind_method(D_METHOD("get_next_path_position"), &NavigationAgent2D::get_next_path_position);
	ClassDB::bind_method(D_METHOD("get_desired_velocity"), &NavigationAgent2D::get_desired_velocity);
	ClassDB::bind_method(D_METHOD("is_navigation_finished"), &NavigationAgent2D::is_navigation_finished);
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "target_position"), "set_target_position", "get_target_position");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "speed", PROPERTY_HINT_RANGE, "0,10000,0.1"), "set_speed", "get_speed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "target_tolerance", PROPERTY_HINT_RANGE, "0,1000,0.01"), "set_target_tolerance", "get_target_tolerance");
}

void NavigationAgent2D::set_target_position(const Vector2 &p_target) {
	if (target_position == p_target) {
		return;
	}
	target_position = p_target;
	path_dirty = true;
}

void NavigationAgent2D::set_speed(float p_speed) {
	if (std::isfinite(p_speed)) {
		speed = std::max(0.0f, p_speed);
	}
}

void NavigationAgent2D::set_target_tolerance(float p_tolerance) {
	if (std::isfinite(p_tolerance)) {
		target_tolerance = std::max(0.0f, p_tolerance);
	}
}

Vector2 NavigationAgent2D::get_next_path_position() const {
	update_path();
	while (next_path_index < cached_path.size()) {
		const Vector2 waypoint = cached_path[next_path_index].as_vector2();
		if ((waypoint - get_global_position()).length() > target_tolerance) {
			return waypoint;
		}
		++next_path_index;
	}
	return target_position;
}

Vector2 NavigationAgent2D::get_desired_velocity() const {
	const Vector2 offset = get_next_path_position() - get_global_position();
	const real_t distance = offset.length();
	if (distance <= target_tolerance || distance <= (real_t)CMP_EPSILON) {
		return Vector2();
	}
	return offset / distance * speed;
}

bool NavigationAgent2D::is_navigation_finished() const {
	update_path();
	return cached_path.is_empty() || next_path_index >= cached_path.size() ||
		(target_position - get_global_position()).length() <= target_tolerance;
}
