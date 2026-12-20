#include "core/memory/arena_allocator.h"
#include "core/memory/memory_manager.h"
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
namespace mex::memory {
ArenaAllocator::ArenaAllocator(std::size_t capacity) : storage_(static_cast<std::byte *>(MemoryManager::allocate(capacity, alignof(std::max_align_t), "arena"))), capacity_(capacity) {}
ArenaAllocator::~ArenaAllocator() { MemoryManager::deallocate(storage_, alignof(std::max_align_t)); }
ArenaAllocator::ArenaAllocator(ArenaAllocator &&other) noexcept : storage_(std::exchange(other.storage_, nullptr)), capacity_(std::exchange(other.capacity_, 0)), offset_(std::exchange(other.offset_, 0)) {}
ArenaAllocator &ArenaAllocator::operator=(ArenaAllocator &&other) noexcept {
    if (this == &other) return *this;
    MemoryManager::deallocate(storage_, alignof(std::max_align_t));
    storage_ = std::exchange(other.storage_, nullptr);
    capacity_ = std::exchange(other.capacity_, 0);
    offset_ = std::exchange(other.offset_, 0);
    return *this;
}
void *ArenaAllocator::allocate(std::size_t size, std::size_t alignment) {
    if (!alignment || (alignment & (alignment - 1))) throw std::invalid_argument("alignment must be a power of two");
    if (size == 0) size = 1;
    const auto base = reinterpret_cast<std::uintptr_t>(storage_);
    const auto current = base + offset_;
    if (current > std::numeric_limits<std::uintptr_t>::max() - (alignment - 1)) throw std::bad_alloc();
    const auto aligned = (current + alignment - 1) & ~(static_cast<std::uintptr_t>(alignment) - 1);
    const auto padding = static_cast<std::size_t>(aligned - current);
    if (padding > capacity_ - offset_ || size > capacity_ - offset_ - padding) throw std::bad_alloc();
    offset_ += padding + size;
    return reinterpret_cast<void *>(aligned);
}
void ArenaAllocator::reset() noexcept { offset_ = 0; }
}
