#include "animation_player.h"

#include "scene/main/scene_tree.h"
#include "scene/animation/animation_curve.h"

#include <algorithm>
#include <cmath>

// Une courbe explicite prend la place de la transition Tween de la piste.
static real_t evaluate_track_easing(const Dictionary &animation, const Variant &track, real_t t) {
    const Dictionary curves = animation.get(Variant("curves"), Variant(Dictionary())).as_dictionary();
    const Array rows = curves.get(track, Variant(Array())).as_array();
    if (rows.size() >= 2) {
        std::vector<mex::AnimationCurve::Key> keys;
        for (const Variant &row : rows.vec()) {
            const Array k = row.as_array();
            if (k.size() != 4) return t;
            keys.push_back({k[0].as_float(), (real_t)k[1].as_float(), (real_t)k[2].as_float(), (real_t)k[3].as_float()});
        }
        mex::AnimationCurve curve;
        if (curve.set_keys(std::move(keys))) return curve.sample(t);
    }
    const Dictionary easing = animation.get(Variant("easing"), Variant(Dictionary())).as_dictionary();
    const Array pair = easing.get(track, Variant(Array())).as_array();
    return pair.size() >= 2 ? (real_t)Tween::run_equation((int)pair[0].as_int(), (int)pair[1].as_int(), t) : t;
}

Variant AnimationPlayer::_deep_copy(const Variant &p_value) {
	if (p_value.get_type() == Variant::DICTIONARY) {
		Dictionary out;
		for (const auto &kv : p_value.as_dictionary().map()) {
			out[kv.first] = _deep_copy(kv.second);
		}
		return Variant(out);
	}
	if (p_value.get_type() == Variant::ARRAY) {
		Array out;
		for (const Variant &v : p_value.as_array().vec()) {
			out.push_back(_deep_copy(v));
		}
		return Variant(out);
	}
	return p_value;
}

void AnimationPlayer::set_animations(const Dictionary &p_animations) {
	animations = _deep_copy(Variant(p_animations)).as_dictionary();
}

Dictionary AnimationPlayer::_get_animation(const String &p_name) const {
	return animations.get(Variant(p_name), Variant(Dictionary())).as_dictionary();
}

Array AnimationPlayer::_get_track(const String &p_name, const String &p_track, bool p_create) {
	if (!has_animation(p_name)) {
		return Array();
	}
	Dictionary anim = _get_animation(p_name);
	if (!anim.has(Variant("tracks"))) {
		if (!p_create) {
			return Array();
		}
		anim[Variant("tracks")] = Variant(Dictionary());
	}
	Dictionary tracks = anim[Variant("tracks")].as_dictionary();
	if (!tracks.has(Variant(p_track))) {
		if (!p_create) {
			return Array();
		}
		tracks[Variant(p_track)] = Variant(Array());
	}
	return tracks[Variant(p_track)].as_array();
}

void AnimationPlayer::add_animation(const String &p_name, real_t p_length, bool p_loop) {
	if (p_name.empty() || has_animation(p_name)) {
		return;
	}
	Dictionary anim;
	anim[Variant("length")] = Variant((double)std::max((real_t)0.01, p_length));
	anim[Variant("loop")] = Variant(p_loop);
	anim[Variant("tracks")] = Variant(Dictionary());
	animations[Variant(p_name)] = Variant(anim);
}

void AnimationPlayer::remove_animation(const String &p_name) {
	animations.erase(Variant(p_name));
	if (current == p_name) {
		current.clear();
		playing = false;
	}
}

