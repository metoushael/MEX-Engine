#include "scene/animation/animation_physics_bridge.h"
#include "scene/animation/animation_player.h"
#include "scene/3d/physics_body_3d.h"
namespace mex {
Vector3 AnimationPhysicsBridge::consume_root_motion(AnimationPlayer &player, CharacterBody3D &body, const Basis &clip_to_world) {
    return body.move_root_motion(clip_to_world.xform(player.consume_root_motion_delta()));
}
}
