// Solveur CCD IK pour une chaîne Skeleton3D, piloté par un Node3D cible.
#pragma once

#include "scene/main/node.h"

class Skeleton3D;
class Node3D;

class SkeletonIK3D : public Node {
	GDCLASS(SkeletonIK3D, Node)
	String skeleton_path = "../Skeleton3D";
	String target_path = "../Target";
	Skeleton3D *skeleton = nullptr;
	Node3D *target = nullptr;
	int root_bone = 0;
	int tip_bone = 1;
	int iterations = 12;
	real_t tolerance = 0.01f;
	bool active = true;
	int solver = 0; // 0 CCD, 1 FABRIK, 2 deux os
	String pole_path;
	bool _rotate_toward(int bone, const Vector3 &from, const Vector3 &to, real_t max_angle);
	bool _solve_fabrik();
	bool _solve_two_bone();
	void _resolve();
protected:
	void _notification(int p_what);
	static void _bind_methods();
public:
	void set_skeleton_path(const String &p_path);
	String get_skeleton_path() const { return skeleton_path; }
	void set_target_path(const String &p_path);
	String get_target_path() const { return target_path; }
	void set_root_bone(int p_bone) { root_bone = p_bone; }
	int get_root_bone() const { return root_bone; }
	void set_tip_bone(int p_bone) { tip_bone = p_bone; }
	int get_tip_bone() const { return tip_bone; }
	void set_iterations(int p_iterations) { iterations = p_iterations < 1 ? 1 : p_iterations > 128 ? 128 : p_iterations; }
	int get_iterations() const { return iterations; }
	void set_tolerance(real_t p_tolerance);
	real_t get_tolerance() const { return tolerance; }
	void set_active(bool p_active);
	bool is_active() const { return active; }
	void set_solver(int value) { if (value >= 0 && value <= 2) solver = value; }
	int get_solver() const { return solver; }
	void set_pole_path(const String &path) { pole_path = path; }
	String get_pole_path() const { return pole_path; }
	bool solve();
};