Dictionary AnimationPlayer::get_animation_markers(const String &name) const {
    return _get_animation(name).get(Variant("markers"),Variant(Dictionary())).as_dictionary().duplicate();
}
bool AnimationPlayer::set_animation_marker(const String &name,const String &marker,real_t time) {
    if (!has_animation(name) || marker.empty() || !std::isfinite(time) || time<0 || time>get_animation_length(name)) return false;
    Dictionary animation=_get_animation(name), markers=get_animation_markers(name);
    markers[Variant(marker)]=Variant(time); animation[Variant("markers")]=Variant(markers);
    animations[Variant(name)]=Variant(animation); return true;
}
bool AnimationPlayer::remove_animation_marker(const String &name,const String &marker) {
    if (!has_animation(name)) return false;
    Dictionary animation=_get_animation(name), markers=get_animation_markers(name);
    if (!markers.has(Variant(marker))) return false;
    markers.erase(Variant(marker)); animation[Variant("markers")]=Variant(markers);
    animations[Variant(name)]=Variant(animation); return true;
}
void AnimationPlayer::set_animation_length(const String &p_name, real_t p_length) {
	if (has_animation(p_name)) {
		_get_animation(p_name)[Variant("length")] = Variant((double)std::max((real_t)0.01, p_length));
	}
}

real_t AnimationPlayer::get_animation_length(const String &p_name) const {
	return (real_t)_get_animation(p_name).get(Variant("length"), Variant(1.0)).as_float();
}

void AnimationPlayer::set_animation_loop(const String &p_name, bool p_loop) {
	if (has_animation(p_name)) {
		_get_animation(p_name)[Variant("loop")] = Variant(p_loop);
	}
}

bool AnimationPlayer::get_animation_loop(const String &p_name) const {
	return _get_animation(p_name).get(Variant("loop"), Variant(false)).as_bool();
}

Array AnimationPlayer::get_track_list(const String &p_name) const {
	return _get_animation(p_name).get(Variant("tracks"), Variant(Dictionary())).as_dictionary().keys();
}

void AnimationPlayer::track_insert_key(const String &p_name, const String &p_track, real_t p_time, const Variant &p_value) {
	if (!has_animation(p_name) || p_track.find(':') == String::npos) {
		print_error("AnimationPlayer : piste invalide '" + p_track + "' (format attendu : Chemin:propriete).");
		return;
	}
	Array keys = _get_track(p_name, p_track, true);
	std::vector<Variant> &v = keys.vec();
	// Remplace la clé existante au même instant, sinon insère en gardant l'ordre chronologique.
	size_t i = 0;
	for (; i + 1 < v.size(); i += 2) {
		const real_t t = (real_t)v[i].as_float();
		if (std::fabs(t - p_time) < 0.0005f) {
			v[i + 1] = p_value;
			return;
		}
		if (t > p_time) {
			break;
		}
	}
	v.insert(v.begin() + i, { Variant((double)p_time), p_value });
}

void AnimationPlayer::track_remove_key(const String &p_name, const String &p_track, int p_index) {
	Array keys = _get_track(p_name, p_track, false);
	std::vector<Variant> &v = keys.vec();
	if (p_index < 0 || (size_t)(p_index * 2 + 1) >= v.size()) {
		return;
	}
	v.erase(v.begin() + p_index * 2, v.begin() + p_index * 2 + 2);
	if (v.empty()) {
		remove_track(p_name, p_track);
	}
}

void AnimationPlayer::remove_track(const String &p_name, const String &p_track) {
	Dictionary anim = _get_animation(p_name);
	if (anim.has(Variant("tracks"))) {
		anim[Variant("tracks")].as_dictionary().erase(Variant(p_track));
	}
}

int AnimationPlayer::track_get_key_count(const String &p_name, const String &p_track) const {
	return const_cast<AnimationPlayer *>(this)->_get_track(p_name, p_track, false).size() / 2;
}

real_t AnimationPlayer::track_get_key_time(const String &p_name, const String &p_track, int p_index) const {
	const Array keys = const_cast<AnimationPlayer *>(this)->_get_track(p_name, p_track, false);
	return p_index >= 0 && p_index * 2 + 1 < keys.size() ? (real_t)keys[p_index * 2].as_float() : 0;
}

Variant AnimationPlayer::track_get_key_value(const String &p_name, const String &p_track, int p_index) const {
	const Array keys = const_cast<AnimationPlayer *>(this)->_get_track(p_name, p_track, false);
	return p_index >= 0 && p_index * 2 + 1 < keys.size() ? keys[p_index * 2 + 1] : Variant();
}

