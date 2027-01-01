#include "scene/animation/sdl_imu_pose_provider.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <vector>

struct SDLIMUPoseProvider::Impl {
    struct Binding {
        SDL_GameController *controller=nullptr;
        int device=-1,bone=-1;
        Quaternion orientation;
        Vector3 gravity;
        bool calibrated=false;
    };
    bool started=false;
    uint64_t last=0;
    mex::AnimationPose base;
    std::vector<Binding> bindings;
};
SDLIMUPoseProvider::SDLIMUPoseProvider():impl(new Impl) {}
SDLIMUPoseProvider::~SDLIMUPoseProvider() { stop(); }
bool SDLIMUPoseProvider::start() {
    if (impl->started) return true;
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)!=0) return false;
    impl->started=true; impl->last=0; return true;
}
void SDLIMUPoseProvider::clear_bindings() {
    for (auto &b:impl->bindings) if (b.controller) SDL_GameControllerClose(b.controller);
    impl->bindings.clear(); impl->last=0;
}
void SDLIMUPoseProvider::stop() {
    clear_bindings();
    if (impl->started) SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
    impl->started=false;
}
int SDLIMUPoseProvider::device_count() const { return impl->started?std::max(0,SDL_NumJoysticks()):0; }
String SDLIMUPoseProvider::device_name(int i) const {
    if (!impl->started || i<0 || i>=device_count() || !SDL_IsGameController(i)) return {};
    const char *name=SDL_GameControllerNameForIndex(i); return name?name:"";
}
bool SDLIMUPoseProvider::bind_device(int i,int bone) {
    if (!impl->started || i<0 || i>=device_count() || bone<0 || bone>=(int)impl->base.bones.size()) return false;
    for (const auto &b:impl->bindings) if (b.device==i || b.bone==bone) return false;
    SDL_GameController *c=SDL_GameControllerOpen(i);
    if (!c) return false;
    if (!SDL_GameControllerHasSensor(c,SDL_SENSOR_GYRO) ||
        SDL_GameControllerSetSensorEnabled(c,SDL_SENSOR_GYRO,SDL_TRUE)!=0) { SDL_GameControllerClose(c); return false; }
    if (SDL_GameControllerHasSensor(c,SDL_SENSOR_ACCEL)) SDL_GameControllerSetSensorEnabled(c,SDL_SENSOR_ACCEL,SDL_TRUE);
    Impl::Binding b; b.controller=c; b.device=i; b.bone=bone; impl->bindings.push_back(b); return true;
}
void SDLIMUPoseProvider::calibrate() {
    for (auto &b:impl->bindings) { b.orientation=Quaternion(); b.calibrated=false; }
    impl->last=0;
}
void SDLIMUPoseProvider::set_base_pose(const mex::AnimationPose &pose) { impl->base=pose; }
bool SDLIMUPoseProvider::read_pose(mex::AnimationPose &pose) {
    if (!impl->started || impl->bindings.empty()) return false;
    SDL_GameControllerUpdate();
    uint64_t now=SDL_GetPerformanceCounter(), freq=SDL_GetPerformanceFrequency();
    float dt=impl->last && freq?(float)std::min(.05,double(now-impl->last)/freq):0;
    impl->last=now; pose=impl->base; bool any=false;
    for (auto &b:impl->bindings) {
        float g[3]={},acc[3]={};
        if (!SDL_GameControllerGetAttached(b.controller) ||
            SDL_GameControllerGetSensorData(b.controller,SDL_SENSOR_GYRO,g,3)!=0) continue;
        Vector3 gyro(g[0],g[1],g[2]);
        if (!b.calibrated) {
            if (SDL_GameControllerGetSensorData(b.controller,SDL_SENSOR_ACCEL,acc,3)==0)
                b.gravity=Vector3(acc[0],acc[1],acc[2]).normalized();
            b.calibrated=true;
        }
        // Gyroscope integration with a small gravity correction when available.
        if (b.gravity.length_squared()>.5f &&
            SDL_GameControllerGetSensorData(b.controller,SDL_SENSOR_ACCEL,acc,3)==0) {
            Vector3 measured(acc[0],acc[1],acc[2]);
            if (measured.length_squared()>1) {
                Vector3 predicted=b.orientation.inverse().xform(b.gravity);
                gyro+=measured.normalized().cross(predicted)*.5f;
            }
        }
        float speed=gyro.length();
        if (speed>1e-6f) b.orientation=(b.orientation*Quaternion(gyro/speed,speed*dt)).normalized();
        if (b.bone<(int)pose.bones.size())
            pose.bones[b.bone].rotation=(impl->base.bones[b.bone].rotation*b.orientation).normalized();
        any=true;
    }
    return any;
}
