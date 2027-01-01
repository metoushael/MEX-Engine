#include "scene/animation/motion_matching.h"
#include <cassert>
#include <cmath>
#include <limits>
int main() {
    mex::MotionDatabase db;
    mex::MotionDatabase::Frame a;a.clip="walk";a.features={0,1};a.pose.bones.resize(1);
    assert(db.add(a));a.time=1;a.features={4,1};assert(db.add(a));
    assert(db.nearest({3.9f,1},{})==1);
    assert(db.nearest({0,1},{},"walk",0,.1)==1);
    assert(db.nearest({0},{})==-1);
    assert(db.nearest({0,1},{-1,1})==-1);
    mex::AnimationSyncClock c;c.advance(.5,2);
    assert(std::abs(c.clip_time(4)-1)<1e-8);
    c.advance(-1,2);assert(std::abs(c.phase()-.75)<1e-8);
}