Variant AnimationPlayer::interpolate(const Variant &p_a, const Variant &p_b, real_t p_t) {
	if (p_a.get_type() != p_b.get_type()) {
		if (p_a.is_num() && p_b.is_num()) {
			return Variant(Math::lerp(p_a.as_float(), p_b.as_float(), (double)p_t));
		}
		return p_a;
	}
	switch (p_a.get_type()) {
		case Variant::FLOAT:
			return Variant(Math::lerp(p_a.as_float(), p_b.as_float(), (double)p_t));
		case Variant::VECTOR2:
			return Variant(p_a.as_vector2().lerp(p_b.as_vector2(), p_t));
		case Variant::VECTOR3:
			return Variant(p_a.as_vector3().lerp(p_b.as_vector3(), p_t));
		case Variant::COLOR:
			return Variant(p_a.as_color().lerp(p_b.as_color(), p_t));
		default:
			return p_a; // entiers (numéros d'image), booléens, textes... : pas d'interpolation
	}
}

void AnimationPlayer::apply(const String &p_name, double p_time) {
	Node *root = get_parent();
	if (!root || !has_animation(p_name)) {
		return;
	}
	const Dictionary animation = _get_animation(p_name);
	const Dictionary tracks = animation.get(Variant("tracks"), Variant(Dictionary())).as_dictionary();
	const bool blending = blend_time > 0 && blend_elapsed < blend_time && p_name == current;
	for (const auto &kv : tracks.map()) {
		const String track = kv.first.as_string();
		// La piste extraite sert au contrôleur physique et ne translate pas aussi le nœud animé.
		if (!root_motion_track.empty() && track == root_motion_track) continue;
		const size_t colon = track.rfind(':');
		if (colon == String::npos) {
			continue;
		}
		const String path = track.substr(0, colon);
		const String property = track.substr(colon + 1);
		Node *node = (path.empty() || path == ".") ? root : root->get_node_or_null(path);
		if (!node) {
			continue;
		}
		const Array key_array = kv.second.as_array();
		const std::vector<Variant> &keys = key_array.vec();
		const size_t count = keys.size() / 2;
		if (count == 0) {
			continue;
		}
		// Clés encadrant l'instant demandé.
		size_t next = 0;
		while (next < count && keys[next * 2].as_float() <= p_time) {
			next++;
		}
		Variant value;
		if (next == 0) {
			value = keys[1];
		} else if (next >= count) {
			value = keys[(count - 1) * 2 + 1];
		} else {
			const double t0 = keys[(next - 1) * 2].as_float();
			const double t1 = keys[next * 2].as_float();
			real_t t = t1 > t0 ? (real_t)((p_time - t0) / (t1 - t0)) : 0.0f;
			t = evaluate_track_easing(animation, kv.first, t);
			value = interpolate(keys[(next - 1) * 2 + 1], keys[next * 2 + 1], t);
		}
		if (blending && blend_from.has(kv.first)) {
			value = interpolate(blend_from.get(kv.first, Variant()), value, (real_t)(blend_elapsed / blend_time));
		}
		node->set(property, value);
	}
}

