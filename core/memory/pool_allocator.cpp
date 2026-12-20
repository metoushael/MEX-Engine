#include "core/memory/pool_allocator.h"

#include "core/memory/memory_manager.h"

#include <limits>
#include <cstdint>
#include <new>
#include <stdexcept>

namespace mex::memory {
namespace {
std::size_t align_up(std::size_t value, std::size_t alignment) {
	if (value > std::numeric_limits<std::size_t>::max() - (alignment - 1)) throw std::bad_alloc();
	return (value + alignment - 1) & ~(alignment - 1);
}
}

PoolAllocator::PoolAllocator(std::size_t block_size, std::size_t block_count, std::size_t alignment) :
		block_size_(block_size), block_count_(block_count), alignment_(alignment) {
	if (alignment == 0 || (alignment & (alignment - 1)) != 0) throw std::invalid_argument("alignment must be a power of two");
	if (block_count == 0) return;
	stride_ = align_up(block_size > 0 ? block_size : 1, alignment);
	if (block_count > std::numeric_limits<std::size_t>::max() / stride_) throw std::bad_alloc();
	storage_ = static_cast<std::byte *>(MemoryManager::allocate(stride_ * block_count, alignment, "pool"));
	try {
		free_indices_.reserve(block_count);
		allocated_.assign(block_count, false);
		for (std::size_t i = block_count; i > 0; --i) free_indices_.push_back(i - 1);
	} catch (...) {
		MemoryManager::deallocate(storage_, alignment_);
		storage_ = nullptr;
		throw;
	}
}

PoolAllocator::~PoolAllocator() { MemoryManager::deallocate(storage_, alignment_); }

void *PoolAllocator::allocate() noexcept {
	std::lock_guard lock(mutex_);
	if (free_indices_.empty()) return nullptr;
	const std::size_t index = free_indices_.back();
	free_indices_.pop_back();
	allocated_[index] = true;
	return storage_ + index * stride_;
}

bool PoolAllocator::deallocate(void *pointer) noexcept {
	if (!pointer || !storage_) return false;
	const auto start = reinterpret_cast<std::uintptr_t>(storage_);
	const auto address = reinterpret_cast<std::uintptr_t>(pointer);
	if (address < start) return false;
	const auto offset = address - start;
	if (offset >= stride_ * block_count_ || offset % stride_ != 0) return false;
	const std::size_t index = static_cast<std::size_t>(offset / stride_);
	std::lock_guard lock(mutex_);
	if (!allocated_[index]) return false;
	allocated_[index] = false;
	free_indices_.push_back(index);
	return true;
}

void PoolAllocator::reset() noexcept {
	std::lock_guard lock(mutex_);
	free_indices_.clear();
	for (std::size_t i = 0; i < block_count_; ++i) {
		allocated_[i] = false;
		free_indices_.push_back(block_count_ - i - 1);
	}
}

std::size_t PoolAllocator::in_use() const noexcept {
	std::lock_guard lock(mutex_);
	return block_count_ - free_indices_.size();
}

std::size_t PoolAllocator::available() const noexcept {
	std::lock_guard lock(mutex_);
	return free_indices_.size();
}

} // namespace mex::memory
