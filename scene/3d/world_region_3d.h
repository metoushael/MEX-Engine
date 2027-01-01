#pragma once

#include "scene/3d/node_3d.h"
#include "scene/resources/packed_scene.h"

// Région de monde chargée près de la caméra active et libérée après une marge de distance.
class WorldRegion3D : public Node3D {
	GDCLASS(WorldRegion3D, Node3D)
	String scene_path;
	real_t load_distance = 256.0f;
	real_t unload_distance = 320.0f;
	Node *content = nullptr;
	String last_error;
	void _update_streaming();
	void _unload_content();

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_scene_path(const String &p_path);
	String get_scene_path() const { return scene_path; }
	void set_load_distance(real_t p_distance);
	real_t get_load_distance() const { return load_distance; }
	void set_unload_distance(real_t p_distance);
	real_t get_unload_distance() const { return unload_distance; }
	bool is_region_loaded() const { return content != nullptr; }
	String get_last_error() const { return last_error; }
};
