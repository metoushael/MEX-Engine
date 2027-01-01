#pragma once
#include "scene/3d/node_3d.h"
#include "servers/audio_effects.h"

// A listener entering a zone receives its wet reverb send.
class AudioZone3D : public Node3D {
    GDCLASS(AudioZone3D, Node3D)
    static std::vector<ObjectID> zones;
    Vector3 half_extents=Vector3(5,3,5);
    float radius=5, fade=1, wet=.3f, room=.8f, damping=.5f;
    int priority=0;
    bool sphere=false, enabled=true;
    String bus_name;
    Ref<AudioEffectReverb> reverb;
    void _notification(int what);
    static void _bind_methods();
public:
    void set_half_extents(const Vector3 &v) { half_extents=v; } Vector3 get_half_extents() const { return half_extents; }
    void set_radius(float v) { radius=v; } float get_radius() const { return radius; }
    void set_fade(float v) { fade=v; } float get_fade() const { return fade; }
    void set_wet(float v) { wet=v; } float get_wet() const { return wet; }
    void set_room(float v); float get_room() const { return room; }
    void set_damping(float v); float get_damping() const { return damping; }
    void set_priority(int v) { priority=v; } int get_priority() const { return priority; }
    void set_sphere(bool v) { sphere=v; } bool is_sphere() const { return sphere; }
    void set_enabled(bool v) { enabled=v; } bool is_enabled() const { return enabled; }
    float influence(const Vector3 &world) const;
    static AudioZone3D *find_at(const Node *context,const Vector3 &point,float &amount);
    int ensure_bus();
};
