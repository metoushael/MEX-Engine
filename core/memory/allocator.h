#pragma once
#include <cstddef>
#include <new>
#include "core/memory/memory_manager.h"
namespace mex::memory {
class Allocator {
public:
    virtual ~Allocator() = default;
    virtual void* allocate(std::size_t size, std::size_t alignment = alignof(std::max_align_t)) = 0;
    virtual void deallocate(void* pointer, std::size_t alignment = alignof(std::max_align_t)) noexcept = 0;
};
class DefaultAllocator final : public Allocator {
public:
    void* allocate(std::size_t size, std::size_t alignment = alignof(std::max_align_t)) override {
        return MemoryManager::allocate(size, alignment, "default_allocator");
    }
    void deallocate(void* pointer, std::size_t alignment = alignof(std::max_align_t)) noexcept override {
        MemoryManager::deallocate(pointer, alignment);
    }
    static DefaultAllocator& instance() noexcept { static DefaultAllocator allocator; return allocator; }
};
}
