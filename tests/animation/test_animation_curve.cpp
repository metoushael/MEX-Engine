#include "scene/animation/animation_curve.h"
#include <cassert>
#include <cmath>
#include <limits>
int main() {
    mex::AnimationCurve c;
    assert(c.sample(0)==0);
    assert(c.set_keys({{2,2,1,1},{0,0,1,1}}));
    assert(std::abs(c.sample(.5)-.5f)<1e-5f);
    assert(!c.set_keys({{0,1,0,0},{0,2,0,0}}));
    assert(!c.set_keys({{0,std::numeric_limits<float>::infinity(),0,0}}));
    c.set_interpolation(mex::AnimationCurve::Interpolation::Step);
    assert(c.sample(1)==0);
    c.set_interpolation(mex::AnimationCurve::Interpolation::Linear);
    assert(c.sample(1)==1);
}
