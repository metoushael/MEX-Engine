#include "animation_state_machine.h"
#include <algorithm>
#include <cmath>

namespace mex {
bool AnimationStateMachine::add_state(std::string name) {
    if (name.empty() || has_state(name)) return false;
    states.push_back(std::move(name));
    if (initial.empty()) initial = current = states.back();
    return true;
}
bool AnimationStateMachine::remove_state(const std::string &name) {
    auto it = std::find(states.begin(), states.end(), name);
    if (it == states.end()) return false;
    states.erase(it);
    std::erase_if(transitions, [&](const auto &t) { return t.from == name || t.to == name; });
    if (initial == name) initial = states.empty() ? std::string{} : states.front();
    if (current == name) { current = initial; previous.clear(); fade_remaining = 0; }
    return true;
}
bool AnimationStateMachine::add_transition(AnimationTransition t) {
    if (!has_state(t.from) || !has_state(t.to) || t.from == t.to || t.parameter.empty() || !std::isfinite(t.threshold) || !std::isfinite(t.cross_fade) || t.cross_fade < 0) return false;
    transitions.push_back(std::move(t)); return true;
}
bool AnimationStateMachine::remove_transition(const std::string &from, const std::string &to, const std::string &parameter) {
    auto it = std::find_if(transitions.begin(), transitions.end(), [&](const AnimationTransition &t) {
        return t.from == from && t.to == to && t.parameter == parameter;
    });
    if (it == transitions.end()) return false;
    transitions.erase(it);
    return true;
}
bool AnimationStateMachine::set_initial_state(const std::string &name) {
    if (!has_state(name)) return false;
    initial = current = name; previous.clear(); fade_remaining = 0; return true;
}
bool AnimationStateMachine::force_state(const std::string &name) {
    if (!has_state(name)) return false;
    current = name; previous.clear(); fade_remaining = 0; return true;
}
bool AnimationStateMachine::set_parameter(const std::string &name, float value) {
    if (name.empty() || !std::isfinite(value)) return false;
    parameters[name] = value; return true;
}
bool AnimationStateMachine::has_state(const std::string &name) const { return std::find(states.begin(), states.end(), name) != states.end(); }
bool AnimationStateMachine::update(float delta) {
    if (std::isfinite(delta) && delta > 0) fade_remaining = std::max(0.0f, fade_remaining - delta);
    for (const auto &t : transitions) {
        if (t.from != current) continue;
        auto p = parameters.find(t.parameter); if (p == parameters.end()) continue;
        const bool triggered = t.greater_equal ? p->second >= t.threshold : p->second <= t.threshold;
        if (triggered) { previous = current; current = t.to; fade_remaining = t.cross_fade; return true; }
    }
    return false;
}
void AnimationStateMachine::reset() { previous.clear(); fade_remaining = 0; current = initial; }
bool AnimationBlendSpace1D::add_sample(float position, std::string animation) {
    if (!std::isfinite(position) || animation.empty()) return false;
    if (std::any_of(samples.begin(), samples.end(), [&](const auto &s) { return s.animation == animation || std::abs(s.position-position) < 1e-6f; })) return false;
    samples.push_back({position, std::move(animation)});
    std::sort(samples.begin(), samples.end(), [](const auto &a, const auto &b) { return a.position < b.position; }); return true;
}
bool AnimationBlendSpace1D::remove_sample(const std::string &animation) {
    auto it = std::find_if(samples.begin(), samples.end(), [&](const BlendSample1D &sample) { return sample.animation == animation; });
    if (it == samples.end()) return false;
    samples.erase(it);
    return true;
}
std::vector<BlendWeight1D> AnimationBlendSpace1D::evaluate(float p) const {
    if (samples.empty() || !std::isfinite(p)) return {};
    if (p <= samples.front().position) return {{samples.front().animation, 1.0f}};
    if (p >= samples.back().position) return {{samples.back().animation, 1.0f}};
    for (size_t i=1; i<samples.size(); ++i) if (p <= samples[i].position) {
        const auto &a=samples[i-1], &b=samples[i]; const float t=(p-a.position)/(b.position-a.position);
        if (t <= 0) return {{a.animation, 1.0f}};
        if (t >= 1) return {{b.animation, 1.0f}};
        return {{a.animation,1-t},{b.animation,t}};
    }
    return {};
}

bool AnimationBlendSpace2D::add_sample(float x, float y, std::string animation) {
    if (!std::isfinite(x) || !std::isfinite(y) || animation.empty()) return false;
    if (std::any_of(samples.begin(), samples.end(), [&](const auto &sample) {
        return sample.animation == animation || (std::abs(sample.x - x) < 1e-6f && std::abs(sample.y - y) < 1e-6f);
    })) return false;
    samples.push_back({x, y, std::move(animation)});
    return true;
}

bool AnimationBlendSpace2D::remove_sample(const std::string &animation) {
    auto it = std::find_if(samples.begin(), samples.end(), [&](const BlendSample2D &sample) { return sample.animation == animation; });
    if (it == samples.end()) return false;
    samples.erase(it);
    return true;
}

std::vector<BlendWeight2D> AnimationBlendSpace2D::evaluate(float x, float y) const {
    if (samples.empty() || !std::isfinite(x) || !std::isfinite(y)) return {};
    std::vector<BlendWeight2D> result;
    result.reserve(samples.size());
    double total = 0.0;
    for (const auto &sample : samples) {
        const double dx = static_cast<double>(x) - sample.x;
        const double dy = static_cast<double>(y) - sample.y;
        const double distance_squared = dx * dx + dy * dy;
        if (distance_squared < 1e-12) return {{sample.animation, 1.0f}};
        const double weight = 1.0 / distance_squared;
        total += weight;
        result.push_back({sample.animation, static_cast<float>(weight)});
    }
    if (!(total > 0.0) || !std::isfinite(total)) return {};
    for (auto &weight : result) weight.weight = static_cast<float>(weight.weight / total);
    return result;
}
} // namespace mex
