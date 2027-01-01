#pragma once
#include "core/math/aabb.h"
#include <utility>
#include <vector>
namespace mex {
class PhysicsBroadPhase3D {
public:
    using Pair=std::pair<size_t,size_t>;
    static std::vector<Pair> compute_pairs(const std::vector<AABB> &bounds);
};
}
