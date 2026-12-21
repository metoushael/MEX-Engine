#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace mex::memory {

struct AllocationRecord {
	void *pointer = nullptr;
	std::size_t size = 0;
	std::string category;
	std::uint64_t sequence = 0;
};

struct AllocationCategoryStats {
	std::string category;
	std::uint64_t allocation_count = 0;
	std::uint64_t bytes_live = 0;
};

class AllocationTracker final {
public:
	static void record_allocate(void *pointer, std::size_t size, std::string_view category) noexcept;
	static void record_deallocate(void *pointer) noexcept;
	static std::vector<AllocationRecord> snapshot();
	static std::vector<AllocationRecord> leaks();
	static std::vector<AllocationCategoryStats> category_stats();
};

}
