// Joint pivot 3D maintenant deux ancres locales au même point.
#pragma once

#include "scene/main/node.h"
#include "servers/physics_server_3d.h"

class PinJoint3D : public Node {
	GDCLASS(PinJoint3D, Node)
	String body_a_path = "../RigidBody3D";
	String body_b_path = "../RigidBody3D2";
	Vector3 anchor_a, anchor_b;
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
	bool is_joint_valid() const { return joint.is_valid(); }
};
