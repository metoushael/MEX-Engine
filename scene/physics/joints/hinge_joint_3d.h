#pragma once

#include "scene/main/node.h"
#include "servers/physics_server_3d.h"

class HingeJoint3D : public Node {
	GDCLASS(HingeJoint3D, Node)
	String body_a_path = "../RigidBody3D";
	String body_b_path = "../RigidBody3D2";
	Vector3 anchor_a, anchor_b;
	Vector3 axis_a = Vector3(0, 1, 0), axis_b = Vector3(0, 1, 0);
	RID joint;
	bool limit_enabled=false, motor_enabled=false;
	real_t lower=-3.14159265f, upper=3.14159265f, motor_speed=0, max_torque=0;
	void update_parameters();
	void rebuild_joint();

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	void set_body_a_path(const String &p_path);
	String get_body_a_path() const { return body_a_path; }
	void set_body_b_path(const String &p_path);
	String get_body_b_path() const { return body_b_path; }
	void set_anchor_a(const Vector3 &p_anchor);
	Vector3 get_anchor_a() const { return anchor_a; }
	void set_anchor_b(const Vector3 &p_anchor);
	Vector3 get_anchor_b() const { return anchor_b; }
	void set_axis_a(const Vector3 &p_axis);
	Vector3 get_axis_a() const { return axis_a; }
	void set_axis_b(const Vector3 &p_axis);
	Vector3 get_axis_b() const { return axis_b; }
	bool is_joint_valid() const { return joint.is_valid(); }
	void set_limit_enabled(bool v) { limit_enabled=v;update_parameters(); }
	bool is_limit_enabled() const { return limit_enabled; }
	void set_lower_limit(real_t v);
	real_t get_lower_limit() const { return lower; }
	void set_upper_limit(real_t v);
	real_t get_upper_limit() const { return upper; }
	void set_motor_enabled(bool v) { motor_enabled=v;update_parameters(); }
	bool is_motor_enabled() const { return motor_enabled; }
	void set_motor_speed(real_t v);
	real_t get_motor_speed() const { return motor_speed; }
	void set_max_torque(real_t v);
	real_t get_max_torque() const { return max_torque; }
};
