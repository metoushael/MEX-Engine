#pragma once
#include "scene/animation/animation_pose.h"
#include "core/variant/variant.h"
#include <map>
class Skeleton3D;
namespace mex {
class AnimationPoseGraph {
public:
    enum Type { Clip=0, Blend=1, Add=2, TimeScale=3, Transition=4, Output=5 };
    struct Node {
        int id=0, type=Clip, a=-1, b=-1;
        String clip, parameter;
        real_t weight=.5f;
        Vector2 position;
    };
    bool set_data(const Dictionary &data);
    Dictionary get_data() const;
    bool evaluate(Skeleton3D &skeleton,double time,const std::map<String,real_t> &parameters,AnimationPose &out) const;
private:
    std::map<int,Node> nodes;
    int output=-1;
};
}
