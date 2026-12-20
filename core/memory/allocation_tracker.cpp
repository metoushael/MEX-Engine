#include "core/memory/allocation_tracker.h"

#include <algorithm>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace mex::memory {
namespace {
struct TrackerState {
	std::mutex mutex;
	std::unordered_map<void *, AllocationRecord> allocations;
	std::uint64_t next_sequence = 1;
};

TrackerState &state() {
	static TrackerState tracker;
	return tracker;
}
}

void AllocationTracker::record_allocate(void *pointer, std::size_t size, std::string_view category) noexcept {
	if (!pointer) return;
	try {
		TrackerState &tracker = state();
		std::lock_guard lock(tracker.mutex);
		AllocationRecord record;
		record.pointer = pointer;
		record.size = size;
		record.category.assign(category);
		record.sequence = tracker.next_sequence++;
		tracker.allocations.insert_or_assign(pointer, std::move(record));
	} catch (...) {
		// Tracking is best-effort and must never invalidate a successful allocation.
	}
}

void AllocationTracker::record_deallocate(void *pointer) noexcept {
	if (!pointer) return;
	try {
		TrackerState &tracker = state();
		std::lock_guard lock(tracker.mutex);
		tracker.allocations.erase(pointer);
	} catch (...) {
	}
}

std::vector<AllocationRecord> AllocationTracker::snapshot() {
	TrackerState &tracker = state();
	std::lock_guard lock(tracker.mutex);
	std::vector<AllocationRecord> records;
	records.reserve(tracker.allocations.size());
	for (const auto &entry : tracker.allocations) records.push_back(entry.second);
	std::sort(records.begin(), records.end(), [](const AllocationRecord &a, const AllocationRecord &b) {
		return a.sequence < b.sequence;
	});
	return records;
}

std::vector<AllocationRecord> AllocationTracker::leaks() {
	return snapshot();
}

std::vector<AllocationCategoryStats> AllocationTracker::category_stats() {
	TrackerState &tracker = state();
	std::lock_guard lock(tracker.mutex);
	std::unordered_map<std::string, AllocationCategoryStats> categories;
	for (const auto &entry : tracker.allocations) {
		const AllocationRecord &record = entry.second;
		AllocationCategoryStats &stats = categories[record.category];
		stats.category = record.category;
		if (stats.allocation_count != UINT64_MAX) ++stats.allocation_count;
		stats.bytes_live = record.size > UINT64_MAX - stats.bytes_live ? UINT64_MAX : stats.bytes_live + record.size;
	}
	std::vector<AllocationCategoryStats> result;
	result.reserve(categories.size());
	for (auto &entry : categories) result.push_back(std::move(entry.second));
	std::sort(result.begin(), result.end(), [](const AllocationCategoryStats &a, const AllocationCategoryStats &b) {
		return a.category < b.category;
	});
	return result;
}

}
