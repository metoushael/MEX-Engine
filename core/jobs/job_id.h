#pragma once
#include <atomic>
#include <cstdint>

class JobId final {
    std::uint64_t value_ = 0;
public:
    constexpr JobId() noexcept = default;
    explicit constexpr JobId(std::uint64_t value) noexcept : value_(value) {}
    constexpr std::uint64_t value() const noexcept { return value_; }
    constexpr bool is_valid() const noexcept { return value_ != 0; }
    friend constexpr bool operator==(JobId a, JobId b) noexcept { return a.value_ == b.value_; }
    friend constexpr bool operator!=(JobId a, JobId b) noexcept { return !(a == b); }
    static JobId generate() noexcept {
        static std::atomic<std::uint64_t> next{1};
        return JobId(next.fetch_add(1, std::memory_order_relaxed));
    }
};
