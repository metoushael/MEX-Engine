#pragma once
#include "scene/animation/animation_pose.h"
#include "core/typedefs.h"
#include <vector>

class Skeleton3D;
namespace mex {
// Providers may supply local bone poses from a device, a scene or another application.
// Device integration is supplied by the caller.
class MotionPoseProvider {
public:
    virtual ~MotionPoseProvider() = default;
    virtual bool read_pose(AnimationPose &pose) = 0;
};
class MotionCaptureRecorder {
public:
    struct Frame { double time; AnimationPose pose; };
    bool start(double samples_per_second);
    void pause(bool value) { paused=value; }
    void stop() { recording=false; }
    bool is_recording() const { return recording; }
    bool is_paused() const { return paused; }
    size_t frame_count() const { return frames.size(); }
    // delta is elapsed wall time since the previous update. Paused time is excluded.
    bool sample(double delta,const AnimationPose &pose);
    bool update(double delta,MotionPoseProvider &provider);
    bool save_clip(Skeleton3D &skeleton,const String &name) const;
private:
    bool recording=false, paused=false;
    double elapsed=0, next_sample=0, interval=1.0/30;
    std::vector<Frame> frames;
};
// Bakes a trimmed, retimed motion into a new native clip. Root bone is included.
bool bake_motion_edit(Skeleton3D &rig,const String &source,const String &destination,
        double begin,double end,double speed,bool reverse,double sample_rate,bool smooth);
}
