#include "skeleton_3d.h"

#include "core/io/file_access.h"
#include "scene/main/scene_tree.h"

#include <algorithm>

#include <cmath>

void Skeleton3D::_mark_dirty() {
	poses_dirty = true;
	pose_version++;
}

void Skeleton3D::set_source(const String &p_path) {
	source = p_path;
    authored_clips.clear();
	stop();
	bones.clear();
	shared.reset();
	blend_left = 0;
	_mark_dirty();
	if (p_path.empty()) {
		return;
	}
	String message;
	shared = FileAccess::exists(p_path) ? gltf_load_shared(p_path, &message) : std::shared_ptr<const GLTFData>();
	if (!shared) {
		print_error("Skeleton3D : " + p_path + " illisible (" + (message.empty() ? String("fichier introuvable") : message) + ").");
		return;
	}
	for (const GLTFData::Bone &b : shared->bones) {
		Bone bone;
		bone.name = b.name;
		bone.parent = b.parent;
		bone.rest_position = bone.position = b.position;
		bone.rest_rotation = bone.rotation = b.rotation;
		bone.rest_scale = bone.scale = b.scale;
		bones.push_back(bone);
	}
}

const std::vector<GLTFData::Clip> &Skeleton3D::_clips() const {
	static const std::vector<GLTFData::Clip> none;
	return shared ? shared->clips : none;
}

int Skeleton3D::add_bone(const String &p_name) {
	Bone bone;
	bone.name = p_name;
	bones.push_back(bone);
	_mark_dirty();
	return (int)bones.size() - 1;
}

void Skeleton3D::clear_bones() {
	bones.clear();
	_mark_dirty();
}

int Skeleton3D::find_bone(const String &p_name) const {
	for (size_t i = 0; i < bones.size(); i++) {
		if (bones[i].name == p_name) {
			return (int)i;
		}
	}
	return -1;
}

void Skeleton3D::set_bone_parent(int p_bone, int p_parent) {
	if (!_valid(p_bone) || p_parent == p_bone || p_parent >= (int)bones.size()) {
		return;
	}
	// Refuse une boucle : le parent ne doit pas descendre de l'os.
	for (int at = p_parent, guard = 0; at >= 0 && guard < (int)bones.size(); at = bones[at].parent, guard++) {
		if (at == p_bone) {
			print_error("Skeleton3D : un os ne peut pas descendre de lui-même.");
			return;
		}
	}
	bones[p_bone].parent = p_parent < 0 ? -1 : p_parent;
	_mark_dirty();
}

void Skeleton3D::set_bone_rest(int p_bone, const Vector3 &p_position, const Vector3 &p_rotation, const Vector3 &p_scale) {
	if (!_valid(p_bone)) {
		return;
	}
	Bone &bone = bones[p_bone];
	bone.rest_position = bone.position = p_position;
	bone.rest_rotation = bone.rotation = Quaternion::from_euler(p_rotation);
	bone.rest_scale = bone.scale = p_scale;
	_mark_dirty();
}

void Skeleton3D::set_bone_pose_position(int p_bone, const Vector3 &p_position) {
	if (_valid(p_bone)) {
		bones[p_bone].position = p_position;
		_mark_dirty();
	}
}

void Skeleton3D::set_bone_pose_rotation(int p_bone, const Vector3 &p_euler) {
	set_bone_pose_quaternion(p_bone, Quaternion::from_euler(p_euler));
}

void Skeleton3D::set_bone_pose_quaternion(int p_bone, const Quaternion &p_rotation) {
	if (_valid(p_bone)) {
		bones[p_bone].rotation = p_rotation;
		_mark_dirty();
	}
}

void Skeleton3D::set_bone_pose_scale(int p_bone, const Vector3 &p_scale) {
	if (_valid(p_bone)) {
		bones[p_bone].scale = p_scale;
		_mark_dirty();
	}
}

