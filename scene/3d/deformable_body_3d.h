#pragma once
#include "scene/3d/node_3d.h"
#include "servers/physics/physics_particle_solver_3d.h"

class DeformableBody3D : public Node3D {
    GDCLASS(DeformableBody3D, Node3D)
    mex::PhysicsParticleSolver3D solver;
    std::vector<std::pair<size_t,size_t>> edges;
    int mode=1, width=8, height=8, depth=3;
    real_t spacing=.25f, compliance=0, floor_height=-10;
    bool pin_top=true, enabled=true, floor_enabled=false;
    Vector3 gravity=Vector3(0,-9.8f,0);
    void rebuild();
protected:
    void _notification(int what);
    static void _bind_methods();
public:
    void set_mode(int value);
    int get_mode() const { return mode; }
    void set_width(int value);
    int get_width() const { return width; }
    void set_height(int value);
    int get_height() const { return height; }
    void set_depth(int value);
    int get_depth() const { return depth; }
    void set_spacing(real_t value);
    real_t get_spacing() const { return spacing; }
    void set_compliance(real_t value);
    real_t get_compliance() const { return compliance; }
    void set_pin_top(bool value);
    bool is_pin_top() const { return pin_top; }
    void set_enabled(bool value) { enabled=value; }
    bool is_enabled() const { return enabled; }
    void set_gravity(const Vector3 &value) { gravity=value; }
    Vector3 get_gravity() const { return gravity; }
    void set_floor_enabled(bool value) { floor_enabled=value; }
    bool is_floor_enabled() const { return floor_enabled; }
    void set_floor_height(real_t value);
    real_t get_floor_height() const { return floor_height; }
    void reset_simulation() { rebuild(); }
    Array get_particle_positions() const;
    void _edit_get_gizmo_lines(std::vector<RenderingServer3D::Line> *lines) const override;
};
