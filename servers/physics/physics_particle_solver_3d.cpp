#include "servers/physics/physics_particle_solver_3d.h"
#include <algorithm>
#include <cmath>
namespace mex {
size_t PhysicsParticleSolver3D::add_particle(const Vector3 &p,real_t w) {
    points.push_back({p,Vector3(),std::isfinite(w)?std::max((real_t)0,w):(real_t)0});
    return points.size()-1;
}
bool PhysicsParticleSolver3D::add_distance(size_t a,size_t b,real_t compliance) {
    if(a>=points.size()||b>=points.size()||a==b||!std::isfinite(compliance)||compliance<0) return false;
    real_t rest=(points[a].position-points[b].position).length();
    if(rest<1e-6f) return false;
    distances.push_back({a,b,rest,compliance,0});return true;
}
bool PhysicsParticleSolver3D::set_inverse_mass(size_t i,real_t w) {
    if(i>=points.size()||!std::isfinite(w)||w<0) return false;
    points[i].inverse_mass=w;if(w==0) points[i].velocity=Vector3();return true;
}
void PhysicsParticleSolver3D::clear() { points.clear();distances.clear(); }
void PhysicsParticleSolver3D::step(real_t dt,const Vector3 &gravity,int substeps,int iterations) {
    if(!std::isfinite(dt)||dt<=0||!std::isfinite(gravity.x)||!std::isfinite(gravity.y)||!std::isfinite(gravity.z)) return;
    substeps=std::clamp(substeps,1,32);iterations=std::clamp(iterations,1,64);
    real_t h=dt/substeps;
    std::vector<Vector3> old(points.size());
    for(int sub=0;sub<substeps;++sub) {
        for(size_t i=0;i<points.size();++i) {
            auto &p=points[i];old[i]=p.position;
            if(p.inverse_mass>0) { p.velocity+=gravity*h;p.position+=p.velocity*h; }
        }
        for(auto &d:distances) d.lambda=0;
        for(int it=0;it<iterations;++it) {
            for(auto &d:distances) {
                auto &a=points[d.a], &b=points[d.b];
                Vector3 delta=b.position-a.position;
                real_t len=delta.length(), w=a.inverse_mass+b.inverse_mass;
                if(len<1e-8f||w<=0) continue;
                real_t alpha=d.compliance/(h*h);
                real_t dl=(-(len-d.rest)-alpha*d.lambda)/(w+alpha);
                d.lambda+=dl;
                Vector3 correction=delta*(dl/len);
                a.position-=correction*a.inverse_mass;
                b.position+=correction*b.inverse_mass;
            }
            if(floor_enabled && std::isfinite(floor_height))
                for(auto &p:points) if(p.inverse_mass>0 && p.position.y<floor_height) p.position.y=floor_height;
        }
        for(size_t i=0;i<points.size();++i)
            if(points[i].inverse_mass>0) points[i].velocity=(points[i].position-old[i])/h;
    }
}
}