void Skeleton3D::reset_bone_pose(int p_bone) {
	if (_valid(p_bone)) {
		Bone &bone = bones[p_bone];
		bone.position = bone.rest_position;
		bone.rotation = bone.rest_rotation;
		bone.scale = bone.rest_scale;
		_mark_dirty();
	}
}

void Skeleton3D::reset_bone_poses() {
	for (int i = 0; i < (int)bones.size(); i++) {
		reset_bone_pose(i);
	}
}

const std::vector<Transform3D> &Skeleton3D::get_bone_global_poses() const {
	if (!poses_dirty && global_poses.size() == bones.size()) {
		return global_poses;
	}
	const size_t count = bones.size();
	global_poses.assign(count, Transform3D());
	// Un parent peut être rangé après son enfant : on résout dans l'ordre de la hiérarchie.
	std::vector<char> done(count, 0);
	std::vector<int> chain;
	for (size_t i = 0; i < count; i++) {
		chain.clear();
		for (int at = (int)i; at >= 0 && at < (int)count && !done[at] && chain.size() < count; at = bones[at].parent) {
			chain.push_back(at);
		}
		while (!chain.empty()) {
			const int at = chain.back();
			chain.pop_back();
			const Bone &bone = bones[at];
			const Transform3D local(bone.rotation.to_basis().scaled_local(bone.scale), bone.position);
			const bool has_parent = bone.parent >= 0 && bone.parent < (int)count && done[bone.parent];
			global_poses[at] = has_parent ? global_poses[bone.parent] * local : local;
			done[at] = 1;
		}
	}
	poses_dirty = false;
	return global_poses;
}

Vector3 Skeleton3D::get_bone_global_position(int p_bone) const {
	return _valid(p_bone) ? get_bone_global_poses()[p_bone].origin : Vector3();
}

mex::AnimationPose Skeleton3D::capture_pose() const {
	mex::AnimationPose pose;
	for (const Bone &b : bones) pose.bones.push_back({b.position, b.rotation, b.scale});
	return pose;
}
mex::AnimationPose Skeleton3D::get_rest_pose() const {
	mex::AnimationPose pose;
	for (const Bone &b : bones) pose.bones.push_back({b.rest_position, b.rest_rotation, b.rest_scale});
	return pose;
}
bool Skeleton3D::apply_pose(const mex::AnimationPose &p_pose) {
	if (p_pose.bones.size() != bones.size()) return false;
	for (size_t i=0; i<bones.size(); ++i) {
		bones[i].position = p_pose.bones[i].position;
		bones[i].rotation = p_pose.bones[i].rotation.normalized();
		bones[i].scale = p_pose.bones[i].scale;
	}
	_mark_dirty();
	return true;
}
bool Skeleton3D::sample_animation_pose(const String &p_name, double p_time, mex::AnimationPose &r_pose) {
	const GLTFData::Clip *clip = _find_clip(p_name);
	if (!clip || !std::isfinite(p_time)) return false;
	const auto saved = capture_pose();
	const double saved_left = blend_left;
	blend_left = 0;
	reset_bone_poses();
	_apply_clip(*clip, std::clamp(p_time, 0.0, (double)clip->length));
	r_pose = capture_pose();
	apply_pose(saved);
	blend_left = saved_left;
	return true;
}
bool Skeleton3D::apply_animation_layers(const std::vector<ClipLayer> &p_layers) {
	const auto base = capture_pose();
	std::vector<mex::AnimationPoseLayer> layers;
	for (const auto &clip : p_layers) {
		mex::AnimationPoseLayer layer;
		if (!sample_animation_pose(clip.name, clip.time, layer.pose)) return false;
		layer.weight = clip.weight; layer.mask = clip.mask; layer.mode = clip.mode;
		layers.push_back(std::move(layer));
	}
	mex::AnimationPose result;
	return mex::AnimationMixer::mix(base, get_rest_pose(), layers, result) && apply_pose(result);
}

