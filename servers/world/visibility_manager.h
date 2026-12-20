#pragma once
#include "core/math/aabb.h"
#include "scene/3d/visual_3d.h"
#include "core/memory/memory_manager.h"

// Culling géométrique CPU en amont du RenderingServer : distance et cône caméra.
class VisibilityManager {
public:
 struct Candidate { AABB bounds; bool visible=true; };
 struct Stats { std::size_t tested=0,visible=0,culled=0; };
private: real_t max_distance=1000; Stats stats;
public:
 void set_max_distance(real_t v){max_distance=std::max((real_t)0,v);} real_t get_max_distance()const{return max_distance;}
 bool is_visible(const AABB&bounds,const Camera3D&camera)const;
 void cull(std::vector<Candidate,mex::memory::MemoryAllocator<Candidate>>&items,const Camera3D&camera);
 Stats get_stats()const{return stats;} void reset_stats(){stats=Stats();}
};
