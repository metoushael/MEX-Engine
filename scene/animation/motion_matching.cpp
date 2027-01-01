#include "scene/animation/motion_matching.h"
#include <cmath>
#include <limits>
#include <utility>
namespace mex {
bool MotionDatabase::add(Frame f) {
    if(f.clip.empty()||!std::isfinite(f.time)||f.time<0||f.features.empty()) return false;
    if(!frames.empty() && (f.features.size()!=dimensions || f.pose.bones.size()!=frames.front().pose.bones.size())) return false;
    for(real_t v:f.features) if(!std::isfinite(v)) return false;
    dimensions=f.features.size();frames.push_back(std::move(f));return true;
}
int MotionDatabase::nearest(const std::vector<real_t> &q,const std::vector<real_t> &w,
        const std::string &clip,double time,double exclusion) const {
    if(q.size()!=dimensions||(!w.empty()&&w.size()!=dimensions)||!std::isfinite(time)||!std::isfinite(exclusion)) return -1;
    for(real_t v:q) if(!std::isfinite(v)) return -1;
    for(real_t v:w) if(!std::isfinite(v)||v<0) return -1;
    double best=std::numeric_limits<double>::infinity();int found=-1;
    for(size_t i=0;i<frames.size();++i) {
        const auto &f=frames[i];
        if(exclusion>0&&f.clip==clip&&std::abs(f.time-time)<exclusion) continue;
        double cost=0;
        for(size_t j=0;j<dimensions;++j) {
            double d=(double)q[j]-f.features[j];cost+=d*d*(w.empty()?1:w[j]);
        }
        if(cost<best) {best=cost;found=(int)i;}
    }
    return found;
}
void AnimationSyncClock::seek(double phase) {
    if(std::isfinite(phase)) value=phase-std::floor(phase);
}
void AnimationSyncClock::advance(double delta,double period) {
    if(std::isfinite(delta)&&std::isfinite(period)&&period>0) seek(value+delta/period);
}
double AnimationSyncClock::clip_time(double length) const {
    return std::isfinite(length)&&length>0?value*length:0;
}
}
