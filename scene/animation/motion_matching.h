#pragma once
#include "scene/animation/animation_pose.h"
#include <string>
#include <vector>

namespace mex {
class MotionDatabase {
public:
    struct Frame {
        std::string clip;
        double time=0;
        std::vector<real_t> features;
        AnimationPose pose;
    };
    // Toutes les caractéristiques utilisent le même ordre et la même dimension.
    bool add(Frame frame);
    void clear() { frames.clear(); dimensions=0; }
    // exclude_clip et exclusion_seconds évitent une sélection trop proche du temps courant.
    int nearest(const std::vector<real_t> &query,const std::vector<real_t> &weights,
        const std::string &exclude_clip={},double current_time=0,double exclusion_seconds=0) const;
    const Frame *get(size_t index) const { return index<frames.size()?&frames[index]:nullptr; }
private:
    size_t dimensions=0;
    std::vector<Frame> frames;
};
class AnimationSyncClock {
public:
    // Phase normalisée commune à plusieurs clips de durées différentes.
    void advance(double delta,double period);
    void seek(double phase);
    double phase() const { return value; }
    double clip_time(double length) const;
private:
    double value=0;
};
}