void AnimationPlayer::apply_blend(const std::vector<std::pair<String, real_t>> &p_clips, real_t p_normalized_time) {
	if (!std::isfinite(p_normalized_time)) return;
	struct BlendedProperty { Node *node = nullptr; String property; Variant value; double weight = 0.0; };
	std::vector<BlendedProperty> blended;
	struct BlendRestore { double &value; double saved; ~BlendRestore() { value = saved; } } restore{blend_time, blend_time};
	blend_time = 0.0;
	const double normalized_time = std::clamp((double)p_normalized_time, 0.0, 1.0);
	if (!root_motion_track.empty()) {
		Vector3 weighted_delta;
		double total_weight = 0.0;
		if (has_blend_root_motion_position) {
			auto sample = [&](const String &animation_name, double time) {
				const Array keys = _get_track(animation_name, root_motion_track, false);
				const size_t count = keys.size() / 2;
				if (count == 0) return Vector3();
				size_t next = 0;
				while (next < count && keys[next * 2].as_float() <= time) ++next;
				Variant value;
				if (next == 0) value = keys[1];
				else if (next >= count) value = keys[(count - 1) * 2 + 1];
				else {
					const double from = keys[(next - 1) * 2].as_float();
					const double to = keys[next * 2].as_float();
					real_t factor = to > from ? (real_t)((time - from) / (to - from)) : 0.0f;
					factor = evaluate_track_easing(_get_animation(animation_name), Variant(root_motion_track), factor);
					value = interpolate(keys[(next - 1) * 2 + 1], keys[next * 2 + 1], factor);
				}
				return value.get_type() == Variant::VECTOR3 ? value.as_vector3() : Vector3();
			};
			for (const auto &clip : p_clips) {
				const double weight = std::isfinite(clip.second) ? std::max(0.0, (double)clip.second) : 0.0;
				if (weight <= 0.0 || !has_animation(clip.first)) continue;
				const double clip_length = get_animation_length(clip.first);
				if (clip_length <= 0.0) continue;
				const double from = blend_root_motion_position * clip_length;
				const double to = normalized_time * clip_length;
				Vector3 delta;
				if (normalized_time < blend_root_motion_position) {
					delta = sample(clip.first, clip_length) - sample(clip.first, from) + sample(clip.first, to) - sample(clip.first, 0.0);
				} else {
					delta = sample(clip.first, to) - sample(clip.first, from);
				}
				weighted_delta += delta * (real_t)weight;
				total_weight += weight;
			}
		}
		root_motion_delta = total_weight > 0.0 ? weighted_delta / (real_t)total_weight : Vector3();
		blend_root_motion_position = normalized_time;
		has_blend_root_motion_position = true;
	}
	for (const auto &clip : p_clips) {
		const double weight = std::isfinite(clip.second) ? std::max(0.0, (double)clip.second) : 0.0;
		if (weight <= 0.0 || !has_animation(clip.first)) continue;
		const double length = get_animation_length(clip.first);
		apply(clip.first, normalized_time * length);
		const Dictionary tracks = _get_animation(clip.first).get(Variant("tracks"), Variant(Dictionary())).as_dictionary();
		for (const auto &entry : tracks.map()) {
			const String track = entry.first.as_string();
			const size_t colon = track.rfind(':');
			if (colon == String::npos) continue;
			const String path = track.substr(0, colon);
			Node *node = (path.empty() || path == ".") ? get_parent() : (get_parent() ? get_parent()->get_node_or_null(path) : nullptr);
			if (!node) continue;
			const String property = track.substr(colon + 1);
			bool valid = false;
			const Variant value = node->get(property, &valid);
			if (!valid) continue;
			auto found = std::find_if(blended.begin(), blended.end(), [node, &property](const BlendedProperty &item) {
				return item.node == node && item.property == property;
			});
			if (found == blended.end()) {
				blended.push_back({node, property, value, weight});
			} else {
				const double combined = found->weight + weight;
				found->value = interpolate(found->value, value, (real_t)(weight / combined));
				found->weight = combined;
			}
		}
	}
	for (const BlendedProperty &property : blended) {
		if (property.node) property.node->set(property.property, property.value);
	}
}

void AnimationPlayer::queue(const String &p_name) {
	if (!playing) {
		play(p_name);
	} else {
		queued.push_back(p_name);
	}
}

