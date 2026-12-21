#include "scene/navigation/navigation_agent_2d.h"
#include "scene/navigation/navigation_region_2d.h"

#include <cassert>

static Array rectangle(float x0, float y0, float x1, float y1) {
	Array points;
	points.push_back(Variant(Vector2(x0, y0)));
	points.push_back(Variant(Vector2(x1, y0)));
	points.push_back(Variant(Vector2(x1, y1)));
	points.push_back(Variant(Vector2(x0, y1)));
	return points;
}

int main() {
	NavigationRegion2D region;
	NavigationAgent2D agent;
	region.set_position(Vector2(100, 50));
	region.add_child(&agent);
	agent.set_position(Vector2(2, 2));
	assert(region.add_navigation_polygon(1, rectangle(0, 0, 10, 10)));
	assert(region.add_navigation_polygon(2, rectangle(10, 0, 20, 10)));
	assert(!region.add_navigation_polygon(1, rectangle(0, 0, 10, 10)));

	// Le point global tient compte du transform de la région ; l'agent ne déplace
	// pas lui-même un body et fournit la vitesse au contrôleur physique.
	agent.set_target_position(Vector2(118, 52));
	agent.set_speed(5.0f);
	const Vector2 next = agent.get_next_path_position();
	assert(next == Vector2(118, 52));
	assert(agent.get_desired_velocity() == Vector2(5, 0));
	assert(!agent.is_navigation_finished());
	region.set_position(Vector2(200, 50));
	assert(agent.is_navigation_finished()); // le chemin est recalculé quand la région bouge
	region.set_position(Vector2(100, 50));
	agent.set_position(Vector2(2, 2));
	assert(!agent.is_navigation_finished());

	agent.set_position(Vector2(18, 2));
	assert(agent.is_navigation_finished());
	assert(region.set_navigation_polygon_enabled(2, false));
	assert(region.find_path(Vector2(102, 52), Vector2(118, 52)).is_empty());

	Array invalid;
	invalid.push_back(Variant(7));
	assert(!region.add_navigation_polygon(4, invalid));
	return 0;
}
