#include "world_region_3d.h"

#include "scene/3d/visual_3d.h"
#include "scene/main/scene_tree.h"

void WorldRegion3D::_notification(int p_what) {
	if (p_what == NOTIFICATION_ENTER_TREE) set_process_internal(true);
	if (p_what == NOTIFICATION_INTERNAL_PROCESS) _update_streaming();
	if (p_what == NOTIFICATION_EXIT_TREE) { set_process_internal(false); _unload_content(); }
}

void WorldRegion3D::_unload_content() {
	if (content) {
		content->queue_free();
		content = nullptr;
	}
}

void WorldRegion3D::_update_streaming() {
	if (!is_inside_tree() || !get_tree() || scene_path.empty()) return;
	Camera3D *camera = Object::cast_to<Camera3D>(ObjectDB::get_instance(get_tree()->get_current_camera_3d()));
	if (!camera) return;
	const real_t distance = (camera->get_global_position() - get_global_position()).length();
	if (content) {
		if (distance > unload_distance) _unload_content();
		return;
	}
	if (distance > load_distance) return;
	Error error = OK;
	Ref<PackedScene> packed = ResourceLoader::load(scene_path, &error);
	if (packed.is_null() || !packed->can_instantiate()) {
		last_error = "Impossible de charger la région '" + scene_path + "' (erreur " + std::to_string((int)error) + ").";
		return;
	}
	Node *instance = packed->instantiate();
	if (!instance) { last_error = "La scène de région ne peut pas être instanciée : " + scene_path; return; }
	instance->set_name("RegionContent");
	add_child(instance);
	content = instance;
	last_error.clear();
}

void WorldRegion3D::set_scene_path(const String &p_path) {
	if (scene_path == p_path) return;
	_unload_content();
	scene_path = p_path;
	last_error.clear();
	if (is_inside_tree()) _update_streaming();
}

void WorldRegion3D::set_load_distance(real_t p_distance) {
	if (!std::isfinite(p_distance)) return;
	load_distance = std::max(0.0f, p_distance);
	unload_distance = std::max(unload_distance, load_distance);
}

void WorldRegion3D::set_unload_distance(real_t p_distance) {
	if (!std::isfinite(p_distance)) return;
	unload_distance = std::max(load_distance, p_distance);
}

void WorldRegion3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_scene_path", "path"), &WorldRegion3D::set_scene_path);
	ClassDB::bind_method(D_METHOD("get_scene_path"), &WorldRegion3D::get_scene_path);
	ClassDB::bind_method(D_METHOD("set_load_distance", "distance"), &WorldRegion3D::set_load_distance);
	ClassDB::bind_method(D_METHOD("get_load_distance"), &WorldRegion3D::get_load_distance);
	ClassDB::bind_method(D_METHOD("set_unload_distance", "distance"), &WorldRegion3D::set_unload_distance);
	ClassDB::bind_method(D_METHOD("get_unload_distance"), &WorldRegion3D::get_unload_distance);
	ClassDB::bind_method(D_METHOD("is_region_loaded"), &WorldRegion3D::is_region_loaded);
	ClassDB::bind_method(D_METHOD("get_last_error"), &WorldRegion3D::get_last_error);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "scene_path"), "set_scene_path", "get_scene_path");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "load_distance", PROPERTY_HINT_RANGE, "0,100000,1"), "set_load_distance", "get_load_distance");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "unload_distance", PROPERTY_HINT_RANGE, "0,100000,1"), "set_unload_distance", "get_unload_distance");
}