bool Skeleton3D::set_bone_name(int bone, const String &name) {
    if (!_valid(bone) || name.empty() || (find_bone(name)>=0 && find_bone(name)!=bone)) return false;
    // Les pistes rédigées utilisent les indices d'os.
    bones[bone].name=name; _mark_dirty(); return true;
}
bool Skeleton3D::remove_last_bone() {
    if (bones.empty() || !source.empty() || !authored_clips.empty()) return false;
    for (const Bone &b:bones) if (b.parent==(int)bones.size()-1) return false;
    bones.pop_back(); _mark_dirty(); return true;
}
Array Skeleton3D::get_rig_data() const {
    Array result;
    for (const Bone &b:bones) {
        Dictionary d;
        d[Variant("name")]=Variant(b.name); d[Variant("parent")]=Variant(b.parent);
        d[Variant("position")]=Variant(b.rest_position);
        d[Variant("rotation")]=Variant(b.rest_rotation.get_euler());
        d[Variant("scale")]=Variant(b.rest_scale); result.push_back(Variant(d));
    }
    return result;
}
bool Skeleton3D::set_rig_data(const Array &data) {
    std::vector<Bone> next;
    for (const Variant &v:data.vec()) {
        Dictionary d=v.as_dictionary(); Bone b;
        b.name=d.get(Variant("name"),Variant(String())).as_string();
        b.parent=(int)d.get(Variant("parent"),Variant(-1)).as_int();
        b.rest_position=b.position=d.get(Variant("position"),Variant(Vector3())).as_vector3();
        b.rest_rotation=b.rotation=Quaternion::from_euler(d.get(Variant("rotation"),Variant(Vector3())).as_vector3());
        b.rest_scale=b.scale=d.get(Variant("scale"),Variant(Vector3(1,1,1))).as_vector3();
        if (b.name.empty() || b.parent < -1 || b.parent >= (int)data.size()) return false;
        for (const Bone &old:next) if (old.name==b.name) return false;
        next.push_back(b);
    }
    for (size_t i=0;i<next.size();++i) {
        int at=(int)i;
        for (size_t n=0;at>=0;++n) {
            if (n>=next.size()) return false;
            at=next[at].parent;
        }
    }
    stop(); bones=std::move(next); _mark_dirty(); return true;
}
Dictionary Skeleton3D::get_authored_clips() const {
    Dictionary result;
    for (const auto &clip:authored_clips) {
        Dictionary d; d[Variant("length")]=Variant(clip.length);
        Array tracks;
        for (const auto &t:clip.tracks) {
            Dictionary tr; tr[Variant("bone")]=Variant(t.bone); tr[Variant("path")]=Variant(t.path);
            Array times,values;
            for (float v:t.times) times.push_back(Variant(v));
            for (float v:t.values) values.push_back(Variant(v));
            tr[Variant("times")]=Variant(times); tr[Variant("values")]=Variant(values);
            tracks.push_back(Variant(tr));
        }
        d[Variant("tracks")]=Variant(tracks); result[Variant(clip.name)]=Variant(d);
    }
    return result;
}
bool Skeleton3D::set_authored_clips(const Dictionary &data) {
    std::vector<GLTFData::Clip> next;
    for (const auto &entry:data.map()) {
        GLTFData::Clip clip; clip.name=entry.first.as_string();
        for (const auto &imported:_clips()) if (imported.name==clip.name) return false;
        Dictionary d=entry.second.as_dictionary();
        clip.length=(float)d.get(Variant("length"),Variant(1.0f)).as_float();
        if (clip.name.empty() || !std::isfinite(clip.length) || clip.length<=0) return false;
        Array tracks=d.get(Variant("tracks"),Variant(Array())).as_array();
        for (const Variant &v:tracks.vec()) {
            Dictionary tr=v.as_dictionary(); GLTFData::Track t;
            t.bone=(int)tr.get(Variant("bone"),Variant(-1)).as_int();
            t.path=(int)tr.get(Variant("path"),Variant(-1)).as_int();
            if (!_valid(t.bone) || t.path<0 || t.path>2) return false;
            Array times=tr.get(Variant("times"),Variant(Array())).as_array();
            Array values=tr.get(Variant("values"),Variant(Array())).as_array();
            int stride=t.path==1?4:3;
            if (values.size()!=times.size()*stride) return false;
            for (const Variant &x:times.vec()) {
                float f=(float)x.as_float();
                if (!std::isfinite(f) || f<0 || f>clip.length || (!t.times.empty() && f<=t.times.back())) return false;
                t.times.push_back(f);
            }
            for (const Variant &x:values.vec()) {
                float f=(float)x.as_float(); if (!std::isfinite(f)) return false; t.values.push_back(f);
            }
            if (!t.times.empty()) clip.tracks.push_back(std::move(t));
        }
        next.push_back(std::move(clip));
    }
    stop(); authored_clips=std::move(next); return true;
}
bool Skeleton3D::add_pose_clip(const String &name, real_t length) {
    if (name.empty() || _find_clip(name) || !std::isfinite(length) || length<=0) return false;
    GLTFData::Clip clip; clip.name=name; clip.length=length; authored_clips.push_back(clip); return true;
}
bool Skeleton3D::set_pose_clip_length(const String &name,real_t length) {
    if (!std::isfinite(length) || length<=0) return false;
    for (auto &clip:authored_clips) if (clip.name==name) {
        for (const auto &track:clip.tracks) if (!track.times.empty() && track.times.back()>length) return false;
        clip.length=length; return true;
    }
    return false;
}
bool Skeleton3D::remove_pose_clip(const String &name) {
    for (auto it=authored_clips.begin();it!=authored_clips.end();++it) if (it->name==name) {
        if (current==name) { stop(); current=String(); }
        authored_clips.erase(it); return true;
    }
    return false;
}
bool Skeleton3D::remove_pose_key(const String &name,int bone,real_t at) {
    if (!_valid(bone) || !std::isfinite(at)) return false;
    for (auto &clip:authored_clips) if (clip.name==name) {
        bool removed=false;
        for (auto &track:clip.tracks) if (track.bone==bone) {
            for (size_t i=0;i<track.times.size();++i) if (std::abs(track.times[i]-at)<1e-5f) {
                int stride=track.path==1?4:3;
                track.times.erase(track.times.begin()+i);
                track.values.erase(track.values.begin()+i*stride,track.values.begin()+(i+1)*stride);
                removed=true; break;
            }
        }
        return removed;
    }
    return false;
}
bool Skeleton3D::insert_pose_key(const String &name,int bone,real_t at,const Vector3 &position,const Vector3 &rotation,const Vector3 &scale) {
    if (!_valid(bone) || !std::isfinite(at)) return false;
    for (auto &clip:authored_clips) if (clip.name==name) {
        if (at<0 || at>clip.length) return false;
        Quaternion q=Quaternion::from_euler(rotation).normalized();
        const float vals[3][4]={{position.x,position.y,position.z,0},{q.x,q.y,q.z,q.w},{scale.x,scale.y,scale.z,0}};
        for (int path=0;path<3;++path) {
            GLTFData::Track *track=nullptr;
            for (auto &t:clip.tracks) if (t.bone==bone && t.path==path) { track=&t; break; }
            if (!track) { GLTFData::Track t; t.bone=bone; t.path=path; clip.tracks.push_back(t); track=&clip.tracks.back(); }
            auto it=std::lower_bound(track->times.begin(),track->times.end(),at);
            size_t index=it-track->times.begin(); int stride=path==1?4:3;
            if (it!=track->times.end() && std::abs(*it-at)<1e-5f)
                std::copy(vals[path],vals[path]+stride,track->values.begin()+index*stride);
            else {
                track->times.insert(it,at);
                track->values.insert(track->values.begin()+index*stride,vals[path],vals[path]+stride);
            }
        }
        return true;
    }
    return false;
}

