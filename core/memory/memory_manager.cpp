#include "core/memory/memory_manager.h"
#include "core/memory/allocation_tracker.h"
#include <algorithm>
#include <new>
#include <stdexcept>
#include <cstdint>

namespace mex::memory {
std::mutex MemoryManager::mutex_;
MemoryStats MemoryManager::stats_{};

namespace {
struct AllocationHeader { void *base; std::size_t size; };
}
void *MemoryManager::allocate(std::size_t size, std::size_t alignment) {
    return allocate(size, alignment, "general");
}

void *MemoryManager::allocate(std::size_t size, std::size_t alignment, std::string_view category) {
    if (size == 0) size = 1;
    if (alignment == 0 || (alignment & (alignment - 1)) != 0) throw std::invalid_argument("alignment must be a power of two");
    if (alignment < alignof(AllocationHeader)) alignment = alignof(AllocationHeader);
    const std::size_t maximum = std::numeric_limits<std::size_t>::max();
    if (alignment > maximum - sizeof(AllocationHeader) ||
            size > maximum - alignment - sizeof(AllocationHeader)) throw std::bad_alloc();
    void *base = ::operator new(size + alignment + sizeof(AllocationHeader));
    const auto raw = reinterpret_cast<std::uintptr_t>(base) + sizeof(AllocationHeader);
    if (raw > UINTPTR_MAX - (alignment - 1)) { ::operator delete(base); throw std::bad_alloc(); }
    const auto aligned = (raw + alignment - 1) & ~(static_cast<std::uintptr_t>(alignment) - 1);
    auto *header = reinterpret_cast<AllocationHeader *>(aligned - sizeof(AllocationHeader));
    header->base = base; header->size = size;
    {
        std::lock_guard lock(mutex_);
        if (stats_.allocation_count != UINT64_MAX) ++stats_.allocation_count;
        stats_.bytes_live = size > UINT64_MAX - stats_.bytes_live ? UINT64_MAX : stats_.bytes_live + size;
        stats_.bytes_total = size > UINT64_MAX - stats_.bytes_total ? UINT64_MAX : stats_.bytes_total + size;
        stats_.bytes_peak = std::max(stats_.bytes_peak, stats_.bytes_live);
    }
    void *result = reinterpret_cast<void *>(aligned);
    AllocationTracker::record_allocate(result, size, category);
    return result;
}
void MemoryManager::deallocate(void *pointer, std::size_t) noexcept {
    if (!pointer) return;
    auto *header = reinterpret_cast<AllocationHeader *>(reinterpret_cast<std::uintptr_t>(pointer) - sizeof(AllocationHeader));
    void *base = header->base; const std::size_t size = header->size;
    AllocationTracker::record_deallocate(pointer);
    ::operator delete(base);
    std::lock_guard lock(mutex_);
    if (stats_.deallocation_count != UINT64_MAX) ++stats_.deallocation_count;
    stats_.bytes_live = size > stats_.bytes_live ? 0 : stats_.bytes_live - size;
}
MemoryStats MemoryManager::stats() noexcept { std::lock_guard lock(mutex_); return stats_; }
void MemoryManager::reset_peak() noexcept { std::lock_guard lock(mutex_); stats_.bytes_peak = stats_.bytes_live; }
} // namespace mex::memory
