#include "servers/physics/physics_broad_phase_3d.h"
#include <cassert>
#include <limits>
#include <random>
int main() {
    std::mt19937 rng(42);std::uniform_real_distribution<float> p(-20,20),e(0,4);
    std::vector<AABB> boxes;
    for(int i=0;i<500;++i) boxes.emplace_back(Vector3(p(rng),p(rng),p(rng)),Vector3(e(rng),e(rng),e(rng)));
    std::vector<mex::PhysicsBroadPhase3D::Pair> expected;
    for(size_t i=0;i<boxes.size();++i) for(size_t j=i+1;j<boxes.size();++j)
        if(boxes[i].intersects(boxes[j])) expected.emplace_back(i,j);
    assert(mex::PhysicsBroadPhase3D::compute_pairs(boxes)==expected);
    boxes.emplace_back(Vector3(std::numeric_limits<float>::quiet_NaN(),0,0),Vector3(1,1,1));
    assert(mex::PhysicsBroadPhase3D::compute_pairs(boxes)==expected);
    assert(mex::PhysicsBroadPhase3D::compute_pairs({}).empty());
}
