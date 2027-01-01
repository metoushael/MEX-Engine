#include "benchmark_common.h"
#include "servers/physics_server_3d.h"
int main() {
    PhysicsServer3D physics;
    RID space=physics.space_create();
    std::vector<RID> bodies;
    for(int i=0;i<1000;++i) {
        RID b=physics.body_create();
        physics.body_set_mode(b,PhysicsServer3D::BODY_MODE_RIGID);
        physics.collision_object_set_space(b,space);
        physics.collision_object_set_transform(b,Transform3D(Basis(),Vector3(i%10,(i/10)%10,i/100)));
        bodies.push_back(b);
    }
    measure_benchmark("rigid_bodies_no_shapes_1000",100,[&](int) { physics.space_step(space,1.0f/60); return 0.0; });
    for(RID b:bodies) physics.free_rid(b);
    physics.free_rid(space);
}
