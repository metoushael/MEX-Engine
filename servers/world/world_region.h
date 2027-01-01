#pragma once
#include "scene/3d/node_3d.h"
#include "scene/resources/packed_scene.h"
class WorldRegion : public Node3D {
 GDCLASS(WorldRegion,Node3D)
 String scene_path; Vector3 bounds=Vector3(128,128,128); real_t load_distance=256,unload_distance=320; bool loaded=false,desired_loaded=false; Node*content=nullptr; String last_error;
 void _load_content(); void _unload_content();
protected: void _notification(int what); static void _bind_methods();
public:
 void set_scene_path(const String&v); String get_scene_path()const{return scene_path;}
 void set_bounds(const Vector3&v){bounds=Vector3(std::max(1.0f,v.x),std::max(1.0f,v.y),std::max(1.0f,v.z));} Vector3 get_bounds()const{return bounds;}
 void set_load_distance(real_t v){load_distance=std::max((real_t)0,v);unload_distance=std::max(unload_distance,load_distance);} real_t get_load_distance()const{return load_distance;}
 void set_unload_distance(real_t v){unload_distance=std::max(load_distance,v);} real_t get_unload_distance()const{return unload_distance;}
 bool is_loaded()const{return loaded;} void set_streaming_enabled(bool v); String get_last_error()const{return last_error;}
 void request_load(); void request_unload();
};
