#include "skeleton_retargeter_3d.h"

#include "scene/3d/skeleton_3d.h"

#include <algorithm>
#include <cmath>

void SkeletonRetargeter3D::_notification(int p_what) {
	if (p_what == NOTIFICATION_ENTER_TREE) {
		set_process(active);
	} else if (p_what == NOTIFICATION_EXIT_TREE) {
		set_process(false);
	} else if (p_what == NOTIFICATION_PROCESS && active) {
		retarget_pose();
	}
}

void SkeletonRetargeter3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_source_path", "path"), &SkeletonRetargeter3D::set_source_path);
	ClassDB::bind_method(D_METHOD("get_source_path"), &SkeletonRetargeter3D::get_source_path);
	ClassDB::bind_method(D_METHOD("set_target_path", "path"), &SkeletonRetargeter3D::set_target_path);
	ClassDB::bind_method(D_METHOD("get_target_path"), &SkeletonRetargeter3D::get_target_path);
	ClassDB::bind_method(D_METHOD("set_copy_position", "enabled"), &SkeletonRetargeter3D::set_copy_position);
	ClassDB::bind_method(D_METHOD("is_copying_position"), &SkeletonRetargeter3D::is_copying_position);
	ClassDB::bind_method(D_METHOD("set_copy_rotation", "enabled"), &SkeletonRetargeter3D::set_copy_rotation);
	ClassDB::bind_method(D_METHOD("is_copying_rotation"), &SkeletonRetargeter3D::is_copying_rotation);
	ClassDB::bind_method(D_METHOD("set_copy_scale", "enabled"), &SkeletonRetargeter3D::set_copy_scale);
	ClassDB::bind_method(D_METHOD("is_copying_scale"), &SkeletonRetargeter3D::is_copying_scale);
	ClassDB::bind_method(D_METHOD("set_weight", "weight"), &SkeletonRetargeter3D::set_weight);
	ClassDB::bind_method(D_METHOD("get_weight"), &SkeletonRetargeter3D::get_weight);
	ClassDB::bind_method(D_METHOD("set_active", "active"), &SkeletonRetargeter3D::set_active);
	ClassDB::bind_method(D_METHOD("is_active"), &SkeletonRetargeter3D::is_active);
	ClassDB::bind_method(D_METHOD("set_bone_mapping", "source_bone", "target_bone"), &SkeletonRetargeter3D::set_bone_mapping);
	ClassDB::bind_method(D_METHOD("remove_bone_mapping", "source_bone"), &SkeletonRetargeter3D::remove_bone_mapping);
	ClassDB::bind_method(D_METHOD("clear_bone_mappings"), &SkeletonRetargeter3D::clear_bone_mappings);
	ClassDB::bind_method(D_METHOD("set_bone_mappings", "mappings"), &SkeletonRetargeter3D::set_bone_mappings);
	ClassDB::bind_method(D_METHOD("get_bone_mappings"), &SkeletonRetargeter3D::get_bone_mappings);
	ClassDB::bind_method(D_METHOD("set_scale_translation", "enabled"), &SkeletonRetargeter3D::set_scale_translation);
	ClassDB::bind_method(D_METHOD("is_scaling_translation"), &SkeletonRetargeter3D::is_scaling_translation);
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "bone_mappings"), "set_bone_mappings", "get_bone_mappings");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "scale_translation"), "set_scale_translation", "is_scaling_translation");
	ClassDB::bind_method(D_METHOD("set_rotation_corrections","data"), &SkeletonRetargeter3D::set_rotation_corrections);
    ClassDB::bind_method(D_METHOD("get_rotation_corrections"), &SkeletonRetargeter3D::get_rotation_corrections);
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY,"rotation_corrections"),"set_rotation_corrections","get_rotation_corrections");
    ClassDB::bind_method(D_METHOD("retarget_pose"), &SkeletonRetargeter3D::retarget_pose);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "source_path"), "set_source_path", "get_source_path");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "target_path"), "set_target_path", "get_target_path");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "copy_position"), "set_copy_position", "is_copying_position");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "copy_rotation"), "set_copy_rotation", "is_copying_rotation");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "copy_scale"), "set_copy_scale", "is_copying_scale");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "weight", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_weight", "get_weight");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "active"), "set_active", "is_active");
}

void SkeletonRetargeter3D::set_weight(real_t p_weight) {
	if (std::isfinite(p_weight)) weight = Math::clamp(p_weight, 0.0f, 1.0f);
}

void SkeletonRetargeter3D::set_active(bool p_enabled) {
	active = p_enabled;
	set_process(active && is_inside_tree());
}

