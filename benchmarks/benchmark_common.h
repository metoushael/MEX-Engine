#pragma once
#include <chrono>
#include <cstdio>
template<class F> void measure_benchmark(const char *name,int repetitions,F fn) {
    double checksum=0;
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<repetitions;++i) checksum+=fn(i);
    double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    std::printf("%s repetitions=%d total_ms=%.3f checksum=%.6f\n",name,repetitions,ms,checksum);
}
