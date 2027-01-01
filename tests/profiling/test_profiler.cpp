#include "core/profiling/profiler.h"
#include <cassert>
int main(){auto &p=mex::profiling::Profiler::instance();p.clear();{mex::profiling::ProfileScope s("unit");}auto v=p.snapshot();assert(v.size()==1&&v[0].calls==1&&v[0].total_ms>=0.0);}
