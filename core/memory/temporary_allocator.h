#pragma once

#include "core/memory/arena_allocator.h"

namespace mex::memory {

class TemporaryAllocator final {
public:
	explicit TemporaryAllocator(std::size_t capacity);
	TemporaryAllocator(const TemporaryAllocator &) = delete;
	TemporaryAllocator &operator=(const TemporaryAllocator &) = delete;
	TemporaryAllocator(TemporaryAllocator &&) noexcept = default;
	TemporaryAllocator &operator=(TemporaryAllocator &&) noexcept = default;

	void *allocate(std::size_t size, std::size_t alignment = alignof(std::max_align_t));
	void begin_frame() noexcept;
	std::size_t used() const noexcept;
	std::size_t capacity() const noexcept;
	std::uint64_t generation() const noexcept;

private:
	ArenaAllocator arena_;
	std::uint64_t generation_ = 0;
};

}
