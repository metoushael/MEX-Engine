#include "scene/animation/animation_compression.h"
#include <cassert>
#include <cmath>
int main() {
    mex::AnimationPose a,b,out;a.bones.resize(1);b=a;b.bones[0].position=Vector3(2,4,6);
    b.bones[0].rotation=Quaternion(Vector3(0,1,0),1.0f);
    mex::CompressedPoseSequence seq;assert(seq.encode({a,b}));assert(seq.sample(.5,out));
    assert((out.bones[0].position-Vector3(1,2,3)).length()<.001f);
    assert(std::abs(out.bones[0].rotation.length()-1)<1e-5f);
    assert(!seq.encode({a,mex::AnimationPose()}));assert(seq.frame_count()==2);
}