// --- Animations ---
const GLTFData::Clip *Skeleton3D::_find_clip(const String &p_name) const {
    for (const auto &clip:authored_clips) if (clip.name==p_name) return &clip;
	for (const GLTFData::Clip &clip : _clips()) {
		if (clip.name == p_name) {
			return &clip;
		}
	}
	return nullptr;
}

Array Skeleton3D::get_animation_list() const {
	Array list;
    for (const auto &clip:authored_clips) list.push_back(Variant(clip.name));
	for (const GLTFData::Clip &clip : _clips()) {
		list.push_back(Variant(clip.name));
	}
	return list;
}

real_t Skeleton3D::get_animation_length(const String &p_name) const {
	const GLTFData::Clip *clip = _find_clip(p_name);
	return clip ? clip->length : 0;
}

void Skeleton3D::_apply_clip(const GLTFData::Clip &p_clip, double p_time) {
	const float t = (float)p_time;
	for (const GLTFData::Track &track : p_clip.tracks) {
		if (!_valid(track.bone) || track.times.empty()) {
			continue;
		}
		const int stride = track.path == 1 ? 4 : 3;
		// Clés qui encadrent l'instant demandé.
		size_t next = 0;
		while (next < track.times.size() && track.times[next] <= t) {
			next++;
		}
		const size_t previous = next == 0 ? 0 : next - 1;
		if (next >= track.times.size()) {
			next = track.times.size() - 1;
		}
		float weight = 0;
		if (next != previous && !track.step) {
			const float span = track.times[next] - track.times[previous];
			weight = span > 0 ? (t - track.times[previous]) / span : 0;
		}
		const float *a = &track.values[previous * stride];
		const float *b = &track.values[next * stride];
		Bone &bone = bones[track.bone];
		if (track.path == 1) {
			bone.rotation = Quaternion(a[0], a[1], a[2], a[3]).slerp(Quaternion(b[0], b[1], b[2], b[3]), weight).normalized();
		} else {
			const Vector3 value = Vector3(a[0], a[1], a[2]) * (1.0f - weight) + Vector3(b[0], b[1], b[2]) * weight;
			if (track.path == 0) {
				bone.position = value;
			} else {
				bone.scale = value;
			}
		}
	}
	if (blend_left > 0 && blend_total > 0 && blend_from.size() == bones.size()) {
		float w = 1.0f - (float)(blend_left / blend_total);
		w = w * w * (3.0f - 2.0f * w); // départ et arrivée en douceur
		for (size_t i = 0; i < bones.size(); i++) {
			bones[i].position = blend_from[i].position.lerp(bones[i].position, w);
			bones[i].scale = blend_from[i].scale.lerp(bones[i].scale, w);
			bones[i].rotation = blend_from[i].rotation.slerp(bones[i].rotation, w).normalized();
		}
	}
	_mark_dirty();
}

