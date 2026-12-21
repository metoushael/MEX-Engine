// Ressort 3D reliant deux CollisionObject3D via le PhysicsServer3D.
#pragma once

#include "scene/main/node.h"
#include "servers/physics_server_3d.h"

class SpringJoint3D : public Node {
	GDCLASS(SpringJoint3D, Node)
	String body_a_path = "../RigidBody3D";
	String body_b_path = "../RigidBody3D2";
	Vector3 anchor_a;
	Vector3 anchor_b;
	real_t rest_length = 1.0f;
	real_t stiffness = 20.0f;
	real_t damping = 1.0f;
	RID joint;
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
	void set_rest_length(real_t p_value);
	real_t get_rest_length() const { return rest_length; }
	void set_stiffness(real_t p_value);
	real_t get_stiffness() const { return stiffness; }
	void set_damping(real_t p_value);
	real_t get_damping() const { return damping; }
	bool is_joint_valid() const { return joint.is_valid(); }
};
