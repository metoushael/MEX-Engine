#include "particle_process_material.h"
void ParticleProcessMaterial::_bind_methods(){
#define BIND_PROP(n,t) ClassDB::bind_method(D_METHOD("set_"#n,#n),&ParticleProcessMaterial::set_##n);ClassDB::bind_method(D_METHOD("get_"#n),&ParticleProcessMaterial::get_##n);ADD_PROPERTY(PropertyInfo(Variant::t,#n),"set_"#n,"get_"#n)
 BIND_PROP(direction,VECTOR3);BIND_PROP(gravity,VECTOR3);BIND_PROP(spread,FLOAT);BIND_PROP(initial_velocity_min,FLOAT);BIND_PROP(initial_velocity_max,FLOAT);BIND_PROP(damping,FLOAT);BIND_PROP(color,COLOR);BIND_PROP(color_ramp_end,COLOR);
#undef BIND_PROP
}