void Skeleton3D::play(const String &p_name) {
	const String name = p_name.empty() ? (current.empty() ? (!authored_clips.empty() ? authored_clips[0].name : (!_clips().empty() ? _clips()[0].name : String())) : current) : p_name;
	const GLTFData::Clip *clip = _find_clip(name);
	if (!clip) {
		print_error("Skeleton3D : animation « " + name + " » introuvable.");
		return;
	}
    if (playing && current==name) return;
	// Fondu : on retient la pose du moment, et on glisse d'elle vers la nouvelle animation.
	if (blend_time > 0 && is_inside_tree() && !bones.empty()) {
		blend_from.resize(bones.size());
		for (size_t i = 0; i < bones.size(); i++) {
			blend_from[i].position = bones[i].position;
			blend_from[i].rotation = bones[i].rotation;
			blend_from[i].scale = bones[i].scale;
		}
		blend_left = blend_total = blend_time;
	} else {
		blend_left = 0;
	}
	current = name;
	time = 0.0;
	playing = true;
	_apply_clip(*clip, 0.0);
	set_process_internal(!tree_driven);
}

void Skeleton3D::apply_blend(const std::vector<std::pair<String, real_t>> &p_clips, real_t p_normalized_time) {
	if (!std::isfinite(p_normalized_time) || bones.empty()) return;
	std::vector<BlendPose> blended(bones.size());
	std::vector<double> total_weight(bones.size(), 0.0);
	const double normalized_time = std::clamp((double)p_normalized_time, 0.0, 1.0);
	bool any_clip = false;
	for (const auto &entry : p_clips) {
		const double weight = std::isfinite(entry.second) ? std::max(0.0, (double)entry.second) : 0.0;
		const GLTFData::Clip *clip = _find_clip(entry.first);
		if (!clip || weight <= 0.0) continue;
		any_clip = true;
		reset_bone_poses();
		_apply_clip(*clip, normalized_time * clip->length);
		for (size_t i = 0; i < bones.size(); ++i) {
			const BlendPose sample{ bones[i].position, bones[i].scale, bones[i].rotation };
			if (total_weight[i] == 0.0) {
				blended[i] = sample;
				total_weight[i] = weight;
			} else {
				const real_t factor = (real_t)(weight / (total_weight[i] + weight));
				blended[i].position = blended[i].position.lerp(sample.position, factor);
				blended[i].scale = blended[i].scale.lerp(sample.scale, factor);
				blended[i].rotation = blended[i].rotation.slerp(sample.rotation, factor).normalized();
				total_weight[i] += weight;
			}
		}
	}
	if (!any_clip) return;
	for (size_t i = 0; i < bones.size(); ++i) {
		bones[i].position = blended[i].position;
		bones[i].scale = blended[i].scale;
		bones[i].rotation = blended[i].rotation;
	}
	_mark_dirty();
}

