#include "servers/physics/physics_particle_solver_3d.h"
#include <cassert>
#include <cmath>
int main() {
    mex::PhysicsParticleSolver3D s;
    auto a=s.add_particle(Vector3(0,2,0),0), b=s.add_particle(Vector3(0,1,0));
    assert(s.add_distance(a,b));assert(!s.add_distance(a,a));
    assert(!s.set_inverse_mass(b,-1));s.set_floor(true,0);
    for(int i=0;i<120;++i) s.step(1.0f/60,Vector3(0,-9.8f,0));
    assert(s.particles()[a].position==Vector3(0,2,0));
    assert(s.particles()[b].position.y>=0);
    assert(std::abs((s.particles()[a].position-s.particles()[b].position).length()-1)<.02f);
    s.clear();assert(s.particles().empty());
}
