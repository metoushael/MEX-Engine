#include "servers/physics/physics_broad_phase_3d.h"
#include <algorithm>
#include <cmath>
namespace mex {
std::vector<PhysicsBroadPhase3D::Pair> PhysicsBroadPhase3D::compute_pairs(const std::vector<AABB> &bounds) {
    std::vector<size_t> order;
    for(size_t i=0;i<bounds.size();++i) {
        const auto &b=bounds[i]; auto end=b.get_end();
        if(std::isfinite(b.position.x)&&std::isfinite(b.position.y)&&std::isfinite(b.position.z)&&
           std::isfinite(end.x)&&std::isfinite(end.y)&&std::isfinite(end.z)&&
           b.size.x>=0&&b.size.y>=0&&b.size.z>=0) order.push_back(i);
    }
    std::sort(order.begin(),order.end(),[&](size_t a,size_t b){
        return bounds[a].position.x==bounds[b].position.x?a<b:bounds[a].position.x<bounds[b].position.x;
    });
    std::vector<Pair> result;
    for(size_t i=0;i<order.size();++i) {
        size_t a=order[i]; real_t end=bounds[a].get_end().x;
        for(size_t j=i+1;j<order.size();++j) {
            size_t b=order[j]; if(bounds[b].position.x>end) break;
            if(bounds[a].intersects(bounds[b])) result.emplace_back(std::min(a,b),std::max(a,b));
        }
    }
    std::sort(result.begin(),result.end());return result;
}
}