void Skeleton3D::stop() {
	playing = false;
	set_process_internal(false);
}

void Skeleton3D::seek(double p_time) {
	const GLTFData::Clip *clip = _find_clip(current);
	if (clip) {
		time = std::min(std::max(p_time, 0.0), (double)clip->length);
		_apply_clip(*clip, time);
	}
}

void Skeleton3D::advance_animation(double delta) {
    if (!std::isfinite(delta)) return;
			const GLTFData::Clip *clip = playing ? _find_clip(current) : nullptr;
			if (!clip) {
				stop();
                return;
			}
			time += delta * speed_scale;
			if (blend_left > 0) {
				blend_left = std::max(blend_left - delta, 0.0);
			}
			bool finished = false;
			if (clip->length <= 0) {
				time = 0;
			} else if (loop) {
				time = std::fmod(time, (double)clip->length);
				if (time < 0) {
					time += clip->length;
				}
			} else if (time >= clip->length || time < 0) {
				time = time < 0 ? 0.0 : (double)clip->length;
				finished = true;
			}
			_apply_clip(*clip, time);
			if (finished) {
				stop();
				emit_signal("animation_finished", current);
			}
}

void Skeleton3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			if (!autoplay.empty() && !get_tree()->is_edit_mode()) {
				play(autoplay);
			}
		} break;
		case NOTIFICATION_INTERNAL_PROCESS: {
            advance_animation(get_process_delta_time());
        } break;
	}
}

