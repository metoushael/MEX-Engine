#include "core/memory/temporary_allocator.h"

#include <limits>

namespace mex::memory {

TemporaryAllocator::TemporaryAllocator(std::size_t capacity) : arena_(capacity) {}

void *TemporaryAllocator::allocate(std::size_t size, std::size_t alignment) {
	return arena_.allocate(size, alignment);
}

void TemporaryAllocator::begin_frame() noexcept {
	arena_.reset();
	if (generation_ != std::numeric_limits<std::uint64_t>::max()) ++generation_;
}

std::size_t TemporaryAllocator::used() const noexcept {
	return arena_.used();
}

std::size_t TemporaryAllocator::capacity() const noexcept {
	return arena_.capacity();
}

std::uint64_t TemporaryAllocator::generation() const noexcept {
	return generation_;
}

}
