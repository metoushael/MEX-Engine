#include "scene/animation/bvh_motion.h"
#include "scene/animation/motion_capture.h"
#include "scene/3d/skeleton_3d.h"
#include "scene/3d/skeleton_retargeter_3d.h"
#include <cassert>
#include <sstream>
#include <cmath>
int main() {
    std::istringstream input(
        "HIERARCHY ROOT Hip { OFFSET 0 0 0 CHANNELS 6 Xposition Yposition Zposition "
        "Zrotation Xrotation Yrotation JOINT Knee { OFFSET 0 10 0 CHANNELS 3 "
        "Zrotation Xrotation Yrotation End Site { OFFSET 0 5 0 } } } "
        "MOTION Frames: 2 Frame Time: 0.1 "
        "0 0 0 0 0 0 0 0 0  10 0 0 90 0 0 0 0 0");
    mex::BVHMotion motion; String error;
    assert(mex::read_bvh(input,"Walk",.1f,motion,error));
    assert(motion.bones.size()==2 && motion.frame_count==2);
    assert(std::abs(motion.clip.length-.2f)<.0001f);
    Array rig; Dictionary clips; mex::bvh_native_data(motion,rig,clips);
    Skeleton3D source,target;
    assert(source.set_rig_data(rig) && source.set_authored_clips(clips));
    assert(target.set_rig_data(rig));
    mex::AnimationPose pose; assert(source.sample_animation_pose("Walk",.1,pose));
    assert(source.apply_pose(pose));
    Dictionary map=SkeletonRetargeter3D::match_bone_names(source,target);
    assert(SkeletonRetargeter3D::transfer_pose(source,target,map,Dictionary()));
    assert(std::abs(target.get_bone_pose_position(0).x-1)<.0001f);
    mex::MotionCaptureRecorder rec;
    assert(rec.start(30)); assert(rec.sample(0,source.capture_pose()));
    rec.pause(true); assert(!rec.sample(1,source.capture_pose()));
    rec.pause(false); assert(rec.sample(.04,source.capture_pose())); rec.stop();
    assert(rec.save_clip(target,"Recorded"));
    assert(mex::bake_motion_edit(source,"Walk","Reverse",0,.1,2,true,30,true));
    std::istringstream invalid("HIERARCHY ROOT Hip { OFFSET 0 0 0 CHANNELS 2 Xrotation Xrotation }");
    assert(!mex::read_bvh(invalid,"Bad",1,motion,error));
}
