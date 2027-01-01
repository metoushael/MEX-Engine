#pragma once
#include "scene/animation/animation_pose.h"
#include <array>
#include <cstdint>
namespace mex {
// Quantification des translations et échelles par intervalle d'os et des quaternions sur 16 bits.
class CompressedPoseSequence {
public:
    bool encode(const std::vector<AnimationPose> &frames);
    bool sample(double frame,AnimationPose &out) const;
    size_t frame_count() const { return data.size(); }
private:
    struct Range { Vector3 pmin,pmax,smin,smax; };
    struct Bone { std::array<uint16_t,6> ps; std::array<int16_t,4> q; };
    std::vector<Range> ranges;
    std::vector<std::vector<Bone>> data;
};
}
