#include "benchmark_common.h"
#include "scene/animation/animation_pose.h"
int main() {
    mex::AnimationPose base,ref,out;
    base.bones.resize(256); ref=base;
    mex::AnimationPoseLayer layer; layer.pose=base;
    for(auto &b:layer.pose.bones) b.position=Vector3(1,2,3);
    std::vector<mex::AnimationPoseLayer> layers(4,layer);
    measure_benchmark("pose_blend_256_bones_4_layers",5000,[&](int i) {
        layers[0].weight=(i%100)/100.0f;
        mex::AnimationMixer::mix(base,ref,layers,out);
        return out.bones[0].position.x;
    });
}
