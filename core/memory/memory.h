#pragma once
#include "core/memory/memory_manager.h"
namespace mex::memory {
using MemoryStatistics = MemoryStats;
inline void* allocate_bytes(std::size_t size, std::size_t alignment = alignof(std::max_align_t)) {
    return MemoryManager::allocate(size, alignment);
}
inline void deallocate_bytes(void* pointer, std::size_t alignment = alignof(std::max_align_t)) noexcept {
    MemoryManager::deallocate(pointer, alignment);
}
inline MemoryStatistics memory_statistics() noexcept { return MemoryManager::stats(); }
}
