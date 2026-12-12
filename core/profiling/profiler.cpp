#include "core/profiling/profiler.h"
#include <algorithm>
namespace mex::profiling {
Profiler &Profiler::instance() { static Profiler p; return p; }
void Profiler::record(std::string_view name, double ms) {
    std::lock_guard lock(mutex_); auto &s=samples_[std::string(name)]; s.name=std::string(name); ++s.calls; s.last_ms=ms; s.total_ms+=ms; s.max_ms=std::max(s.max_ms,ms);
}
std::vector<ProfileSample> Profiler::snapshot() const {
    std::lock_guard lock(mutex_); std::vector<ProfileSample> out; out.reserve(samples_.size()); for (const auto &[_,s]:samples_) out.push_back(s);
    std::sort(out.begin(),out.end(),[](const auto&a,const auto&b){return a.total_ms>b.total_ms;}); return out;
}
void Profiler::clear() { std::lock_guard lock(mutex_); samples_.clear(); }
ProfileScope::ProfileScope(std::string_view n):name_(n),start_(std::chrono::steady_clock::now()){}
ProfileScope::~ProfileScope(){ const auto end=std::chrono::steady_clock::now(); const double ms=std::chrono::duration<double,std::milli>(end-start_).count(); Profiler::instance().record(name_,ms); }
}
