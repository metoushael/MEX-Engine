#pragma once
#include <cstddef>

struct JobSystemConfig {
    // Zero selects a conservative hardware-based worker count.
    std::size_t worker_count = 0;
    std::size_t max_queued_jobs = 0; // Zero means unbounded.
    bool enable_priority_aging = true;
    unsigned int priority_aging_interval_ms = 1000;
};
