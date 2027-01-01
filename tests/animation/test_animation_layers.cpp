#include "scene/animation/animation_pose.h"
#include <cassert>
#include <cmath>
#include <limits>
int main() {
    mex::AnimationPose base,ref,result;
    base.bones.resize(2);ref=base;
    mex::AnimationPoseLayer l;l.pose=base;l.pose.bones[0].position=Vector3(4,0,0);
    l.weight=.5f;l.mask={1,0};
    assert(mex::AnimationMixer::mix(base,ref,{l},result));
    assert(std::abs(result.bones[0].position.x-2)<1e-5f);
    assert(result.bones[1].position.length_squared()==0);
    l.mode=mex::AnimationLayerMode::Additive;base.bones[0].position=Vector3(3,0,0);
    assert(mex::AnimationMixer::mix(base,ref,{l},result));
    assert(result.bones[0].position.x==5);
    l.mask={1};assert(!mex::AnimationMixer::mix(base,ref,{l},result));
    l.mask.clear();l.weight=std::numeric_limits<float>::quiet_NaN();
    assert(!mex::AnimationMixer::mix(base,ref,{l},result));
}
