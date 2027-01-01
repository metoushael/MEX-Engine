#pragma once

#include "scene/3d/node_3d.h"

class NavigationRegion3D;

class NavigationAgent3D : public Node3D {
	GDCLASS(NavigationAgent3D, Node3D)
	Vector3 target_position;
	float speed = 4.0f;
	float target_tolerance = 0.1f;
	mutable Array cached_path;
	mutable int next_path_index = 0;
	mutable uint64_t cached_region_revision = 0;
	mutable ObjectID cached_region_id = 0;
	mutable Transform3D cached_region_transform;
	mutable Vector3 cached_target;
	mutable bool path_dirty = true;
	NavigationRegion3D *find_region() const;
	void update_path() const;

protected:
	static void _bind_methods();

public:
	void set_target_position(const Vector3 &p_target);
	Vector3 get_target_position() const { return target_position; }
	void set_speed(float p_speed);
	float get_speed() const { return speed; }
	void set_target_tolerance(float p_tolerance);
	float get_target_tolerance() const { return target_tolerance; }
	Vector3 get_next_path_position() const;
	Vector3 get_desired_velocity() const;
	bool is_navigation_finished() const;
};
