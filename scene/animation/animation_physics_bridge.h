#pragma once
#include "core/math/basis.h"
class AnimationPlayer;
class CharacterBody3D;
namespace mex {
class AnimationPhysicsBridge {
public:
    // Appeler une fois au pas physique après advance. Base du repère du clip vers le monde.
    static Vector3 consume_root_motion(AnimationPlayer &player, CharacterBody3D &body, const Basis &clip_to_world);
};
}
