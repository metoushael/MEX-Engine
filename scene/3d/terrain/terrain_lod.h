#pragma once
#include "core/math/vector3.h"
class TerrainLOD final { public: static int select_level(real_t distance,const std::vector<real_t>& thresholds); static int grid_step(int level); };
