#include "hinge_joint_3d.h"

#include "scene/3d/physics_body_3d.h"

#include <cmath>

void HingeJoint3D::_notification(int p_what) {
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

void HingeJoint3D::rebuild_joint() {
	if (is_inside_tree()) set_process_internal(true);
	if (joint.is_valid() && PhysicsServer3D::get_singleton()) PhysicsServer3D::get_singleton()->free_rid(joint);
	joint = RID();
	PhysicsServer3D *server = PhysicsServer3D::get_singleton();
	Node *parent = get_parent();
	if (!server || !parent) return;
	CollisionObject3D *a = Object::cast_to<CollisionObject3D>(parent->get_node_or_null(body_a_path));
	CollisionObject3D *b = Object::cast_to<CollisionObject3D>(parent->get_node_or_null(body_b_path));
	if (!a || !b) return;
	joint = server->hinge_joint_create(a->get_rid(), b->get_rid(), anchor_a, anchor_b, axis_a, axis_b);
	if (joint.is_valid()) set_process_internal(false);
}

void HingeJoint3D::set_body_a_path(const String &p_path) { body_a_path = p_path; if (is_inside_tree()) rebuild_joint(); }
void HingeJoint3D::set_body_b_path(const String &p_path) { body_b_path = p_path; if (is_inside_tree()) rebuild_joint(); }
void HingeJoint3D::set_anchor_a(const Vector3 &p_anchor) { anchor_a = p_anchor; if (is_inside_tree()) rebuild_joint(); }
void HingeJoint3D::set_anchor_b(const Vector3 &p_anchor) { anchor_b = p_anchor; if (is_inside_tree()) rebuild_joint(); }
void HingeJoint3D::set_axis_a(const Vector3 &p_axis) { if (std::isfinite(p_axis.x) && std::isfinite(p_axis.y) && std::isfinite(p_axis.z) && p_axis.length_squared() > 1e-8f) { axis_a = p_axis.normalized(); if (is_inside_tree()) rebuild_joint(); } }
void HingeJoint3D::set_axis_b(const Vector3 &p_axis) { if (std::isfinite(p_axis.x) && std::isfinite(p_axis.y) && std::isfinite(p_axis.z) && p_axis.length_squared() > 1e-8f) { axis_b = p_axis.normalized(); if (is_inside_tree()) rebuild_joint(); } }

void HingeJoint3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("is_joint_valid"), &HingeJoint3D::is_joint_valid);
	ClassDB::bind_method(D_METHOD("set_body_a_path", "path"), &HingeJoint3D::set_body_a_path);
	ClassDB::bind_method(D_METHOD("get_body_a_path"), &HingeJoint3D::get_body_a_path);
	ClassDB::bind_method(D_METHOD("set_body_b_path", "path"), &HingeJoint3D::set_body_b_path);
	ClassDB::bind_method(D_METHOD("get_body_b_path"), &HingeJoint3D::get_body_b_path);
	ClassDB::bind_method(D_METHOD("set_anchor_a", "anchor"), &HingeJoint3D::set_anchor_a);
	ClassDB::bind_method(D_METHOD("get_anchor_a"), &HingeJoint3D::get_anchor_a);
	ClassDB::bind_method(D_METHOD("set_anchor_b", "anchor"), &HingeJoint3D::set_anchor_b);
	ClassDB::bind_method(D_METHOD("get_anchor_b"), &HingeJoint3D::get_anchor_b);
	ClassDB::bind_method(D_METHOD("set_axis_a", "axis"), &HingeJoint3D::set_axis_a);
	ClassDB::bind_method(D_METHOD("get_axis_a"), &HingeJoint3D::get_axis_a);
	ClassDB::bind_method(D_METHOD("set_axis_b", "axis"), &HingeJoint3D::set_axis_b);
	ClassDB::bind_method(D_METHOD("get_axis_b"), &HingeJoint3D::get_axis_b);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "body_a_path"), "set_body_a_path", "get_body_a_path");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "body_b_path"), "set_body_b_path", "get_body_b_path");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "anchor_a"), "set_anchor_a", "get_anchor_a");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "anchor_b"), "set_anchor_b", "get_anchor_b");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "axis_a"), "set_axis_a", "get_axis_a");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "axis_b"), "set_axis_b", "get_axis_b");
}
