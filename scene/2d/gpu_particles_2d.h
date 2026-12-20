#pragma once
#include "scene/2d/node_2d.h"
#include "core/memory/memory_manager.h"

// Émetteur de particules 2D. La simulation est CPU pour le backend actuel ; le canvas
// les soumet ensuite au renderer GPU. L'API est conçue pour accueillir un compute backend.
class GPUParticles2D : public Node2D {
 GDCLASS(GPUParticles2D, Node2D)
 struct Particle { Vector2 position, velocity; real_t age=0, life=1, size=4; Color color; };
 std::vector<Particle, mex::memory::MemoryAllocator<Particle>> particles;
 int amount=256; real_t lifetime=1.5f, emission_rate=120, accumulator=0;
 Vector2 gravity=Vector2(0,98), initial_velocity=Vector2(0,-40);
 Color particle_color=Color(1,1,1,1); real_t particle_size=4; bool emitting=true;
 void _emit(); void _step(real_t delta);
protected:
 void _notification(int what); static void _bind_methods();
 void _draw();
public:
 GPUParticles2D();
 void set_amount(int v); int get_amount() const { return amount; }
 void set_lifetime(real_t v); real_t get_lifetime() const { return lifetime; }
 void set_emitting(bool v); bool is_emitting() const { return emitting; }
 void set_gravity(const Vector2 &v) { gravity=v; } Vector2 get_gravity() const { return gravity; }
 void set_initial_velocity(const Vector2 &v) { initial_velocity=v; } Vector2 get_initial_velocity() const { return initial_velocity; }
 void set_particle_color(const Color &v) { particle_color=v; } Color get_particle_color() const { return particle_color; }
 void set_particle_size(real_t v) { particle_size=std::max((real_t)0.1,v); } real_t get_particle_size() const { return particle_size; }
 int get_active_particle_count() const;
 void restart();
};