bool AnimationPlayer::set_track_curve(const String &name, const String &track, const Array &rows) {
    if (!has_animation(name)) return false;
    if (rows.size()) {
        if (rows.size() < 2) return false;
        std::vector<mex::AnimationCurve::Key> keys;
        for (const Variant &row : rows.vec()) {
            const Array k = row.as_array();
            if (k.size() != 4) return false;
            keys.push_back({k[0].as_float(), (real_t)k[1].as_float(), (real_t)k[2].as_float(), (real_t)k[3].as_float()});
        }
        mex::AnimationCurve curve;
        if (!curve.set_keys(keys)) return false;
        const auto &sorted = curve.get_keys();
        if (sorted.front().time != 0 || sorted.front().value != 0 || sorted.back().time != 1 || sorted.back().value != 1) return false;
        // Les données sérialisées doivent déjà être ordonnées.
        for (size_t i = 1; i < keys.size(); ++i) if (keys[i-1].time >= keys[i].time) return false;
    }
    Dictionary animation = _get_animation(name);
    Dictionary curves = animation.get(Variant("curves"), Variant(Dictionary())).as_dictionary();
    if (rows.size()) curves[Variant(track)] = _deep_copy(Variant(rows));
    else curves.erase(Variant(track));
    animation[Variant("curves")] = Variant(curves);
    animations[Variant(name)] = Variant(animation);
    return true;
}

Array AnimationPlayer::get_track_curve(const String &name, const String &track) const {
    const Dictionary curves = _get_animation(name).get(Variant("curves"), Variant(Dictionary())).as_dictionary();
    return _deep_copy(curves.get(Variant(track), Variant(Array()))).as_array();
}

void AnimationPlayer::set_track_easing(const String &p_name, const String &p_track, int p_trans, int p_ease) {
	if (!has_animation(p_name)) {
		return;
	}
	Dictionary animation = _get_animation(p_name);
	Dictionary easing = animation.get(Variant("easing"), Variant(Dictionary())).as_dictionary();
	Dictionary curves = animation.get(Variant("curves"), Variant(Dictionary())).as_dictionary();
	curves.erase(Variant(p_track));
	animation[Variant("curves")] = Variant(curves);
	if (p_trans <= 0) {
		easing.erase(Variant(p_track)); // linéaire : rien à retenir
	} else {
		Array curve;
		curve.push_back(Variant((int64_t)p_trans));
		curve.push_back(Variant((int64_t)p_ease));
		easing[Variant(p_track)] = Variant(curve);
	}
	animation[Variant("easing")] = Variant(easing);
	animations[Variant(p_name)] = Variant(animation);
}

int AnimationPlayer::get_track_transition(const String &p_name, const String &p_track) const {
	const Dictionary easing = _get_animation(p_name).get(Variant("easing"), Variant(Dictionary())).as_dictionary();
	const Array curve = easing.get(Variant(p_track), Variant(Array())).as_array();
	return curve.size() >= 2 ? (int)curve[0].as_int() : 0;
}

int AnimationPlayer::get_track_ease(const String &p_name, const String &p_track) const {
	const Dictionary easing = _get_animation(p_name).get(Variant("easing"), Variant(Dictionary())).as_dictionary();
	const Array curve = easing.get(Variant(p_track), Variant(Array())).as_array();
	return curve.size() >= 2 ? (int)curve[1].as_int() : (int)Tween::EASE_IN_OUT;
}

void AnimationPlayer::play(const String &p_name, double p_blend) {
	const String name = p_name.empty() ? current : p_name;
	if (!has_animation(name)) {
		if (!name.empty()) {
			print_error("AnimationPlayer : animation inconnue '" + name + "'.");
		}
		return;
	}
	if (name != current || !playing) {
		if (name != current || position >= get_animation_length(name)) {
			position = 0;
		}
		// Fondu : les valeurs actuelles des propriétés animées servent de point de départ.
		blend_time = std::max(0.0, p_blend);
		blend_elapsed = 0;
		blend_from = Dictionary();
		if (blend_time > 0 && get_parent()) {
			const Dictionary tracks = _get_animation(name).get(Variant("tracks"), Variant(Dictionary())).as_dictionary();
			for (const auto &kv : tracks.map()) {
				const String track = kv.first.as_string();
				const size_t colon = track.rfind(':');
				if (colon == String::npos) {
					continue;
				}
				const String path = track.substr(0, colon);
				Node *node = (path.empty() || path == ".") ? get_parent() : get_parent()->get_node_or_null(path);
				bool valid = false;
				const Variant value = node ? node->get(track.substr(colon + 1), &valid) : Variant();
				if (valid) {
					blend_from[kv.first] = value;
				}
			}
		}
		current = name;
		playing = true;
		emit_signal("animation_started", current);
		apply(current, position);
	}
}

