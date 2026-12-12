#pragma once
#include <algorithm>
#include <cmath>
namespace mex {
class PhysicsMaterial {
public:
    float friction = 0.5f;
    float bounce = 0.0f;
    bool set_friction(float v) { if(!std::isfinite(v)||v<0)return false;friction=v;return true; }
    bool set_bounce(float v) { if(!std::isfinite(v)||v<0||v>1)return false;bounce=v;return true; }
    static float combine_friction(const PhysicsMaterial &a,const PhysicsMaterial &b) { return std::sqrt(a.friction*b.friction); }
    static float combine_bounce(const PhysicsMaterial &a,const PhysicsMaterial &b) { return std::max(a.bounce,b.bounce); }
};
} // namespace mex