void Skeleton3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_source", "path"), &Skeleton3D::set_source);
	ClassDB::bind_method(D_METHOD("get_source"), &Skeleton3D::get_source);
    ClassDB::bind_method(D_METHOD("set_bone_name","bone","name"), &Skeleton3D::set_bone_name);
    ClassDB::bind_method(D_METHOD("remove_last_bone"), &Skeleton3D::remove_last_bone);
    ClassDB::bind_method(D_METHOD("get_rig_data"), &Skeleton3D::get_rig_data);
    ClassDB::bind_method(D_METHOD("set_rig_data","data"), &Skeleton3D::set_rig_data);
    ClassDB::bind_method(D_METHOD("get_authored_clips"), &Skeleton3D::get_authored_clips);
    ClassDB::bind_method(D_METHOD("set_authored_clips","data"), &Skeleton3D::set_authored_clips);
    ClassDB::bind_method(D_METHOD("add_pose_clip","name","length"), &Skeleton3D::add_pose_clip);
    ClassDB::bind_method(D_METHOD("set_pose_clip_length","name","length"), &Skeleton3D::set_pose_clip_length);
    ClassDB::bind_method(D_METHOD("remove_pose_clip","name"), &Skeleton3D::remove_pose_clip);
    ClassDB::bind_method(D_METHOD("remove_pose_key","clip","bone","time"), &Skeleton3D::remove_pose_key);
    ClassDB::bind_method(D_METHOD("insert_pose_key","clip","bone","time","position","rotation","scale"), &Skeleton3D::insert_pose_key);
	ClassDB::bind_method(D_METHOD("add_bone", "name"), &Skeleton3D::add_bone);
	ClassDB::bind_method(D_METHOD("clear_bones"), &Skeleton3D::clear_bones);
	ClassDB::bind_method(D_METHOD("get_bone_count"), &Skeleton3D::get_bone_count);
	ClassDB::bind_method(D_METHOD("find_bone", "name"), &Skeleton3D::find_bone);
	ClassDB::bind_method(D_METHOD("get_bone_name", "bone"), &Skeleton3D::get_bone_name);
	ClassDB::bind_method(D_METHOD("get_bone_parent", "bone"), &Skeleton3D::get_bone_parent);
	ClassDB::bind_method(D_METHOD("set_bone_parent", "bone", "parent"), &Skeleton3D::set_bone_parent);
	ClassDB::bind_method(D_METHOD("set_bone_rest", "bone", "position", "rotation", "scale"), &Skeleton3D::set_bone_rest);
	ClassDB::bind_method(D_METHOD("set_bone_pose_position", "bone", "position"), &Skeleton3D::set_bone_pose_position);
	ClassDB::bind_method(D_METHOD("get_bone_pose_position", "bone"), &Skeleton3D::get_bone_pose_position);
	ClassDB::bind_method(D_METHOD("set_bone_pose_rotation", "bone", "euler"), &Skeleton3D::set_bone_pose_rotation);
	ClassDB::bind_method(D_METHOD("get_bone_pose_rotation", "bone"), &Skeleton3D::get_bone_pose_rotation);
	ClassDB::bind_method(D_METHOD("set_bone_pose_scale", "bone", "scale"), &Skeleton3D::set_bone_pose_scale);
	ClassDB::bind_method(D_METHOD("get_bone_pose_scale", "bone"), &Skeleton3D::get_bone_pose_scale);
	ClassDB::bind_method(D_METHOD("reset_bone_pose", "bone"), &Skeleton3D::reset_bone_pose);
	ClassDB::bind_method(D_METHOD("reset_bone_poses"), &Skeleton3D::reset_bone_poses);
	ClassDB::bind_method(D_METHOD("get_bone_global_position", "bone"), &Skeleton3D::get_bone_global_position);
	ClassDB::bind_method(D_METHOD("get_animation_list"), &Skeleton3D::get_animation_list);
	ClassDB::bind_method(D_METHOD("has_animation", "name"), &Skeleton3D::has_animation);
	ClassDB::bind_method(D_METHOD("get_animation_length", "name"), &Skeleton3D::get_animation_length);
	ClassDB::bind_method(D_METHOD("play", "name"), &Skeleton3D::play, DEFVAL(String()));
	ClassDB::bind_method(D_METHOD("stop"), &Skeleton3D::stop);
	ClassDB::bind_method(D_METHOD("is_playing"), &Skeleton3D::is_playing);
	ClassDB::bind_method(D_METHOD("get_current_animation"), &Skeleton3D::get_current_animation);
	ClassDB::bind_method(D_METHOD("seek", "time"), &Skeleton3D::seek);
	ClassDB::bind_method(D_METHOD("get_current_animation_position"), &Skeleton3D::get_current_animation_position);
	ClassDB::bind_method(D_METHOD("set_autoplay", "name"), &Skeleton3D::set_autoplay);
	ClassDB::bind_method(D_METHOD("get_autoplay"), &Skeleton3D::get_autoplay);
	ClassDB::bind_method(D_METHOD("set_loop", "loop"), &Skeleton3D::set_loop);
	ClassDB::bind_method(D_METHOD("has_loop"), &Skeleton3D::has_loop);
	ClassDB::bind_method(D_METHOD("set_blend_time", "time"), &Skeleton3D::set_blend_time);
	ClassDB::bind_method(D_METHOD("get_blend_time"), &Skeleton3D::get_blend_time);
	ClassDB::bind_method(D_METHOD("set_speed_scale", "scale"), &Skeleton3D::set_speed_scale);
	ClassDB::bind_method(D_METHOD("get_speed_scale"), &Skeleton3D::get_speed_scale);

	ADD_PROPERTY(PropertyInfo(Variant::STRING, "source", PROPERTY_HINT_FILE, "glb,gltf"), "set_source", "get_source");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "autoplay"), "set_autoplay", "get_autoplay");
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "rig_data", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NO_EDITOR), "set_rig_data", "get_rig_data");
    ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "authored_clips", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NO_EDITOR), "set_authored_clips", "get_authored_clips");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "loop"), "set_loop", "has_loop");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "speed_scale", PROPERTY_HINT_RANGE, "-4,4,0.01"), "set_speed_scale", "get_speed_scale");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "blend_time", PROPERTY_HINT_RANGE, "0,2,0.01"), "set_blend_time", "get_blend_time");

	ADD_SIGNAL(MethodInfo("animation_finished", PropertyInfo(Variant::STRING, "name")));
}

