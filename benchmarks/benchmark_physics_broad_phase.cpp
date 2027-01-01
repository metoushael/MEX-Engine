#include "benchmark_common.h"
#include "servers/physics/physics_broad_phase_3d.h"
int main() {
    std::vector<AABB> boxes;
    for(int i=0;i<1000;++i) boxes.emplace_back(Vector3((i%10)*1.5f,((i/10)%10)*1.5f,(i/100)*1.5f),Vector3(2,2,2));
    measure_benchmark("broad_phase_1000",200,[&](int) { return (double)mex::PhysicsBroadPhase3D::compute_pairs(boxes).size(); });
}
