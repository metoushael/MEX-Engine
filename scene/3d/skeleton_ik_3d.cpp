#include "skeleton_ik_3d.h"

#include "scene/3d/node_3d.h"
#include "scene/3d/skeleton_3d.h"

#include <algorithm>
#include <cmath>

void SkeletonIK3D::_resolve() {
	skeleton = Object::cast_to<Skeleton3D>(get_node_or_null(skeleton_path));
	target = Object::cast_to<Node3D>(get_node_or_null(target_path));
}

void SkeletonIK3D::_notification(int p_what) {
	if (p_what == NOTIFICATION_ENTER_TREE) {
		_resolve();
		set_process(active);
	} else if (p_what == NOTIFICATION_EXIT_TREE) {
		skeleton = nullptr;
		target = nullptr;
	} else if (p_what == NOTIFICATION_PROCESS && active) {
		solve();
	}
}

void SkeletonIK3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_skeleton_path", "path"), &SkeletonIK3D::set_skeleton_path);
	ClassDB::bind_method(D_METHOD("get_skeleton_path"), &SkeletonIK3D::get_skeleton_path);
	ClassDB::bind_method(D_METHOD("set_target_path", "path"), &SkeletonIK3D::set_target_path);
	ClassDB::bind_method(D_METHOD("get_target_path"), &SkeletonIK3D::get_target_path);
	ClassDB::bind_method(D_METHOD("set_root_bone", "bone"), &SkeletonIK3D::set_root_bone);
	ClassDB::bind_method(D_METHOD("get_root_bone"), &SkeletonIK3D::get_root_bone);
	ClassDB::bind_method(D_METHOD("set_tip_bone", "bone"), &SkeletonIK3D::set_tip_bone);
	ClassDB::bind_method(D_METHOD("get_tip_bone"), &SkeletonIK3D::get_tip_bone);
	ClassDB::bind_method(D_METHOD("set_iterations", "iterations"), &SkeletonIK3D::set_iterations);
	ClassDB::bind_method(D_METHOD("get_iterations"), &SkeletonIK3D::get_iterations);
	ClassDB::bind_method(D_METHOD("set_tolerance", "tolerance"), &SkeletonIK3D::set_tolerance);
	ClassDB::bind_method(D_METHOD("get_tolerance"), &SkeletonIK3D::get_tolerance);
	ClassDB::bind_method(D_METHOD("set_active", "active"), &SkeletonIK3D::set_active);
	ClassDB::bind_method(D_METHOD("is_active"), &SkeletonIK3D::is_active);
	ClassDB::bind_method(D_METHOD("set_solver", "solver"), &SkeletonIK3D::set_solver);
	ClassDB::bind_method(D_METHOD("get_solver"), &SkeletonIK3D::get_solver);
	ClassDB::bind_method(D_METHOD("set_pole_path", "path"), &SkeletonIK3D::set_pole_path);
	ClassDB::bind_method(D_METHOD("get_pole_path"), &SkeletonIK3D::get_pole_path);
	ADD_PROPERTY(PropertyInfo(Variant::INT, "solver", PROPERTY_HINT_RANGE, "0,2,1"), "set_solver", "get_solver");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "pole_path"), "set_pole_path", "get_pole_path");
	ClassDB::bind_method(D_METHOD("solve"), &SkeletonIK3D::solve);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "skeleton_path"), "set_skeleton_path", "get_skeleton_path");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "target_path"), "set_target_path", "get_target_path");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "root_bone", PROPERTY_HINT_RANGE, "0,1024,1"), "set_root_bone", "get_root_bone");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "tip_bone", PROPERTY_HINT_RANGE, "0,1024,1"), "set_tip_bone", "get_tip_bone");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "iterations", PROPERTY_HINT_RANGE, "1,128,1"), "set_iterations", "get_iterations");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "tolerance", PROPERTY_HINT_RANGE, "0.0001,1,0.0001"), "set_tolerance", "get_tolerance");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "active"), "set_active", "is_active");
}

void SkeletonIK3D::set_skeleton_path(const String &p_path) { skeleton_path = p_path; if (is_inside_tree()) _resolve(); }
void SkeletonIK3D::set_target_path(const String &p_path) { target_path = p_path; if (is_inside_tree()) _resolve(); }
void SkeletonIK3D::set_tolerance(real_t p_tolerance) { if (std::isfinite(p_tolerance) && p_tolerance > 0) tolerance = p_tolerance; }
void SkeletonIK3D::set_active(bool p_active) { active = p_active; set_process(active); }

