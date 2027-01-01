#include "scene/animation/animation_pose.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace mex {
bool AnimationMixer::mix(const AnimationPose &base, const AnimationPose &reference,
        const std::vector<AnimationPoseLayer> &layers, AnimationPose &result) {
    const size_t count = base.bones.size();
    if (reference.bones.size() != count) return false;
    for (const auto &layer : layers) {
        if (layer.pose.bones.size() != count || (!layer.mask.empty() && layer.mask.size() != count) ||
                !std::isfinite(layer.weight)) return false;
        for (real_t m : layer.mask) if (!std::isfinite(m)) return false;
    }
    AnimationPose output = base;
    for (const auto &layer : layers) for (size_t i = 0; i < count; ++i) {
        const real_t w = std::clamp(layer.weight, (real_t)0, (real_t)1) *
                (layer.mask.empty() ? (real_t)1 : std::clamp(layer.mask[i], (real_t)0, (real_t)1));
        if (w == 0) continue;
        auto &dst = output.bones[i];
        const auto &src = layer.pose.bones[i], &ref = reference.bones[i];
        if (layer.mode == AnimationLayerMode::Override) {
            dst.position = dst.position.lerp(src.position, w);
            dst.rotation = dst.rotation.slerp(src.rotation, w).normalized();
            dst.scale = dst.scale.lerp(src.scale, w);
        } else {
            dst.position += (src.position-ref.position)*w;
            dst.rotation = (dst.rotation * Quaternion().slerp((ref.rotation.inverse()*src.rotation).normalized(),w)).normalized();
            Vector3 ratio(ref.scale.x != 0 ? src.scale.x/ref.scale.x : 1,
                    ref.scale.y != 0 ? src.scale.y/ref.scale.y : 1,
                    ref.scale.z != 0 ? src.scale.z/ref.scale.z : 1);
            dst.scale = dst.scale * Vector3(1,1,1).lerp(ratio,w);
        }
    }
    result = std::move(output);
    return true;
}
}
