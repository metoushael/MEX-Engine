#pragma once
#include "core/math/vector3.h"
#include <vector>

namespace mex {
// Particules en repère local. Les contraintes de distance utilisent XPBD.
class PhysicsParticleSolver3D {
public:
    struct Particle { Vector3 position, velocity; real_t inverse_mass=1; };
    struct Distance { size_t a=0,b=0; real_t rest=0, compliance=0, lambda=0; };
    size_t add_particle(const Vector3 &position, real_t inverse_mass=1);
    bool add_distance(size_t a,size_t b,real_t compliance=0);
    bool set_inverse_mass(size_t i,real_t inverse_mass);
    void clear();
    void step(real_t dt,const Vector3 &gravity,int substeps=4,int iterations=8);
    void set_floor(bool enabled,real_t height=0) { floor_enabled=enabled;floor_height=height; }
    const std::vector<Particle> &particles() const { return points; }
private:
    std::vector<Particle> points;
    std::vector<Distance> distances;
    bool floor_enabled=false;
    real_t floor_height=0;
};
}
