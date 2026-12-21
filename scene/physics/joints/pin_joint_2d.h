// Joint pivot 2D maintenant deux ancres locales au même point.
#pragma once

#include "scene/main/node.h"
#include "servers/physics_server_2d.h"

class PinJoint2D : public Node {
	GDCLASS(PinJoint2D, Node)
	String body_a_path = "../RigidBody2D";
	String body_b_path = "../RigidBody2D2";
	Vector2 anchor_a, anchor_b;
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
	void set_anchor_a(const Vector2 &p_anchor);
	Vector2 get_anchor_a() const { return anchor_a; }
	void set_anchor_b(const Vector2 &p_anchor);
	Vector2 get_anchor_b() const { return anchor_b; }
	bool is_joint_valid() const { return joint.is_valid(); }
};