void AnimationPlayer::stop() {
	playing = false;
	position = 0;
}

void AnimationPlayer::seek(double p_time) {
	position = std::max(0.0, p_time);
	if (!current.empty()) {
		apply(current, position);
	}
}

void AnimationPlayer::_dispatch_method_tracks(const String &p_name, double p_from, double p_to) {
	if (p_to < p_from) return;
	Node *root = get_parent();
	if (!root) return;
	const Dictionary tracks = _get_animation(p_name).get(Variant("method_tracks"), Variant(Dictionary())).as_dictionary();
	for (const auto &entry : tracks.map()) {
		const String track = entry.first.as_string();
		const size_t colon = track.rfind(':');
		if (colon == String::npos) continue;
		const String path = track.substr(0, colon);
		const String method = track.substr(colon + 1);
		Node *node = (path.empty() || path == ".") ? root : root->get_node_or_null(path);
		if (!node || method.empty()) continue;
		const Array keys = entry.second.as_array();
		for (int i = 0; i + 1 < keys.size(); i += 2) {
			if (keys[i].as_float() <= p_from || keys[i].as_float() > p_to) continue;
			const Array args = keys[i + 1].as_array();
			std::vector<const Variant *> argv;
			argv.reserve((size_t)args.size());
			for (const Variant &arg : args.vec()) argv.push_back(&arg);
			CallError error;
			node->callp(method, argv.data(), (int)argv.size(), error);
		}
	}
}

void AnimationPlayer::advance(double p_delta) {
	root_motion_delta = Vector3();
	if (!playing || !has_animation(current)) {
		return;
	}
	const double length = get_animation_length(current);
	const double previous_position = position;
	auto sample_root_position = [&](double time) {
		if (root_motion_track.empty()) return Vector3();
		const Array keys = _get_track(current, root_motion_track, false);
		const size_t count = keys.size() / 2;
		if (count == 0) return Vector3();
		size_t next = 0;
		while (next < count && keys[next * 2].as_float() <= time) ++next;
		Variant value;
		if (next == 0) value = keys[1];
		else if (next >= count) value = keys[(count - 1) * 2 + 1];
		else {
			const double from = keys[(next - 1) * 2].as_float();
			const double to = keys[next * 2].as_float();
			real_t weight = to > from ? (real_t)((time - from) / (to - from)) : 0.0f;
			weight = evaluate_track_easing(_get_animation(current), Variant(root_motion_track), weight);
			value = interpolate(keys[(next - 1) * 2 + 1], keys[next * 2 + 1], weight);
		}
		return value.get_type() == Variant::VECTOR3 ? value.as_vector3() : Vector3();
	};
	const double raw_position = position + p_delta * speed_scale;
	position = raw_position;
	if (blend_time > 0) {
		blend_elapsed += std::abs(p_delta * speed_scale);
		if (blend_elapsed >= blend_time) {
			blend_time = 0;
		}
	}
	bool wrapped = false;
	if (position >= length) {
		if (get_animation_loop(current)) {
			wrapped = true;
			_dispatch_method_tracks(current, previous_position, length);
			position = std::fmod(position, length);
			_dispatch_method_tracks(current, 0.0, position);
		} else {
			position = length;
			_dispatch_method_tracks(current, previous_position, position);
			root_motion_delta = sample_root_position(position) - sample_root_position(previous_position);
			apply(current, position);
			playing = false;
			const ObjectID self_id = get_instance_id();
			emit_signal("animation_finished", current);
			if (ObjectDB::get_instance(self_id) && !playing && !queued.empty()) {
				const String next = queued.front();
				queued.erase(queued.begin());
				play(next);
			}
			return;
		}
	} else if (position < 0.0) {
		if (get_animation_loop(current)) {
			wrapped = true;
			position = std::fmod(position, length);
			if (position < 0.0) position += length;
		} else {
			position = 0.0;
		}
	}
	if (!root_motion_track.empty()) {
		if (get_animation_loop(current)) {
			const double cycles = std::floor(raw_position / length);
			const Vector3 cycle_delta = sample_root_position(length) - sample_root_position(0.0);
			root_motion_delta = sample_root_position(position) + cycle_delta * (real_t)cycles - sample_root_position(previous_position);
		} else {
			root_motion_delta = sample_root_position(position) - sample_root_position(previous_position);
		}
	}
	if (!wrapped && p_delta * speed_scale >= 0 && position >= previous_position) _dispatch_method_tracks(current, previous_position, position);
	apply(current, position);
}