bool SkeletonIK3D::_rotate_toward(int bone, const Vector3 &from, const Vector3 &to, real_t max_angle) {
	if (from.length_squared()<1e-12f || to.length_squared()<1e-12f) return false;
	Vector3 a=from.normalized(), b=to.normalized(), axis=a.cross(b);
	real_t sine=axis.length(), cosine=std::clamp(a.dot(b),(real_t)-1,(real_t)1);
	if (sine<1e-7f) {
		if (cosine>=0) return false;
		axis=a.cross(std::abs(a.x)<.8f?Vector3(1,0,0):Vector3(0,1,0)).normalized();
	} else axis=axis/sine;
	Quaternion delta(axis,std::min(max_angle,std::atan2(sine,cosine))), parent;
	int p=skeleton->get_bone_parent(bone);
	if (p>=0) parent=Quaternion(skeleton->get_bone_global_poses()[p].basis.orthonormalized());
	skeleton->set_bone_pose_quaternion(bone,(parent.inverse()*delta*parent*skeleton->get_bone_pose_quaternion(bone)).normalized());
	return true;
}
bool SkeletonIK3D::_solve_two_bone() {
	int mid=skeleton->get_bone_parent(tip_bone);
	if (mid<0 || skeleton->get_bone_parent(mid)!=root_bone) return false;
	Vector3 root=skeleton->get_bone_global_position(root_bone), joint=skeleton->get_bone_global_position(mid);
	Vector3 tip=skeleton->get_bone_global_position(tip_bone), goal=skeleton->to_local(target->get_global_position());
	real_t a=(joint-root).length(), b=(tip-joint).length();
	if (a<1e-6f || b<1e-6f) return false;
	Vector3 dir=goal-root;
	if (dir.length_squared()<1e-12f) dir=joint-root;
	dir=dir.normalized();
	real_t distance=std::clamp((goal-root).length(),std::abs(a-b)+1e-6f,a+b);
	Vector3 bend=joint-root;
	if (!pole_path.empty()) if (auto *pole=Object::cast_to<Node3D>(get_node_or_null(pole_path)))
		bend=skeleton->to_local(pole->get_global_position())-root;
	bend-=dir*bend.dot(dir);
	if (bend.length_squared()<1e-10f) bend=dir.cross(std::abs(dir.x)<.8f?Vector3(1,0,0):Vector3(0,1,0));
	bend=bend.normalized();
	real_t along=std::clamp((a*a+distance*distance-b*b)/(2*distance),-a,a);
	Vector3 desired=dir*along+bend*std::sqrt(std::max((real_t)0,a*a-along*along));
	_rotate_toward(root_bone,joint-root,desired,3.14159265f);
	joint=skeleton->get_bone_global_position(mid);
	_rotate_toward(mid,skeleton->get_bone_global_position(tip_bone)-joint,goal-joint,3.14159265f);
	return (skeleton->get_bone_global_position(tip_bone)-goal).length()<=tolerance;
}
bool SkeletonIK3D::_solve_fabrik() {
	std::vector<int> chain;
	for (int i=tip_bone;i>=0;i=skeleton->get_bone_parent(i)) { chain.push_back(i); if(i==root_bone) break; }
	if (chain.size()<2 || chain.back()!=root_bone) return false;
	std::reverse(chain.begin(),chain.end());
	std::vector<Vector3> points; std::vector<real_t> lengths;
	for (int i:chain) points.push_back(skeleton->get_bone_global_position(i));
	real_t reach=0;
	for (size_t i=1;i<points.size();++i) {
		real_t l=(points[i]-points[i-1]).length(); if(l<1e-6f) return false;
		lengths.push_back(l); reach+=l;
	}
	Vector3 origin=points.front(),goal=skeleton->to_local(target->get_global_position());
	if ((goal-origin).length()>=reach) {
		Vector3 dir=(goal-origin).normalized();
		for(size_t i=1;i<points.size();++i) points[i]=points[i-1]+dir*lengths[i-1];
	} else for(int it=0;it<iterations;++it) {
		points.back()=goal;
		for(size_t i=points.size()-1;i>0;--i) {
			Vector3 d=(points[i-1]-points[i]).normalized();
			if(d.length_squared()<1e-12f) d=Vector3(1,0,0);
			points[i-1]=points[i]+d*lengths[i-1];
		}
		points.front()=origin;
		for(size_t i=1;i<points.size();++i) {
			Vector3 d=(points[i]-points[i-1]).normalized();
			if(d.length_squared()<1e-12f) d=Vector3(1,0,0);
			points[i]=points[i-1]+d*lengths[i-1];
		}
		if((points.back()-goal).length()<=tolerance) break;
	}
	for(size_t i=0;i+1<chain.size();++i) {
		Vector3 pivot=skeleton->get_bone_global_position(chain[i]);
		_rotate_toward(chain[i],skeleton->get_bone_global_position(chain[i+1])-pivot,points[i+1]-points[i],3.14159265f);
	}
	return (skeleton->get_bone_global_position(tip_bone)-goal).length()<=tolerance;
}
bool SkeletonIK3D::solve() {
	_resolve();
	if(!skeleton || !target || root_bone<0 || tip_bone<0 || root_bone==tip_bone ||
		root_bone>=skeleton->get_bone_count() || tip_bone>=skeleton->get_bone_count()) return false;
	if(solver==1) return _solve_fabrik();
	if(solver==2) return _solve_two_bone();
	std::vector<int> chain;
	for(int i=skeleton->get_bone_parent(tip_bone);i>=0;i=skeleton->get_bone_parent(i)) {
		chain.push_back(i); if(i==root_bone) break;
	}
	if(chain.empty() || chain.back()!=root_bone) return false;
	Vector3 goal=skeleton->to_local(target->get_global_position());
	for(int it=0;it<iterations;++it) for(int bone:chain) {
		Vector3 end=skeleton->get_bone_global_position(tip_bone);
		if((goal-end).length()<=tolerance) return true;
		Vector3 pivot=skeleton->get_bone_global_position(bone);
		_rotate_toward(bone,end-pivot,goal-pivot,.5f);
	}
	return (goal-skeleton->get_bone_global_position(tip_bone)).length()<=tolerance;
}
