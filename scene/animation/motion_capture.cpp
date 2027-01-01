#include "scene/animation/motion_capture.h"
#include "scene/3d/skeleton_3d.h"
#include <cmath>

namespace mex {
bool MotionCaptureRecorder::start(double rate) {
    if (!std::isfinite(rate) || rate<1 || rate>240) return false;
    frames.clear(); elapsed=next_sample=0; interval=1.0/rate;
    recording=true; paused=false; return true;
}
bool MotionCaptureRecorder::sample(double delta,const AnimationPose &pose) {
    if (!recording || paused || !std::isfinite(delta) || delta<0 || pose.bones.empty()) return false;
    elapsed+=delta;
    if (elapsed<next_sample) return false;
    if (!frames.empty() && (frames.back().pose.bones.size()!=pose.bones.size() || elapsed<=frames.back().time)) return false;
    frames.push_back({elapsed,pose});
    next_sample=(std::floor(elapsed/interval)+1)*interval;
    return true;
}
bool MotionCaptureRecorder::update(double delta,MotionPoseProvider &provider) {
    AnimationPose pose;
    if (!provider.read_pose(pose)) return false;
    return sample(delta,pose);
}
bool MotionCaptureRecorder::save_clip(Skeleton3D &rig,const String &name) const {
    if (recording || frames.empty() || rig.get_bone_count()!=(int)frames[0].pose.bones.size()) return false;
    float length=(float)(frames.back().time+interval);
    if (!rig.add_pose_clip(name,length)) return false;
    for (const Frame &frame:frames) {
        for (size_t b=0;b<frame.pose.bones.size();++b) {
            const auto &p=frame.pose.bones[b];
            if (!rig.insert_pose_key(name,(int)b,(float)frame.time,p.position,p.rotation.get_euler(),p.scale)) {
                rig.remove_pose_clip(name); return false;
            }
        }
    }
    return true;
}
bool bake_motion_edit(Skeleton3D &rig,const String &source,const String &destination,
        double begin,double end,double speed,bool reverse,double rate,bool smooth) {
    double length=rig.get_animation_length(source);
    if (!std::isfinite(begin)||!std::isfinite(end)||!std::isfinite(speed)||!std::isfinite(rate) ||
        begin<0 || end<=begin || end>length || speed<=0 || rate<1 || rate>240) return false;
    double duration=(end-begin)/speed;
    if (!std::isfinite(duration) || duration*rate>100000 || rig.get_bone_count()==0) return false;
    size_t count=(size_t)std::ceil(duration*rate)+1;
    if (count*(size_t)rig.get_bone_count()>4000000) return false;
    std::vector<AnimationPose> poses(count);
    for (size_t i=0;i<count;++i) {
        double t=std::min(duration,i/rate)*speed;
        if (!rig.sample_animation_pose(source,reverse?end-t:begin+t,poses[i])) return false;
    }
    if (smooth && count>2) {
        auto original=poses;
        for (size_t i=1;i+1<count;++i) for (size_t b=0;b<poses[i].bones.size();++b) {
            const auto &a=original[i-1].bones[b], &c=original[i+1].bones[b];
            auto &p=poses[i].bones[b];
            p.position=(a.position+p.position*2+c.position)*.25f;
            p.scale=(a.scale+p.scale*2+c.scale)*.25f;
            p.rotation=p.rotation.slerp(a.rotation.slerp(c.rotation,.5f),.5f);
        }
    }
    if (!rig.add_pose_clip(destination,(float)duration)) return false;
    for (size_t i=0;i<count;++i) for (size_t b=0;b<poses[i].bones.size();++b) {
        const auto &p=poses[i].bones[b];
        float time=(float)std::min(duration,i/rate);
        if (!rig.insert_pose_key(destination,(int)b,time,p.position,p.rotation.get_euler(),p.scale)) {
            rig.remove_pose_clip(destination); return false;
        }
    }
    return true;
}
}
