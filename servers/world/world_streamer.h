#pragma once
#include "scene/3d/node_3d.h"
#include "servers/world/world_region.h"
#include "core/jobs/job_scheduler.h"
#include <future>

// Orchestre les décisions de streaming. Le worker ne touche jamais au SceneTree :
// il calcule uniquement les distances sur un snapshot, puis le thread principal applique.
class WorldStreamer : public Node3D {
 GDCLASS(WorldStreamer,Node3D)
 struct RegionSnapshot { Vector3 position,half_bounds; real_t load_distance=256,unload_distance=320; bool loaded=false; };
 std::vector<WorldRegion*,mex::memory::MemoryAllocator<WorldRegion*>> regions;
 std::vector<WorldRegion*,mex::memory::MemoryAllocator<WorldRegion*>> pending_regions;
 std::future<std::vector<bool>> pending; bool job_pending=false;
 real_t update_interval=0.2f,elapsed=0; std::size_t last_loaded=0,last_unloaded=0;
 void _refresh_regions(); void _schedule_update(); void _apply_result(const std::vector<bool>&desired);
protected: void _notification(int what); static void _bind_methods();
public:
 void register_region(WorldRegion*region); void unregister_region(WorldRegion*region);
 void set_update_interval(real_t v){update_interval=std::max((real_t)0.02,v);} real_t get_update_interval()const{return update_interval;}
 int get_region_count()const{return (int)regions.size();} int get_loaded_region_count()const;
 void update_now(); std::size_t get_last_loaded_count()const{return last_loaded;} std::size_t get_last_unloaded_count()const{return last_unloaded;}
 ~WorldStreamer();
};
