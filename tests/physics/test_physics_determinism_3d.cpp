#include "servers/physics/physics_broad_phase_3d.h"
#include "servers/physics/physics_particle_solver_3d.h"
#include <cassert>
#include <cmath>

int main() {
    std::vector<AABB> boxes;
    for(int i=0;i<1000;++i)
        boxes.emplace_back(Vector3((i%10)*1.5f,((i/10)%10)*1.5f,(i/100)*1.5f),Vector3(2,2,2));
    auto pairs=mex::PhysicsBroadPhase3D::compute_pairs(boxes);
    assert(!pairs.empty());
    assert(pairs==mex::PhysicsBroadPhase3D::compute_pairs(boxes));
    mex::PhysicsParticleSolver3D a,b;
    for(int i=0;i<32;++i) {
        a.add_particle(Vector3(i*.1f,2,0),i?1:0);
        b.add_particle(Vector3(i*.1f,2,0),i?1:0);
        if(i) { a.add_distance(i-1,i); b.add_distance(i-1,i); }
    }
    for(int step=0;step<300;++step) {
        a.step(1.0f/60,Vector3(0,-9.8f,0));
        b.step(1.0f/60,Vector3(0,-9.8f,0));
    }
    for(size_t i=0;i<a.particles().size();++i) {
        auto p=a.particles()[i].position, q=b.particles()[i].position;
        assert(std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z));
        assert((p-q).length()<1e-6f);
    }
}
