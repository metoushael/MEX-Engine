#pragma once
#include "core/math/quaternion.h"
#include <vector>

namespace mex {
struct AnimationBonePose {
    Vector3 position;
    Quaternion rotation;
    Vector3 scale = Vector3(1, 1, 1);
};
struct AnimationPose { std::vector<AnimationBonePose> bones; };
enum class AnimationLayerMode { Override, Additive };
struct AnimationPoseLayer {
    AnimationPose pose;
    std::vector<real_t> mask;
    real_t weight = 1;
    AnimationLayerMode mode = AnimationLayerMode::Override;
};
class AnimationMixer {
public:
    // Les couches sont appliquées dans l'ordre. Un masque vide couvre tous les os.
    static bool mix(const AnimationPose &base, const AnimationPose &reference,
            const std::vector<AnimationPoseLayer> &layers, AnimationPose &result);
};
}