// ---------------------------------------------------------------------------
// BoneAttachment3D
// ---------------------------------------------------------------------------
void BoneAttachment3D::_follow(bool p_force) {
	Skeleton3D *skeleton = is_inside_tree() ? Object::cast_to<Skeleton3D>(get_parent()) : nullptr;
	if (!skeleton) {
		followed = 0;
		return;
	}
	// L'os est recherché de nouveau si le squelette a changé (autre nœud, autre fichier source).
	if (p_force || followed != skeleton->get_instance_id() || bone < 0 || skeleton->get_bone_name(bone) != bone_name) {
		followed = skeleton->get_instance_id();
		bone = skeleton->find_bone(bone_name);
		followed_version = 0;
	}
	if (bone < 0 || bone >= skeleton->get_bone_count() || followed_version == skeleton->get_pose_version()) {
		return;
	}
	followed_version = skeleton->get_pose_version();
	set_transform(skeleton->get_bone_global_poses()[bone]);
}

void BoneAttachment3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			set_process_internal(true);
			_follow(true);
		} break;
		case NOTIFICATION_INTERNAL_PROCESS: {
			_follow(false);
		} break;
	}
}

void BoneAttachment3D::set_bone_name(const String &p_name) {
	bone_name = p_name;
	_follow(true);
}

void BoneAttachment3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_bone_name", "name"), &BoneAttachment3D::set_bone_name);
	ClassDB::bind_method(D_METHOD("get_bone_name"), &BoneAttachment3D::get_bone_name);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "bone_name"), "set_bone_name", "get_bone_name");
}
