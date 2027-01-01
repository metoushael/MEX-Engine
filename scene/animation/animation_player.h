// AnimationPlayer : anime dans le temps des propriétés de nœuds à l'aide d'images clés.
//
// Les animations sont stockées dans un dictionnaire :
//   nom -> { "length": secondes, "loop": bool,
//            "tracks": { "Chemin/Du/Noeud:propriete": [t0, v0, t1, v1, ...] } }
// Les chemins sont relatifs au parent de l'AnimationPlayer (« . » désigne ce parent).
// Les nombres, Vector2 et Color sont interpolés linéairement ; les autres valeurs changent
// à l'instant de la clé.
#pragma once

#include "scene/main/node.h"

#include <utility>
#include <vector>

class AnimationPlayer : public Node {
	GDCLASS(AnimationPlayer, Node)

	Dictionary animations;
	String autoplay;
	real_t speed_scale = 1.0f;
	String current;
	double position = 0;
	bool playing = false;
	// Fondu : au lancement, les valeurs en cours sont retenues puis mélangées à la nouvelle animation.
	double blend_time = 0;
	double blend_elapsed = 0;
	Dictionary blend_from; // piste -> valeur au moment du lancement
	std::vector<String> queued;
	bool tree_driven = false;
	String root_motion_track;
	Vector3 root_motion_delta;
	double blend_root_motion_position = 0.0;
	bool has_blend_root_motion_position = false;

	static Variant _deep_copy(const Variant &p_value);
	void _dispatch_method_tracks(const String &p_name, double p_from, double p_to);
	void set_tree_driven(bool p_driven);
	void reset_blend_root_motion() { has_blend_root_motion_position = false; }
	friend class AnimationTree;
	Dictionary _get_animation(const String &p_name) const;
	Array _get_track(const String &p_name, const String &p_track, bool p_create);

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
    enum class KeyEdit { Move, Copy, Delete };
    // Selection maps track names to arrays of key times. Rejects collisions atomically.
    bool edit_keys(const String &animation,const Dictionary &selection,real_t offset,KeyEdit operation);
	void set_animations(const Dictionary &p_animations);
	Dictionary get_animations() const { return animations; }
	void set_autoplay(const String &p_name) { autoplay = p_name; }
	String get_autoplay() const { return autoplay; }
	void set_speed_scale(real_t p_scale) { speed_scale = p_scale; }
	real_t get_speed_scale() const { return speed_scale; }

	// Édition (éditeur et scripts).
	void add_animation(const String &p_name, real_t p_length, bool p_loop);
	void remove_animation(const String &p_name);
	bool has_animation(const String &p_name) const { return animations.has(Variant(p_name)); }
	Array get_animation_list() const { return animations.keys(); }
    bool set_animation_marker(const String &name,const String &marker,real_t time);
    bool remove_animation_marker(const String &name,const String &marker);
    Dictionary get_animation_markers(const String &name) const;
	void set_animation_length(const String &p_name, real_t p_length);
	real_t get_animation_length(const String &p_name) const;
	void set_animation_loop(const String &p_name, bool p_loop);
	bool get_animation_loop(const String &p_name) const;
	Array get_track_list(const String &p_name) const;
	void track_insert_key(const String &p_name, const String &p_track, real_t p_time, const Variant &p_value);
	void track_remove_key(const String &p_name, const String &p_track, int p_index);
	void remove_track(const String &p_name, const String &p_track);
	int track_get_key_count(const String &p_name, const String &p_track) const;
	real_t track_get_key_time(const String &p_name, const String &p_track, int p_index) const;
	Variant track_get_key_value(const String &p_name, const String &p_track, int p_index) const;

	// Lecture.
	void play(const String &p_name = "", double p_blend = 0.0);
	// Lance l'animation quand celle en cours se termine.
	void queue(const String &p_name);
	void clear_queue() { queued.clear(); }
	// Courbe d'accélération entre les clés d'une piste (types et sens de Tween).
	void set_track_easing(const String &p_name, const String &p_track, int p_trans, int p_ease);
	// Clés normalisées [temps, valeur, tangente entrante, tangente sortante]. Tableau vide : désactive la courbe.
	bool set_track_curve(const String &p_name, const String &p_track, const Array &p_keys);
	Array get_track_curve(const String &p_name, const String &p_track) const;
	int get_track_transition(const String &p_name, const String &p_track) const;
	int get_track_ease(const String &p_name, const String &p_track) const;
	void stop();
	void pause() { playing = false; }
	bool is_playing() const { return playing; }
	String get_current_animation() const { return current; }
	double get_current_animation_position() const { return position; }
	void seek(double p_time);
	// Applique l'animation à l'instant donné sans changer l'état de lecture.
	void apply(const String &p_name, double p_time);
	// Évalue plusieurs clips à la même progression normalisée et mélange leurs pistes de propriétés.
	void apply_blend(const std::vector<std::pair<String, real_t>> &p_clips, real_t p_normalized_time);
	void advance(double p_delta);
	// Piste événementielle : le nom de piste suit le format Chemin:méthode.
	void track_insert_method_key(const String &p_name, const String &p_track, real_t p_time, const Array &p_arguments = Array());
	// Expose le déplacement extrait de la piste choisie pendant la dernière advance().
	void set_root_motion_track(const String &p_track) { root_motion_track = p_track; root_motion_delta = Vector3(); has_blend_root_motion_position = false; }
	String get_root_motion_track() const { return root_motion_track; }
	Vector3 get_root_motion_delta() const { return root_motion_delta; }
	Vector3 consume_root_motion_delta() { Vector3 d=root_motion_delta; root_motion_delta=Vector3(); return d; }

	static Variant interpolate(const Variant &p_a, const Variant &p_b, real_t p_t);
};
