#include "spring_joint_2d.h"

#include "scene/2d/physics_body_2d.h"

void SpringJoint2D::_notification(int p_what) {
	if (p_what == NOTIFICATION_ENTER_TREE) set_process_internal(true);
	if (p_what == NOTIFICATION_READY || (p_what == NOTIFICATION_INTERNAL_PROCESS && !joint.is_valid())) {
		rebuild_joint();
		if (joint.is_valid()) set_process_internal(false);
	}
	if (p_what == NOTIFICATION_EXIT_TREE && joint.is_valid()) {
		if (PhysicsServer2D::get_singleton()) PhysicsServer2D::get_singleton()->free_rid(joint);
		joint = RID();
	}
	if (p_what == NOTIFICATION_EXIT_TREE) set_process_internal(false);
}

void SpringJoint2D::rebuild_joint() {
	if (is_inside_tree()) set_process_internal(true);
	if (joint.is_valid() && PhysicsServer2D::get_singleton()) PhysicsServer2D::get_singleton()->free_rid(joint);
	joint = RID();
	if (!PhysicsServer2D::get_singleton()) return;
	Node *parent = get_parent();
	if (!parent) return;
	CollisionObject2D *a = Object::cast_to<CollisionObject2D>(parent->get_node_or_null(body_a_path));
	CollisionObject2D *b = Object::cast_to<CollisionObject2D>(parent->get_node_or_null(body_b_path));
	if (!a || !b) return;
	joint = PhysicsServer2D::get_singleton()->spring_joint_create(a->get_rid(), b->get_rid(), anchor_a, anchor_b,
			rest_length, stiffness, damping);
	if (joint.is_valid()) set_process_internal(false);
}

void SpringJoint2D::set_body_a_path(const String &p_path) { body_a_path = p_path; if (is_inside_tree()) rebuild_joint(); }
void SpringJoint2D::set_body_b_path(const String &p_path) { body_b_path = p_path; if (is_inside_tree()) rebuild_joint(); }
void SpringJoint2D::set_anchor_a(const Vector2 &p_anchor) { anchor_a = p_anchor; if (is_inside_tree()) rebuild_joint(); }
void SpringJoint2D::set_anchor_b(const Vector2 &p_anchor) { anchor_b = p_anchor; if (is_inside_tree()) rebuild_joint(); }
void SpringJoint2D::set_rest_length(real_t p_length) { if (std::isfinite(p_length) && p_length >= 0) { rest_length = p_length; if (is_inside_tree()) rebuild_joint(); } }
void SpringJoint2D::set_stiffness(real_t p_stiffness) { if (std::isfinite(p_stiffness) && p_stiffness >= 0) { stiffness = p_stiffness; if (is_inside_tree()) rebuild_joint(); } }
void SpringJoint2D::set_damping(real_t p_damping) { if (std::isfinite(p_damping) && p_damping >= 0) { damping = p_damping; if (is_inside_tree()) rebuild_joint(); } }

void SpringJoint2D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("is_joint_valid"), &SpringJoint2D::is_joint_valid);
	ClassDB::bind_method(D_METHOD("set_body_a_path", "path"), &SpringJoint2D::set_body_a_path);
	ClassDB::bind_method(D_METHOD("get_body_a_path"), &SpringJoint2D::get_body_a_path);
	ClassDB::bind_method(D_METHOD("set_body_b_path", "path"), &SpringJoint2D::set_body_b_path);
	ClassDB::bind_method(D_METHOD("get_body_b_path"), &SpringJoint2D::get_body_b_path);
	ClassDB::bind_method(D_METHOD("set_anchor_a", "anchor"), &SpringJoint2D::set_anchor_a);
	ClassDB::bind_method(D_METHOD("get_anchor_a"), &SpringJoint2D::get_anchor_a);
	ClassDB::bind_method(D_METHOD("set_anchor_b", "anchor"), &SpringJoint2D::set_anchor_b);
	ClassDB::bind_method(D_METHOD("get_anchor_b"), &SpringJoint2D::get_anchor_b);
	ClassDB::bind_method(D_METHOD("set_rest_length", "length"), &SpringJoint2D::set_rest_length);
	ClassDB::bind_method(D_METHOD("get_rest_length"), &SpringJoint2D::get_rest_length);
	ClassDB::bind_method(D_METHOD("set_stiffness", "stiffness"), &SpringJoint2D::set_stiffness);
	ClassDB::bind_method(D_METHOD("get_stiffness"), &SpringJoint2D::get_stiffness);
	ClassDB::bind_method(D_METHOD("set_damping", "damping"), &SpringJoint2D::set_damping);
	ClassDB::bind_method(D_METHOD("get_damping"), &SpringJoint2D::get_damping);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "body_a_path"), "set_body_a_path", "get_body_a_path");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "body_b_path"), "set_body_b_path", "get_body_b_path");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "anchor_a"), "set_anchor_a", "get_anchor_a");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "anchor_b"), "set_anchor_b", "get_anchor_b");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "rest_length", PROPERTY_HINT_RANGE, "0,10000,0.1"), "set_rest_length", "get_rest_length");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "stiffness", PROPERTY_HINT_RANGE, "0,10000,0.1"), "set_stiffness", "get_stiffness");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "damping", PROPERTY_HINT_RANGE, "0,1000,0.1"), "set_damping", "get_damping");
}
