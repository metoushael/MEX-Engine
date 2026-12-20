#pragma once
#include "core/math/vector3.h"
#include "core/object/ref_counted.h"
#include "core/math/color.h"

// Paramètres CPU/GPU indépendants du backend pour le traitement des particules.
class ParticleProcessMaterial : public RefCounted {
 GDCLASS(ParticleProcessMaterial, RefCounted)
 Vector3 direction=Vector3(0,1,0), gravity=Vector3(0,-9.8f,0);
 real_t spread=15, initial_velocity_min=1, initial_velocity_max=3, damping=0;
 Color color=Color(1,1,1,1), color_ramp_end=Color(1,1,1,0);
protected: static void _bind_methods();
public:
 void set_direction(const Vector3&v){direction=v.normalized();} Vector3 get_direction()const{return direction;}
 void set_gravity(const Vector3&v){gravity=v;} Vector3 get_gravity()const{return gravity;}
 void set_spread(real_t v){spread=Math::clamp(v,(real_t)0,(real_t)180);} real_t get_spread()const{return spread;}
 void set_initial_velocity_min(real_t v){initial_velocity_min=std::max((real_t)0,v);} real_t get_initial_velocity_min()const{return initial_velocity_min;}
 void set_initial_velocity_max(real_t v){initial_velocity_max=std::max(initial_velocity_min,v);} real_t get_initial_velocity_max()const{return initial_velocity_max;}
 void set_damping(real_t v){damping=std::max((real_t)0,v);} real_t get_damping()const{return damping;}
 void set_color(const Color&v){color=v;} Color get_color()const{return color;}
 void set_color_ramp_end(const Color&v){color_ramp_end=v;} Color get_color_ramp_end()const{return color_ramp_end;}
};
