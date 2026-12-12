#include "spring_joint_3d.h"

#include "scene/3d/physics_body_3d.h"

#include <cmath>

void SpringJoint3D::_notification(int p_what) {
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

void SpringJoint3D::rebuild_joint() {
	if (is_inside_tree()) set_process_internal(true);
	if (joint.is_valid() && PhysicsServer3D::get_singleton()) PhysicsServer3D::get_singleton()->free_rid(joint);
	joint = RID();
	PhysicsServer3D *server = PhysicsServer3D::get_singleton();
	Node *parent = get_parent();
	if (!server || !parent) return;
	CollisionObject3D *a = Object::cast_to<CollisionObject3D>(parent->get_node_or_null(body_a_path));
	CollisionObject3D *b = Object::cast_to<CollisionObject3D>(parent->get_node_or_null(body_b_path));
	if (!a || !b) return;
	joint = server->spring_joint_create(a->get_rid(), b->get_rid(), anchor_a, anchor_b, rest_length, stiffness, damping);
	if (joint.is_valid()) set_process_internal(false);
}

void SpringJoint3D::set_body_a_path(const String &p_path) { body_a_path = p_path; if (is_inside_tree()) rebuild_joint(); }
void SpringJoint3D::set_body_b_path(const String &p_path) { body_b_path = p_path; if (is_inside_tree()) rebuild_joint(); }
void SpringJoint3D::set_anchor_a(const Vector3 &p_anchor) { anchor_a = p_anchor; if (is_inside_tree()) rebuild_joint(); }
void SpringJoint3D::set_anchor_b(const Vector3 &p_anchor) { anchor_b = p_anchor; if (is_inside_tree()) rebuild_joint(); }
void SpringJoint3D::set_rest_length(real_t p_value) { if (std::isfinite(p_value) && p_value >= 0) { rest_length = p_value; if (is_inside_tree()) rebuild_joint(); } }
void SpringJoint3D::set_stiffness(real_t p_value) { if (std::isfinite(p_value) && p_value >= 0) { stiffness = p_value; if (is_inside_tree()) rebuild_joint(); } }
void SpringJoint3D::set_damping(real_t p_value) { if (std::isfinite(p_value) && p_value >= 0) { damping = p_value; if (is_inside_tree()) rebuild_joint(); } }

void SpringJoint3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("is_joint_valid"), &SpringJoint3D::is_joint_valid);
	ClassDB::bind_method(D_METHOD("set_body_a_path", "path"), &SpringJoint3D::set_body_a_path);
	ClassDB::bind_method(D_METHOD("get_body_a_path"), &SpringJoint3D::get_body_a_path);
	ClassDB::bind_method(D_METHOD("set_body_b_path", "path"), &SpringJoint3D::set_body_b_path);
	ClassDB::bind_method(D_METHOD("get_body_b_path"), &SpringJoint3D::get_body_b_path);
	ClassDB::bind_method(D_METHOD("set_anchor_a", "anchor"), &SpringJoint3D::set_anchor_a);
	ClassDB::bind_method(D_METHOD("get_anchor_a"), &SpringJoint3D::get_anchor_a);
	ClassDB::bind_method(D_METHOD("set_anchor_b", "anchor"), &SpringJoint3D::set_anchor_b);
	ClassDB::bind_method(D_METHOD("get_anchor_b"), &SpringJoint3D::get_anchor_b);
	ClassDB::bind_method(D_METHOD("set_rest_length", "length"), &SpringJoint3D::set_rest_length);
	ClassDB::bind_method(D_METHOD("get_rest_length"), &SpringJoint3D::get_rest_length);
	ClassDB::bind_method(D_METHOD("set_stiffness", "stiffness"), &SpringJoint3D::set_stiffness);
	ClassDB::bind_method(D_METHOD("get_stiffness"), &SpringJoint3D::get_stiffness);
	ClassDB::bind_method(D_METHOD("set_damping", "damping"), &SpringJoint3D::set_damping);
	ClassDB::bind_method(D_METHOD("get_damping"), &SpringJoint3D::get_damping);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "body_a_path"), "set_body_a_path", "get_body_a_path");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "body_b_path"), "set_body_b_path", "get_body_b_path");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "anchor_a"), "set_anchor_a", "get_anchor_a");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "anchor_b"), "set_anchor_b", "get_anchor_b");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "rest_length", PROPERTY_HINT_RANGE, "0,10000,0.1"), "set_rest_length", "get_rest_length");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "stiffness", PROPERTY_HINT_RANGE, "0,10000,0.1"), "set_stiffness", "get_stiffness");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "damping", PROPERTY_HINT_RANGE, "0,1000,0.1"), "set_damping", "get_damping");
}
