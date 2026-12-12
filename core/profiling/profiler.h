#pragma once
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
namespace mex::profiling {
struct ProfileSample { std::string name; std::uint64_t calls=0; double total_ms=0.0; double last_ms=0.0; double max_ms=0.0; };
class Profiler final {
public:
    static Profiler &instance();
    void record(std::string_view name, double milliseconds);
    std::vector<ProfileSample> snapshot() const;
    void clear();
private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, ProfileSample> samples_;
};
class ProfileScope final {
public:
    explicit ProfileScope(std::string_view name);
    ~ProfileScope();
    ProfileScope(const ProfileScope&) = delete;
    ProfileScope& operator=(const ProfileScope&) = delete;
private:
    std::string name_;
    std::chrono::steady_clock::time_point start_;
};
}
#define MEX_DETAIL_JOIN2(a, b) a##b
#define MEX_DETAIL_JOIN(a, b) MEX_DETAIL_JOIN2(a, b)
#define MEX_PROFILE_SCOPE(name) ::mex::profiling::ProfileScope MEX_DETAIL_JOIN(mex_profile_scope_, __LINE__)(name)
