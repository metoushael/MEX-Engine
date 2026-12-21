#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <limits>
#include <new>
#include <string_view>

namespace mex::memory {

struct MemoryStats {
    std::uint64_t allocation_count = 0;
    std::uint64_t deallocation_count = 0;
    std::uint64_t bytes_live = 0;
    std::uint64_t bytes_peak = 0;
    std::uint64_t bytes_total = 0;
};

// Central allocation entry points with thread-safe accounting. Alignment must be a power of two.
class MemoryManager final {
public:
    static void *allocate(std::size_t size, std::size_t alignment = alignof(std::max_align_t));
    static void *allocate(std::size_t size, std::size_t alignment, std::string_view category);
    static void deallocate(void *pointer, std::size_t alignment = alignof(std::max_align_t)) noexcept;
    static MemoryStats stats() noexcept;
    static void reset_peak() noexcept;
private:
    static std::mutex mutex_;
    static MemoryStats stats_;
};

// STL allocator backed by the tracked allocator. This lets long lived services
// (including the job queue) account their control blocks without a global new override.
template <class T>
class MemoryAllocator {
public:
	using value_type = T;
	MemoryAllocator() noexcept = default;
	template <class U> MemoryAllocator(const MemoryAllocator<U> &) noexcept {}
	T *allocate(std::size_t count) {
		if (count > std::numeric_limits<std::size_t>::max() / sizeof(T)) throw std::bad_array_new_length();
		return static_cast<T *>(MemoryManager::allocate(count * sizeof(T), alignof(T), "stl"));
	}
	void deallocate(T *pointer, std::size_t) noexcept { MemoryManager::deallocate(pointer, alignof(T)); }
	template <class U> bool operator==(const MemoryAllocator<U> &) const noexcept { return true; }
	template <class U> bool operator!=(const MemoryAllocator<U> &) const noexcept { return false; }
};

} // namespace mex::memory
