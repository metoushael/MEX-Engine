#pragma once

#include <cstddef>
#include "core/memory/memory_manager.h"
#include <mutex>
#include <vector>

namespace mex::memory {

// Fixed-size, thread-safe pool. A slot can be returned exactly once; foreign,
// misaligned and already released pointers are rejected without touching memory.
// reset() invalidates every outstanding block and must only be used at a lifetime boundary.
class PoolAllocator final {
public:
	PoolAllocator(std::size_t block_size, std::size_t block_count, std::size_t alignment = alignof(std::max_align_t));
	~PoolAllocator();
	PoolAllocator(const PoolAllocator &) = delete;
	PoolAllocator &operator=(const PoolAllocator &) = delete;
	void *allocate() noexcept;
	bool deallocate(void *pointer) noexcept;
	void reset() noexcept;
	std::size_t block_size() const noexcept { return block_size_; }
	std::size_t capacity() const noexcept { return block_count_; }
	std::size_t in_use() const noexcept;
	std::size_t available() const noexcept;

private:
	std::byte *storage_ = nullptr;
	std::size_t block_size_ = 0;
	std::size_t stride_ = 0;
	std::size_t block_count_ = 0;
	std::size_t alignment_ = 0;
	std::vector<std::size_t, MemoryAllocator<std::size_t>> free_indices_;
	std::vector<bool, MemoryAllocator<bool>> allocated_;
	mutable std::mutex mutex_;
};

} // namespace mex::memory
