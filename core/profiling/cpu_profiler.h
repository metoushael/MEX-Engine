#pragma once
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
namespace mex::profiling {
struct CpuProfileSample {
    std::string name;
    std::uint64_t calls = 0;
    double total_ms = 0.0;
    double last_ms = 0.0;
    double max_ms = 0.0;
};
class CpuProfiler final {
public:
    static CpuProfiler& instance();
    void record(std::string_view name, double milliseconds);
    std::vector<CpuProfileSample> snapshot() const;
    void clear();
private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, CpuProfileSample> samples_;
};
class CpuProfileScope final {
public:
    explicit CpuProfileScope(std::string_view name);
    ~CpuProfileScope();
    CpuProfileScope(const CpuProfileScope&) = delete;
    CpuProfileScope& operator=(const CpuProfileScope&) = delete;
private:
    std::string name_;
    std::chrono::steady_clock::time_point start_;
};
}
#define MEX_CPU_DETAIL_JOIN2(a,b) a##b
#define MEX_CPU_DETAIL_JOIN(a,b) MEX_CPU_DETAIL_JOIN2(a,b)
#define MEX_CPU_PROFILE_SCOPE(name) ::mex::profiling::CpuProfileScope MEX_CPU_DETAIL_JOIN(mex_cpu_profile_scope_,__LINE__)(name)
