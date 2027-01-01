#include "benchmark_common.h"
#include "servers/physics/physics_particle_solver_3d.h"
int main() {
    mex::PhysicsParticleSolver3D solver;
    for(int i=0;i<128;++i) solver.add_particle(Vector3(0,-i*.1f,0),i?1:0);
    for(int i=1;i<128;++i) solver.add_distance(i-1,i);
    measure_benchmark("xpbd_chain_128",1000,[&](int) {
        solver.step(1.0f/60,Vector3(0,-9.8f,0));
        return solver.particles().back().position.y;
    });
}
