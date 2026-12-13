#include "scene/animation/animation_state_machine.h"
#include <cassert>
#include <cmath>
#include <limits>
int main(){
 mex::AnimationStateMachine sm; assert(sm.add_state("idle"));assert(sm.add_state("run"));assert(!sm.add_state("run"));
 assert(sm.add_transition({"idle","run","speed",1.0f,true,0.2f}));assert(sm.set_parameter("speed",0.0f));assert(!sm.update(0.016f));
 assert(sm.initial_state()=="idle");assert(sm.set_parameter("speed",2.0f));assert(sm.update(0.016f));assert(sm.current_state()=="run");assert(sm.initial_state()=="idle");assert(sm.previous_state()=="idle");assert(sm.cross_fade_remaining()>0);assert(sm.force_state("run"));assert(sm.initial_state()=="idle");sm.reset();assert(sm.current_state()=="idle");
 mex::AnimationBlendSpace1D blend;assert(blend.add_sample(0,"walk"));assert(blend.add_sample(10,"run"));auto w=blend.evaluate(2.5f);assert(w.size()==2);assert(w[0].weight==0.75f);assert(w[1].weight==0.25f);
 mex::AnimationBlendSpace2D blend2d;assert(blend2d.add_sample(0,0,"idle"));assert(blend2d.add_sample(1,0,"right"));assert(blend2d.add_sample(0,1,"forward"));assert(!blend2d.add_sample(0,0,"duplicate"));
 auto exact=blend2d.evaluate(1,0);assert(exact.size()==1&&exact[0].animation=="right"&&exact[0].weight==1.0f);
 auto mixed=blend2d.evaluate(0.5f,0.5f);assert(mixed.size()==3);float sum=0;for(const auto &weight:mixed){assert(weight.weight>=0&&weight.weight<=1);sum+=weight.weight;}assert(std::abs(sum-1.0f)<1e-5f);
 assert(blend2d.evaluate(std::numeric_limits<float>::infinity(),0).empty());
}
