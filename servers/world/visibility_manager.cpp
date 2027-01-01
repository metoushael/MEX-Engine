#include "visibility_manager.h"
#include <cmath>
bool VisibilityManager::is_visible(const AABB&b,const Camera3D&c)const{Vector3 center=b.get_center();Vector3 delta=center-c.get_global_position();real_t distance=delta.length();if(distance>max_distance||distance>c.get_far())return false;if(distance<0.001f)return true;Vector3 forward=c.get_forward();real_t cos_half=std::cos(c.get_fov()*0.00872664626f);real_t radius=b.size.length()*0.5f;return delta.normalized().dot(forward)>=cos_half-(radius/distance);}
void VisibilityManager::cull(std::vector<Candidate,mex::memory::MemoryAllocator<Candidate>>&items,const Camera3D&camera){stats=Stats();for(auto&i:items){++stats.tested;i.visible=is_visible(i.bounds,camera);if(i.visible)++stats.visible;else ++stats.culled;}}
