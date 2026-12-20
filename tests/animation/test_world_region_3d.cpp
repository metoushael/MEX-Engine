#include "scene/3d/world_region_3d.h"

#include <cassert>

int main() {
	WorldRegion3D region;
	region.set_load_distance(100.0f);
	region.set_unload_distance(20.0f);
	assert(region.get_load_distance() == 100.0f);
	assert(region.get_unload_distance() >= region.get_load_distance());
	assert(!region.is_region_loaded());
	region.set_scene_path("res://world/zone.scn");
	assert(region.get_scene_path() == "res://world/zone.scn");
	return 0;
}
