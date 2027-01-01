#include "servers/physics_server_3d.h"
#include <cassert>
#include <cmath>
int main() {
    PhysicsServer3D p;RID s=p.space_create(),a=p.body_create(),b=p.body_create();
    p.space_set_gravity(s,Vector3());p.collision_object_set_space(a,s);p.collision_object_set_space(b,s);
    p.body_set_mode(a,PhysicsServer3D::BODY_MODE_RIGID);
    PhysicsServer3D::ShapeData shape;shape.radius=1;
    p.collision_object_add_shape(a,shape,Transform3D());p.collision_object_add_shape(b,shape,Transform3D());
    p.space_step(s,1.0f/60);
    PhysicsServer3D::SpaceStats stats;
    assert(p.space_get_stats(s,stats));assert(stats.bodies==2&&stats.broad_phase_pairs==1);
    assert(stats.manifolds>=1&&stats.contact_points>=1&&std::isfinite(stats.step_ms));
    assert(p.object_get_space_stats(a,stats));
    p.free_rid(a);p.free_rid(b);p.free_rid(s);assert(!p.space_get_stats(s,stats));
}
