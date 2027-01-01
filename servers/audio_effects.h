// Effets audio : ressources posées sur un bus de l'AudioServer (AudioServer.add_bus_effect).
// Chaque effet traite le signal stéréo du bus, bloc par bloc, dans le fil audio.
#pragma once

#include "core/io/resource.h"
#include <algorithm>

class AudioEffect : public Resource {
	GDCLASS(AudioEffect, Resource)

protected:
	static void _bind_methods() {}

public:
	// État propre à un bus (mémoire des filtres, lignes à retard).
	struct State {
		std::vector<float> buffer;
		size_t position = 0;
		float memory[16] = { 0 };
		bool ready = false;
	};
	// p_frames : tableau stéréo entrelacé de p_count images, modifié sur place.
	virtual void process(State &p_state, float *p_frames, size_t p_count, int p_mix_rate) const = 0;
};

// Gain fixe, en décibels.
class AudioEffectAmplify : public AudioEffect {
	GDCLASS(AudioEffectAmplify, AudioEffect)
	float volume_db = 0.0f;

protected:
	static void _bind_methods();

public:
	void set_volume_db(float p_db) { volume_db = p_db; }
	float get_volume_db() const { return volume_db; }
	virtual void process(State &p_state, float *p_frames, size_t p_count, int p_mix_rate) const override;
};

// Filtres passe-bas (son étouffé : sous l'eau, derrière un mur) et passe-haut (son de radio).
class AudioEffectFilter : public AudioEffect {
	GDCLASS(AudioEffectFilter, AudioEffect)

protected:
	float cutoff_hz = 2000.0f;
	float resonance = 0.5f;
	bool high_pass = false;
	static void _bind_methods();

public:
	void set_cutoff(float p_hz) { cutoff_hz = p_hz; }
	float get_cutoff() const { return cutoff_hz; }
	void set_resonance(float p_resonance) { resonance = p_resonance; }
	float get_resonance() const { return resonance; }
	virtual void process(State &p_state, float *p_frames, size_t p_count, int p_mix_rate) const override;
};

class AudioEffectLowPassFilter : public AudioEffectFilter {
	GDCLASS(AudioEffectLowPassFilter, AudioEffectFilter)

protected:
	static void _bind_methods() {}
};

class AudioEffectHighPassFilter : public AudioEffectFilter {
	GDCLASS(AudioEffectHighPassFilter, AudioEffectFilter)

protected:
	static void _bind_methods() {}

public:
	AudioEffectHighPassFilter() { high_pass = true; }
};

// Écho : le signal est répété après un délai, de plus en plus faible.
class AudioEffectDelay : public AudioEffect {
	GDCLASS(AudioEffectDelay, AudioEffect)
	float delay_ms = 250.0f;
	float feedback = 0.4f;
	float dry = 1.0f;
	float wet = 0.5f;

protected:
	static void _bind_methods();

public:
	void set_delay_ms(float p_ms) { delay_ms = p_ms; }
	float get_delay_ms() const { return delay_ms; }
	void set_feedback(float p_feedback) { feedback = p_feedback; }
	float get_feedback() const { return feedback; }
	void set_dry(float p_dry) { dry = p_dry; }
	float get_dry() const { return dry; }
	void set_wet(float p_wet) { wet = p_wet; }
	float get_wet() const { return wet; }
	virtual void process(State &p_state, float *p_frames, size_t p_count, int p_mix_rate) const override;
};

// Réverbération (salle, grotte) : quatre filtres en peigne et deux passe-tout par canal.
class AudioEffectReverb : public AudioEffect {
	GDCLASS(AudioEffectReverb, AudioEffect)
	float room_size = 0.8f;
	float damping = 0.5f;
	float dry = 1.0f;
	float wet = 0.5f;

protected:
	static void _bind_methods();

public:
	void set_room_size(float p_size) { room_size = p_size; }
	float get_room_size() const { return room_size; }
	void set_damping(float p_damping) { damping = p_damping; }
	float get_damping() const { return damping; }
	void set_dry(float p_dry) { dry = p_dry; }
	float get_dry() const { return dry; }
	void set_wet(float p_wet) { wet = p_wet; }
	float get_wet() const { return wet; }
	virtual void process(State &p_state, float *p_frames, size_t p_count, int p_mix_rate) const override;
};

