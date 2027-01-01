#pragma once
#include "scene/animation/motion_capture.h"
#include <memory>

// SDL game controllers with a gyroscope provide orientation only.
class SDLIMUPoseProvider : public mex::MotionPoseProvider {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    SDLIMUPoseProvider();
    ~SDLIMUPoseProvider();
    bool start();
    void stop();
    int device_count() const;
    String device_name(int index) const;
    bool bind_device(int index,int bone);
    void clear_bindings();
    void calibrate();
    void set_base_pose(const mex::AnimationPose &pose);
    bool read_pose(mex::AnimationPose &pose) override;
};
