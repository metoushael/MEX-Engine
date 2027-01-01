#include "benchmark_common.h"
#include "scene/animation/animation_curve.h"
#include "scene/3d/skeleton_3d.h"
int main() {
    Skeleton3D skeleton;
    for(int i=0;i<256;++i) { int bone=skeleton.add_bone(String("bone_")+String(std::to_string(i).c_str())); if(i) skeleton.set_bone_parent(bone,i-1); }
    measure_benchmark("skeleton_global_pose_256",2000,[&](int i) {
        skeleton.set_bone_pose_position(0,Vector3((i%10)*.1f,0,0));
        return skeleton.get_bone_global_poses().back().origin.x;
    });
}