// Saturation douce.
class AudioEffectDistortion : public AudioEffect {
	GDCLASS(AudioEffectDistortion, AudioEffect)
	float drive = 0.5f;
	float post_gain_db = 0.0f;

protected:
	static void _bind_methods();

public:
	void set_drive(float p_drive) { drive = p_drive; }
	float get_drive() const { return drive; }
	void set_post_gain(float p_db) { post_gain_db = p_db; }
	float get_post_gain() const { return post_gain_db; }
	virtual void process(State &p_state, float *p_frames, size_t p_count, int p_mix_rate) const override;
};

// Limiteur : empêche le signal de dépasser un plafond (évite la saturation du mixage).
class AudioEffectLimiter : public AudioEffect {
	GDCLASS(AudioEffectLimiter, AudioEffect)
	float ceiling_db = -0.3f;
	float release_ms = 100.0f;

protected:
	static void _bind_methods();

public:
	void set_ceiling_db(float p_db) { ceiling_db = p_db; }
	float get_ceiling_db() const { return ceiling_db; }
	void set_release_ms(float p_ms) { release_ms = p_ms; }
	float get_release_ms() const { return release_ms; }
	virtual void process(State &p_state, float *p_frames, size_t p_count, int p_mix_rate) const override;
};

class AudioEffectCompressor : public AudioEffect {
    GDCLASS(AudioEffectCompressor, AudioEffect)
    float threshold=-18, ratio=4, attack=10, release=100, makeup=0;
protected:
    static void _bind_methods();
public:
    void set_threshold(float v) { threshold=v; } float get_threshold() const { return threshold; }
    void set_ratio(float v) { ratio=v; } float get_ratio() const { return ratio; }
    void set_attack(float v) { attack=v; } float get_attack() const { return attack; }
    void set_release(float v) { release=v; } float get_release() const { return release; }
    void set_makeup(float v) { makeup=v; } float get_makeup() const { return makeup; }
    void process(State &,float *,size_t,int) const override;
};
class AudioEffectNoiseGate : public AudioEffect {
    GDCLASS(AudioEffectNoiseGate, AudioEffect)
    float threshold=-45, attack=3, release=100;
protected:
    static void _bind_methods();
public:
    void set_threshold(float v) { threshold=v; } float get_threshold() const { return threshold; }
    void set_attack(float v) { attack=v; } float get_attack() const { return attack; }
    void set_release(float v) { release=v; } float get_release() const { return release; }
    void process(State &,float *,size_t,int) const override;
};
// Three complementary bands split by one-pole filters.
class AudioEffectEQ3 : public AudioEffect {
    GDCLASS(AudioEffectEQ3, AudioEffect)
    float low=0, mid=0, high=0;
protected:
    static void _bind_methods();
public:
    void set_low(float v) { low=v; } float get_low() const { return low; }
    void set_mid(float v) { mid=v; } float get_mid() const { return mid; }
    void set_high(float v) { high=v; } float get_high() const { return high; }
    void process(State &,float *,size_t,int) const override;
};
class AudioEffectModulation : public AudioEffect {
    GDCLASS(AudioEffectModulation, AudioEffect)
    int mode=0;
    float rate=.8f, depth=.5f, wet=.5f;
protected:
    static void _bind_methods();
public:
    void set_mode(int v) { mode=std::clamp(v,0,2); } int get_mode() const { return mode; }
    void set_rate(float v) { rate=v; } float get_rate() const { return rate; }
    void set_depth(float v) { depth=v; } float get_depth() const { return depth; }
    void set_wet(float v) { wet=v; } float get_wet() const { return wet; }
    void process(State &,float *,size_t,int) const override;
};
class AudioEffectStereoWidth : public AudioEffect {
    GDCLASS(AudioEffectStereoWidth, AudioEffect)
    float width=1;
protected:
    static void _bind_methods();
public:
    void set_width(float v) { width=v; } float get_width() const { return width; }
    void process(State &,float *,size_t,int) const override;
};
class AudioEffectMultiband : public AudioEffect {
    GDCLASS(AudioEffectMultiband, AudioEffect)
    float threshold=-18, ratio=3;
protected:
    static void _bind_methods();
public:
    void set_threshold(float v) { threshold=v; } float get_threshold() const { return threshold; }
    void set_ratio(float v) { ratio=v; } float get_ratio() const { return ratio; }
    void process(State &,float *,size_t,int) const override;
};
