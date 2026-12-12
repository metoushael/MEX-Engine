#include "scene/physics/physics_material.h"
#include <cassert>
#include <cmath>
int main(){mex::PhysicsMaterial a,b;assert(a.set_friction(0.25f));assert(b.set_friction(1.0f));assert(std::abs(mex::PhysicsMaterial::combine_friction(a,b)-0.5f)<1e-6f);assert(b.set_bounce(0.8f));assert(!b.set_bounce(1.1f));assert(mex::PhysicsMaterial::combine_bounce(a,b)==0.8f);}
