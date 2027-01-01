#pragma once
#include "scene/3d/node_3d.h"
#include "scene/3d/particle_process_material.h"
#include "core/memory/memory_manager.h"

// Simulation de particules 3D avec stockage suivi par MemoryManager. Le renderer existant
// ne proposant pas encore de compute shader, l'intégration GPU est assurée par les meshes.
class GPUParticles3D : public Node3D {
 GDCLASS(GPUParticles3D, Node3D)
 struct Particle { Vector3 position,velocity; real_t age=0,life=1; };
 std::vector<Particle,mex::memory::MemoryAllocator<Particle>> particles;
 Ref<ParticleProcessMaterial> process_material;
 int amount=256; real_t lifetime=2, emission_rate=80, accumulator=0, particle_size=0.08f;
 RID particle_mesh, particle_material; std::vector<RID,mex::memory::MemoryAllocator<RID>> particle_instances;
 void _create_render_resources(); void _sync_render(); void _release_render_resources();
 bool emitting=true;
 void _emit(); void _step(real_t dt);
protected: void _notification(int what); static void _bind_methods();
public:
 GPUParticles3D(); ~GPUParticles3D();
 void set_amount(int v); int get_amount()const{return amount;}
 void set_lifetime(real_t v); real_t get_lifetime()const{return lifetime;}
 void set_emitting(bool v){emitting=v;} bool is_emitting()const{return emitting;}
 void set_process_material(const Ref<ParticleProcessMaterial>&v){process_material=v;} Ref<ParticleProcessMaterial> get_process_material()const{return process_material;}
 void set_particle_size(real_t v){particle_size=std::max((real_t)0.001,v);} real_t get_particle_size()const{return particle_size;}
 int get_active_particle_count()const{return (int)particles.size();} void restart();
};
