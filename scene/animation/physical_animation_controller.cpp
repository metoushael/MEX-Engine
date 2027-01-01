#include "scene/animation/physical_animation_controller.h"
#include "scene/3d/skeleton_3d.h"
#include "scene/3d/physics_body_3d.h"
#include "scene/main/scene_tree.h"
#include <algorithm>
#include <cmath>
void PhysicalAnimationController::set_physical_weight(real_t v) {
    if(std::isfinite(v)) physical_weight=std::clamp(v,0.0f,1.0f);
}
void PhysicalAnimationController::set_stiffness(real_t v) { if(std::isfinite(v)&&v>=0) stiffness=v; }
void PhysicalAnimationController::set_damping(real_t v) { if(std::isfinite(v)&&v>=0) damping=v; }
void PhysicalAnimationController::set_max_force(real_t v) { if(std::isfinite(v)&&v>=0) max_force=v; }
void PhysicalAnimationController::_notification(int what) {
    if(what==NOTIFICATION_ENTER_TREE) set_physics_process_internal(!get_tree()->is_edit_mode());
    else if(what==NOTIFICATION_EXIT_TREE) set_physics_process_internal(false);
    else if(what==NOTIFICATION_INTERNAL_PHYSICS_PROCESS && enabled) update_physics((real_t)get_physics_process_delta_time());
}
void PhysicalAnimationController::update_physics(real_t dt) {
    if(!enabled||!std::isfinite(dt)||dt<=0) return;
    auto *s=Object::cast_to<Skeleton3D>(get_node_or_null(skeleton_path));
    if(!s) return;
    const auto target_poses=s->get_bone_global_poses();
    const Transform3D world=s->get_global_transform(), inv=world.affine_inverse();
    // Les cibles sont capturées avant toute modification de pose.
    for(int bone=0;bone<s->get_bone_count();++bone) {
        Variant path=bodies.get(Variant(s->get_bone_name(bone)),Variant(String()));
        if(path.get_type()!=Variant::STRING || path.as_string().empty()) continue;
        auto *body=Object::cast_to<RigidBody3D>(get_node_or_null(path.as_string()));
        if(!body) continue;
        Transform3D desired=world*target_poses[bone], actual=body->get_global_transform();
        if(drive && physical_weight<1) {
            Vector3 force=(desired.origin-actual.origin)*stiffness-body->get_linear_velocity()*damping;
            body->apply_central_force(force.limit_length(max_force)*(1-physical_weight));
            Quaternion target_q(desired.basis.orthonormalized()), body_q(actual.basis.orthonormalized());
            Quaternion error=(target_q*body_q.inverse()).normalized();
            if(error.w<0) error=-error;
            Vector3 axis(error.x,error.y,error.z);
            real_t len=axis.length();
            Vector3 torque;
            if(len>1e-6f) torque=axis*(2*std::atan2(len,error.w)*stiffness/len);
            torque-=body->get_angular_velocity()*damping;
            body->apply_torque_impulse(torque.limit_length(max_force)*dt*(1-physical_weight));
        }
        if(physical_weight>0) {
            Transform3D local=inv*actual;
            int parent=s->get_bone_parent(bone);
            if(parent>=0) local=s->get_bone_global_poses()[parent].affine_inverse()*local;
            s->set_bone_pose_position(bone,s->get_bone_pose_position(bone).lerp(local.origin,physical_weight));
            Quaternion q(local.basis.orthonormalized());
            s->set_bone_pose_quaternion(bone,s->get_bone_pose_quaternion(bone).slerp(q,physical_weight).normalized());
        }
    }
}
void PhysicalAnimationController::_bind_methods() {
#define SETTING(setter,getter,label,type) \
    ClassDB::bind_method(D_METHOD(#setter,"value"), &PhysicalAnimationController::setter); \
    ClassDB::bind_method(D_METHOD(#getter), &PhysicalAnimationController::getter); \
    ADD_PROPERTY(PropertyInfo(Variant::type,label),#setter,#getter)
    SETTING(set_skeleton_path,get_skeleton_path,"skeleton_path",STRING);
    SETTING(set_bodies,get_bodies,"bodies",DICTIONARY);
    SETTING(set_physical_weight,get_physical_weight,"physical_weight",FLOAT);
    SETTING(set_stiffness,get_stiffness,"stiffness",FLOAT);
    SETTING(set_damping,get_damping,"damping",FLOAT);
    SETTING(set_max_force,get_max_force,"max_force",FLOAT);
    SETTING(set_drive,is_drive,"drive",BOOL);
    SETTING(set_enabled,is_enabled,"enabled",BOOL);
#undef SETTING
}
