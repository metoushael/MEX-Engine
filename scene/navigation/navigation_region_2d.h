#pragma once

#include "scene/2d/node_2d.h"
#include "servers/navigation/navigation_mesh.h"

class NavigationRegion2D : public Node2D {
	GDCLASS(NavigationRegion2D, Node2D)

	mex::navigation::NavigationMesh navigation_mesh;
	uint64_t revision = 0;

protected:
	static void _bind_methods();

public:
	bool add_navigation_polygon(uint32_t p_id, const Array &p_vertices);
	bool remove_navigation_polygon(uint32_t p_id);
	bool set_navigation_polygon_enabled(uint32_t p_id, bool p_enabled);
	Array find_path(const Vector2 &p_start_global, const Vector2 &p_target_global) const;
	uint64_t get_navigation_revision() const { return revision; }
};
