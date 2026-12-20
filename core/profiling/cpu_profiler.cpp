#include "core/profiling/cpu_profiler.h"
#include <algorithm>
namespace mex::profiling {
CpuProfiler& CpuProfiler::instance() { static CpuProfiler profiler; return profiler; }
void CpuProfiler::record(std::string_view name, double ms) {
    std::lock_guard lock(mutex_);
    auto& sample = samples_[std::string(name)];
    sample.name = std::string(name);
    ++sample.calls;
    sample.last_ms = ms;
    sample.total_ms += ms;
    sample.max_ms = std::max(sample.max_ms, ms);
}
std::vector<CpuProfileSample> CpuProfiler::snapshot() const {
    std::lock_guard lock(mutex_);
    std::vector<CpuProfileSample> result;
    result.reserve(samples_.size());
    for (const auto& item : samples_) result.push_back(item.second);
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.total_ms > b.total_ms; });
    return result;
}
void CpuProfiler::clear() { std::lock_guard lock(mutex_); samples_.clear(); }
CpuProfileScope::CpuProfileScope(std::string_view name) : name_(name), start_(std::chrono::steady_clock::now()) {}
CpuProfileScope::~CpuProfileScope() {
    const auto elapsed = std::chrono::steady_clock::now() - start_;
    CpuProfiler::instance().record(name_, std::chrono::duration<double, std::milli>(elapsed).count());
}
}
