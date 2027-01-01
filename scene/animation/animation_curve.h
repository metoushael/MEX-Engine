#pragma once
#include "core/math/math_defs.h"
#include <vector>
namespace mex {
class AnimationCurve {
public:
    struct Key { double time=0; real_t value=0, in_tangent=0, out_tangent=0; };
    enum class Interpolation { Step, Linear, Cubic };
    bool set_keys(std::vector<Key> keys);
    const std::vector<Key> &get_keys() const { return keys; }
    void set_interpolation(Interpolation m) { mode=m; }
    real_t sample(double time) const;
private:
    std::vector<Key> keys;
    Interpolation mode=Interpolation::Cubic;
};
}