void AnimationPlayer::track_insert_method_key(const String &p_name, const String &p_track, real_t p_time, const Array &p_arguments) {
	const size_t colon = p_track.rfind(':');
	if (!has_animation(p_name) || colon == String::npos || colon + 1 >= p_track.size() || !std::isfinite(p_time)) {
		print_error("AnimationPlayer : clé de méthode invalide.");
		return;
	}
	Dictionary animation = _get_animation(p_name);
	Dictionary method_tracks = animation.get(Variant("method_tracks"), Variant(Dictionary())).as_dictionary();
	Array keys = method_tracks.get(Variant(p_track), Variant(Array())).as_array();
	const double time = std::clamp((double)p_time, 0.0, (double)get_animation_length(p_name));
	for (int i = 0; i + 1 < keys.size(); i += 2) {
		if (std::fabs(keys[i].as_float() - time) < 0.0005) {
			keys[i + 1] = Variant(p_arguments);
			method_tracks[Variant(p_track)] = Variant(keys);
			animation[Variant("method_tracks")] = Variant(method_tracks);
			animations[Variant(p_name)] = Variant(animation);
			return;
		}
		if (keys[i].as_float() > time) {
			keys.insert(i, Variant(time));
			keys.insert(i + 1, Variant(p_arguments));
			method_tracks[Variant(p_track)] = Variant(keys);
			animation[Variant("method_tracks")] = Variant(method_tracks);
			animations[Variant(p_name)] = Variant(animation);
			return;
		}
	}
	keys.push_back(Variant(time));
	keys.push_back(Variant(p_arguments));
	method_tracks[Variant(p_track)] = Variant(keys);
	animation[Variant("method_tracks")] = Variant(method_tracks);
	animations[Variant(p_name)] = Variant(animation);
}

void AnimationPlayer::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			set_process_internal(!tree_driven && !get_tree()->is_edit_mode());
		} break;
		case NOTIFICATION_READY: {
			if (!get_tree()->is_edit_mode() && !autoplay.empty()) {
				play(autoplay);
			}
		} break;
		case NOTIFICATION_INTERNAL_PROCESS: {
			advance(get_process_delta_time());
		} break;
	}
}

void AnimationPlayer::set_tree_driven(bool p_driven) {
	tree_driven = p_driven;
	if (is_inside_tree()) set_process_internal(!tree_driven && !get_tree()->is_edit_mode());
}

