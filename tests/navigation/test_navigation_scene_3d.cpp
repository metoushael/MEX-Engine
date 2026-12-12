#include "scene/navigation/navigation_agent_3d.h"
#include "scene/navigation/navigation_region_3d.h"

#include <cassert>

static Array rectangle(float x0, float z0, float x1, float z1) {
	Array points;
	points.push_back(Variant(Vector3(x0, 0, z0)));
	points.push_back(Variant(Vector3(x1, 0, z0)));
	points.push_back(Variant(Vector3(x1, 0, z1)));
	points.push_back(Variant(Vector3(x0, 0, z1)));
	return points;
}

int main() {
	NavigationRegion3D region;
	NavigationAgent3D agent;
	region.set_position(Vector3(0, 5, 0));
	region.add_child(&agent);
	agent.set_position(Vector3(2, 0, 2));
	assert(region.add_navigation_polygon(1, rectangle(0, 0, 10, 10)));
	assert(region.add_navigation_polygon(2, rectangle(10, 0, 20, 10)));
	agent.set_target_position(Vector3(18, 5, 2));
	agent.set_speed(3);
	assert((agent.get_next_path_position() - Vector3(18, 5, 2)).length() < 0.001f);
	assert((agent.get_desired_velocity() - Vector3(3, 0, 0)).length() < 0.001f);
	assert(!agent.is_navigation_finished());
	Array invalid;
	invalid.push_back(Variant(Vector3(1, 3, 1)));
	assert(!region.add_navigation_polygon(3, invalid)); // surface attendue dans le plan local XZ
	return 0;
}
