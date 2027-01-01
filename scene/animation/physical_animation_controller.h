#pragma once
#include "scene/main/node.h"
// Associe des corps rigides aux os d'un squelette. Les repères des corps
// doivent coïncider avec ceux des os à la pose de référence.
class PhysicalAnimationController : public Node {
    GDCLASS(PhysicalAnimationController, Node)
    String skeleton_path="../Skeleton3D";
    Dictionary bodies;
    real_t physical_weight=0, stiffness=80, damping=12, max_force=1000;
    bool drive=true, enabled=true;
protected:
    void _notification(int what);
    static void _bind_methods();
public:
    void set_skeleton_path(const String &v) { skeleton_path=v; }
    String get_skeleton_path() const { return skeleton_path; }
    void set_bodies(const Dictionary &v) { bodies=v; }
    Dictionary get_bodies() const { return bodies; }
    void set_physical_weight(real_t v);
    real_t get_physical_weight() const { return physical_weight; }
    void set_stiffness(real_t v);
    real_t get_stiffness() const { return stiffness; }
    void set_damping(real_t v);
    real_t get_damping() const { return damping; }
    void set_max_force(real_t v);
    real_t get_max_force() const { return max_force; }
    void set_drive(bool v) { drive=v; }
    bool is_drive() const { return drive; }
    void set_enabled(bool v) { enabled=v; }
    bool is_enabled() const { return enabled; }
    void update_physics(real_t dt);
};
