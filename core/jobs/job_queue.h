#pragma once
#include "job.h"
#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <queue>
#include <vector>

class JobQueue final {
    struct Entry { std::unique_ptr<Job> job; std::uint64_t sequence=0; };
    struct LowerPriority {
        bool operator()(const Entry& a,const Entry& b) const noexcept {
            if (a.job->priority()!=b.job->priority()) return a.job->priority()<b.job->priority();
            return a.sequence>b.sequence;
        }
    };
    mutable std::mutex mutex_;
    std::condition_variable available_;
    std::priority_queue<Entry,std::vector<Entry>,LowerPriority> queue_;
    std::uint64_t sequence_=0;
    bool closed_=false;
public:
    JobQueue()=default;
    JobQueue(const JobQueue&)=delete;
    JobQueue& operator=(const JobQueue&)=delete;
    bool push(std::unique_ptr<Job> job);
    std::unique_ptr<Job> try_pop();
    std::unique_ptr<Job> wait_pop();
    void close() noexcept;
    bool is_closed() const noexcept;
    std::size_t size() const noexcept;
};
