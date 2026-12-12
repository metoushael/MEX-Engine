#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace mex {

struct AnimationTransition {
    std::string from;
    std::string to;
    std::string parameter;
    float threshold = 0.0f;
    bool greater_equal = true;
    float cross_fade = 0.0f;
};

class AnimationStateMachine {
public:
    bool add_state(std::string name);
    bool remove_state(const std::string &name);
    bool add_transition(AnimationTransition transition);
    bool set_initial_state(const std::string &name);
    bool set_parameter(const std::string &name, float value);
    bool has_state(const std::string &name) const;
    const std::string &current_state() const { return current; }
    const std::string &previous_state() const { return previous; }
    float cross_fade_remaining() const { return fade_remaining; }
    bool update(float delta);
    void reset();
private:
    std::vector<std::string> states;
    std::vector<AnimationTransition> transitions;
    std::unordered_map<std::string, float> parameters;
    std::string current, previous;
    float fade_remaining = 0.0f;
};

struct BlendSample1D { float position = 0.0f; std::string animation; };
struct BlendWeight1D { std::string animation; float weight = 0.0f; };
struct BlendSample2D { float x = 0.0f; float y = 0.0f; std::string animation; };
struct BlendWeight2D { std::string animation; float weight = 0.0f; };
class AnimationBlendSpace1D {
public:
    bool add_sample(float position, std::string animation);
    void clear() { samples.clear(); }
    std::vector<BlendWeight1D> evaluate(float position) const;
private:
    std::vector<BlendSample1D> samples;
};

// Bilinear blend space over a rectangular grid. Samples must occupy unique cells;
// evaluation clamps to the edge and emits only non-zero, normalized weights.
class AnimationBlendSpace2D {
public:
    bool add_sample(float x, float y, std::string animation);
    void clear() { samples.clear(); }
    std::vector<BlendWeight2D> evaluate(float x, float y) const;
private:
    std::vector<BlendSample2D> samples;
};

} // namespace mex
