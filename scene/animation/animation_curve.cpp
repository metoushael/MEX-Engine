#include "scene/animation/animation_curve.h"
#include <algorithm>
#include <cmath>
#include <utility>
namespace mex {
bool AnimationCurve::set_keys(std::vector<Key> p_keys) {
    for (const auto &k : p_keys)
        if (!std::isfinite(k.time) || !std::isfinite(k.value) || !std::isfinite(k.in_tangent) || !std::isfinite(k.out_tangent)) return false;
    std::sort(p_keys.begin(),p_keys.end(),[](const Key &a,const Key &b){return a.time<b.time;});
    for (size_t i=1;i<p_keys.size();++i) if (p_keys[i-1].time==p_keys[i].time) return false;
    keys=std::move(p_keys); return true;
}
real_t AnimationCurve::sample(double t) const {
    if (keys.empty() || !std::isfinite(t)) return 0;
    if (t<=keys.front().time) return keys.front().value;
    if (t>=keys.back().time) return keys.back().value;
    auto it=std::upper_bound(keys.begin(),keys.end(),t,[](double v,const Key &k){return v<k.time;});
    const auto &a=*(it-1), &b=*it;
    const real_t dt=(real_t)(b.time-a.time), u=(real_t)((t-a.time)/(b.time-a.time));
    if (mode==Interpolation::Step) return a.value;
    if (mode==Interpolation::Linear) return a.value+(b.value-a.value)*u;
    const real_t u2=u*u,u3=u2*u;
    return (2*u3-3*u2+1)*a.value+(u3-2*u2+u)*dt*a.out_tangent+
        (-2*u3+3*u2)*b.value+(u3-u2)*dt*b.in_tangent;
}
}
