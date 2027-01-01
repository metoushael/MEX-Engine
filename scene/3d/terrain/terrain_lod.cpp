#include "terrain_lod.h"
#include <algorithm>
int TerrainLOD::select_level(real_t d,const std::vector<real_t>&t){int level=0;for(real_t threshold:t){if(d>=threshold)++level;else break;}return level;}
int TerrainLOD::grid_step(int level){return 1<<std::clamp(level,0,8);}