void AnimationPlayer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_animations", "animations"), &AnimationPlayer::set_animations);
	ClassDB::bind_method(D_METHOD("get_animations"), &AnimationPlayer::get_animations);
	ClassDB::bind_method(D_METHOD("set_autoplay", "name"), &AnimationPlayer::set_autoplay);
	ClassDB::bind_method(D_METHOD("get_autoplay"), &AnimationPlayer::get_autoplay);
	ClassDB::bind_method(D_METHOD("set_speed_scale", "scale"), &AnimationPlayer::set_speed_scale);
	ClassDB::bind_method(D_METHOD("get_speed_scale"), &AnimationPlayer::get_speed_scale);
	ClassDB::bind_method(D_METHOD("add_animation", "name", "length", "loop"), &AnimationPlayer::add_animation, DEFVAL(1.0), DEFVAL(false));
	ClassDB::bind_method(D_METHOD("remove_animation", "name"), &AnimationPlayer::remove_animation);
	ClassDB::bind_method(D_METHOD("has_animation", "name"), &AnimationPlayer::has_animation);
	ClassDB::bind_method(D_METHOD("get_animation_list"), &AnimationPlayer::get_animation_list);
	ClassDB::bind_method(D_METHOD("get_animation_length", "name"), &AnimationPlayer::get_animation_length);
	ClassDB::bind_method(D_METHOD("track_insert_key", "name", "track", "time", "value"), &AnimationPlayer::track_insert_key);
	ClassDB::bind_method(D_METHOD("track_insert_method_key", "name", "track", "time", "arguments"), &AnimationPlayer::track_insert_method_key, DEFVAL(Array()));
	ClassDB::bind_method(D_METHOD("play", "name", "blend"), &AnimationPlayer::play, DEFVAL(String()), DEFVAL(0.0));
	ClassDB::bind_method(D_METHOD("queue", "name"), &AnimationPlayer::queue);
	ClassDB::bind_method(D_METHOD("advance", "delta"), &AnimationPlayer::advance);
	ClassDB::bind_method(D_METHOD("clear_queue"), &AnimationPlayer::clear_queue);
    ClassDB::bind_method(D_METHOD("set_animation_marker","name","marker","time"), &AnimationPlayer::set_animation_marker);
    ClassDB::bind_method(D_METHOD("remove_animation_marker","name","marker"), &AnimationPlayer::remove_animation_marker);
    ClassDB::bind_method(D_METHOD("get_animation_markers","name"), &AnimationPlayer::get_animation_markers);
	ClassDB::bind_method(D_METHOD("set_track_curve", "name", "track", "keys"), &AnimationPlayer::set_track_curve);
	ClassDB::bind_method(D_METHOD("get_track_curve", "name", "track"), &AnimationPlayer::get_track_curve);
	ClassDB::bind_method(D_METHOD("set_track_easing", "name", "track", "trans", "ease"), &AnimationPlayer::set_track_easing, DEFVAL((int)Tween::EASE_IN_OUT));
	ClassDB::bind_method(D_METHOD("get_track_transition", "name", "track"), &AnimationPlayer::get_track_transition);
	ClassDB::bind_method(D_METHOD("get_track_ease", "name", "track"), &AnimationPlayer::get_track_ease);
	ClassDB::bind_method(D_METHOD("set_root_motion_track", "track"), &AnimationPlayer::set_root_motion_track);
	ClassDB::bind_method(D_METHOD("get_root_motion_track"), &AnimationPlayer::get_root_motion_track);
	ClassDB::bind_method(D_METHOD("get_root_motion_delta"), &AnimationPlayer::get_root_motion_delta);
	ClassDB::bind_method(D_METHOD("consume_root_motion_delta"), &AnimationPlayer::consume_root_motion_delta);
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "root_motion_track"), "set_root_motion_track", "get_root_motion_track");
	ClassDB::bind_method(D_METHOD("stop"), &AnimationPlayer::stop);
	ClassDB::bind_method(D_METHOD("pause"), &AnimationPlayer::pause);
	ClassDB::bind_method(D_METHOD("is_playing"), &AnimationPlayer::is_playing);
	ClassDB::bind_method(D_METHOD("get_current_animation"), &AnimationPlayer::get_current_animation);
	ClassDB::bind_method(D_METHOD("get_current_animation_position"), &AnimationPlayer::get_current_animation_position);
	ClassDB::bind_method(D_METHOD("seek", "time"), &AnimationPlayer::seek);

	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "animations", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_NO_EDITOR), "set_animations", "get_animations");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "autoplay"), "set_autoplay", "get_autoplay");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "speed_scale", PROPERTY_HINT_RANGE, "0,8,0.05"), "set_speed_scale", "get_speed_scale");

	ADD_SIGNAL(MethodInfo("animation_started", PropertyInfo(Variant::STRING, "name")));
	ADD_SIGNAL(MethodInfo("animation_finished", PropertyInfo(Variant::STRING, "name")));
}
