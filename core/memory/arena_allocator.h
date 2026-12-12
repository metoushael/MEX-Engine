#pragma once
#include <cstddef>
#include <cstdint>

namespace mex::memory {
// Linear allocator: individual frees are intentionally unsupported; reset() releases all arena usage at once.
class ArenaAllocator final {
public:
    explicit ArenaAllocator(std::size_t capacity);
    ~ArenaAllocator();
    ArenaAllocator(const ArenaAllocator &) = delete;
    ArenaAllocator &operator=(const ArenaAllocator &) = delete;
    ArenaAllocator(ArenaAllocator &&other) noexcept;
    ArenaAllocator &operator=(ArenaAllocator &&other) noexcept;
    void *allocate(std::size_t size, std::size_t alignment = alignof(std::max_align_t));
    void reset() noexcept;
    std::size_t used() const noexcept { return offset_; }
    std::size_t capacity() const noexcept { return capacity_; }
private:
    std::byte *storage_ = nullptr;
    std::size_t capacity_ = 0;
    std::size_t offset_ = 0;
};
}
