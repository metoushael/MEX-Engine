#include "pin_joint_3d.h"

#include "scene/3d/physics_body_3d.h"

void PinJoint3D::_notification(int p_what) {
	if (p_what == NOTIFICATION_ENTER_TREE) set_process_internal(true);
	if (p_what == NOTIFICATION_READY || (p_what == NOTIFICATION_INTERNAL_PROCESS && !joint.is_valid())) {
		rebuild_joint();
		if (joint.is_valid()) set_process_internal(false);
	}
	if (p_what == NOTIFICATION_EXIT_TREE) {
		if (joint.is_valid() && PhysicsServer3D::get_singleton()) PhysicsServer3D::get_singleton()->free_rid(joint);
		joint = RID();
		set_process_internal(false);
	}
}

void PinJoint3D::rebuild_joint() {
	if (is_inside_tree()) set_process_internal(true);
	if (joint.is_valid() && PhysicsServer3D::get_singleton()) PhysicsServer3D::get_singleton()->free_rid(joint);
	joint = RID();
	PhysicsServer3D *server = PhysicsServer3D::get_singleton();
	Node *parent = get_parent();
	if (!server || !parent) return;
	CollisionObject3D *a = Object::cast_to<CollisionObject3D>(parent->get_node_or_null(body_a_path));
	CollisionObject3D *b = Object::cast_to<CollisionObject3D>(parent->get_node_or_null(body_b_path));
	if (!a || !b) return;
	joint = server->pin_joint_create(a->get_rid(), b->get_rid(), anchor_a, anchor_b);
	if (joint.is_valid()) set_process_internal(false);
}

void PinJoint3D::set_body_a_path(const String &p_path) { body_a_path = p_path; if (is_inside_tree()) rebuild_joint(); }
void PinJoint3D::set_body_b_path(const String &p_path) { body_b_path = p_path; if (is_inside_tree()) rebuild_joint(); }
void PinJoint3D::set_anchor_a(const Vector3 &p_anchor) { anchor_a = p_anchor; if (is_inside_tree()) rebuild_joint(); }
void PinJoint3D::set_anchor_b(const Vector3 &p_anchor) { anchor_b = p_anchor; if (is_inside_tree()) rebuild_joint(); }

void PinJoint3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("is_joint_valid"), &PinJoint3D::is_joint_valid);
	ClassDB::bind_method(D_METHOD("set_body_a_path", "path"), &PinJoint3D::set_body_a_path);
	ClassDB::bind_method(D_METHOD("get_body_a_path"), &PinJoint3D::get_body_a_path);
	ClassDB::bind_method(D_METHOD("set_body_b_path", "path"), &PinJoint3D::set_body_b_path);
	ClassDB::bind_method(D_METHOD("get_body_b_path"), &PinJoint3D::get_body_b_path);
	ClassDB::bind_method(D_METHOD("set_anchor_a", "anchor"), &PinJoint3D::set_anchor_a);
	ClassDB::bind_method(D_METHOD("get_anchor_a"), &PinJoint3D::get_anchor_a);
	ClassDB::bind_method(D_METHOD("set_anchor_b", "anchor"), &PinJoint3D::set_anchor_b);
	ClassDB::bind_method(D_METHOD("get_anchor_b"), &PinJoint3D::get_anchor_b);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "body_a_path"), "set_body_a_path", "get_body_a_path");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "body_b_path"), "set_body_b_path", "get_body_b_path");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "anchor_a"), "set_anchor_a", "get_anchor_a");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "anchor_b"), "set_anchor_b", "get_anchor_b");
}