void SkeletonRetargeter3D::set_bone_mapping(const String &p_source_bone, const String &p_target_bone) {
	if (p_source_bone.empty() || p_target_bone.empty()) return;
	auto found = std::find_if(bone_map.begin(), bone_map.end(), [&](const auto &p_entry) { return p_entry.first == p_source_bone; });
	if (found == bone_map.end()) bone_map.emplace_back(p_source_bone, p_target_bone);
	else found->second = p_target_bone;
}

bool SkeletonRetargeter3D::remove_bone_mapping(const String &p_source_bone) {
	auto found = std::find_if(bone_map.begin(), bone_map.end(), [&](const auto &p_entry) { return p_entry.first == p_source_bone; });
	if (found == bone_map.end()) return false;
	bone_map.erase(found);
	return true;
}

Dictionary SkeletonRetargeter3D::get_bone_mappings() const {
	Dictionary d;
	for(const auto &m:bone_map) d[Variant(m.first)]=Variant(m.second);
	return d;
}
void SkeletonRetargeter3D::set_bone_mappings(const Dictionary &d) {
	std::vector<std::pair<String,String>> next;
	for(const auto &m:d.map()) {
		if(m.first.get_type()!=Variant::STRING || m.second.get_type()!=Variant::STRING) return;
		String a=m.first.as_string(), b=m.second.as_string();
		if(a.empty() || b.empty()) return;
		next.emplace_back(a,b);
	}
	bone_map=std::move(next);
}
Dictionary SkeletonRetargeter3D::match_bone_names(const Skeleton3D &source,const Skeleton3D &target) {
    Dictionary result;
    for (int i=0;i<source.get_bone_count();++i) {
        String name=source.get_bone_name(i);
        if (target.find_bone(name)>=0) result[Variant(name)]=Variant(name);
    }
    return result;
}
bool SkeletonRetargeter3D::retarget_pose() {
    auto *source=Object::cast_to<Skeleton3D>(get_node_or_null(source_path));
    auto *target=Object::cast_to<Skeleton3D>(get_node_or_null(target_path));
    return source && target && transfer_pose(*source,*target,get_bone_mappings(),rotation_corrections,
            copy_position,copy_rotation,copy_scale,scale_translation,weight);
}
bool SkeletonRetargeter3D::transfer_pose(Skeleton3D &src,Skeleton3D &dst,const Dictionary &mappings,
        const Dictionary &corrections,bool copy_position,bool copy_rotation,bool copy_scale,
        bool scale_translation,real_t weight) {
    auto *source=&src; auto *target=&dst;
    if (source==target || !std::isfinite(weight) || weight<=0) return false;
    weight=std::min(weight,1.0f);
	int applied = 0;
	for (int source_bone = 0; source_bone < source->get_bone_count(); ++source_bone) {
		const String source_name = source->get_bone_name(source_bone);
        String target_name=mappings.get(Variant(source_name),Variant(source_name)).as_string();
		const int target_bone = target->find_bone(target_name);
		if (target_bone < 0) continue;
		if (copy_position) {
			const Vector3 delta = source->get_bone_pose_position(source_bone) - source->get_bone_rest_position(source_bone);
			const real_t a=source->get_bone_rest_position(source_bone).length();
			const real_t b=target->get_bone_rest_position(target_bone).length();
			const real_t ratio=scale_translation && a>1e-6f ? b/a : 1;
			const Vector3 desired = target->get_bone_rest_position(target_bone) + delta*ratio;
			target->set_bone_pose_position(target_bone, target->get_bone_pose_position(target_bone).lerp(desired, weight));
		}
		if (copy_rotation) {
            Quaternion delta=source->get_bone_rest_quaternion(source_bone).inverse()*source->get_bone_pose_quaternion(source_bone);
            Quaternion correction=Quaternion::from_euler(corrections.get(Variant(source_name),Variant(Vector3())).as_vector3());
            delta=(correction*delta*correction.inverse()).normalized();
			const Quaternion desired = (target->get_bone_rest_quaternion(target_bone) * delta).normalized();
			target->set_bone_pose_quaternion(target_bone, target->get_bone_pose_quaternion(target_bone).slerp(desired, weight));
		}
		if (copy_scale) {
			const Vector3 source_rest = source->get_bone_rest_scale(source_bone);
			const Vector3 source_pose = source->get_bone_pose_scale(source_bone);
			const Vector3 ratio(source_rest.x != 0.0f ? source_pose.x / source_rest.x : 1.0f,
					source_rest.y != 0.0f ? source_pose.y / source_rest.y : 1.0f,
					source_rest.z != 0.0f ? source_pose.z / source_rest.z : 1.0f);
			const Vector3 desired = target->get_bone_rest_scale(target_bone) * ratio;
			target->set_bone_pose_scale(target_bone, target->get_bone_pose_scale(target_bone).lerp(desired, weight));
		}
		++applied;
	}
	return applied > 0;
}
