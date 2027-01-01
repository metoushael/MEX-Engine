#pragma once

#include "scene/2d/node_2d.h"

class NavigationRegion2D;

class NavigationAgent2D : public Node2D {
	GDCLASS(NavigationAgent2D, Node2D)

	Vector2 target_position;
	float speed = 4.0f;
	float target_tolerance = 0.05f;
	mutable Array cached_path;
	mutable int next_path_index = 0;
	mutable uint64_t cached_region_revision = 0;
	mutable ObjectID cached_region_id = 0;
	mutable Transform2D cached_region_transform;
	mutable Vector2 cached_target;
	mutable bool path_dirty = true;

	NavigationRegion2D *find_region() const;
	void update_path() const;

protected:
	static void _bind_methods();

public:
	void set_target_position(const Vector2 &p_target);
	Vector2 get_target_position() const { return target_position; }
	void set_speed(float p_speed);
	float get_speed() const { return speed; }
	void set_target_tolerance(float p_tolerance);
	float get_target_tolerance() const { return target_tolerance; }
	Vector2 get_next_path_position() const;
	Vector2 get_desired_velocity() const;
	bool is_navigation_finished() const;
};
