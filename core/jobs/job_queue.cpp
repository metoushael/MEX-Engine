#include "job_queue.h"
#include <utility>
bool JobQueue::push(std::unique_ptr<Job> job) {
    if (!job) return false;
    { std::lock_guard<std::mutex> lock(mutex_); if (closed_) return false; queue_.push({std::move(job),sequence_++}); }
    available_.notify_one(); return true;
}
std::unique_ptr<Job> JobQueue::try_pop() {
    std::lock_guard<std::mutex> lock(mutex_); if(queue_.empty()) return {};
    auto job=std::move(const_cast<Entry&>(queue_.top()).job); queue_.pop(); return job;
}
std::unique_ptr<Job> JobQueue::wait_pop() {
    std::unique_lock<std::mutex> lock(mutex_);
    available_.wait(lock,[this]{return closed_ || !queue_.empty();});
    if(queue_.empty()) return {};
    auto job=std::move(const_cast<Entry&>(queue_.top()).job); queue_.pop(); return job;
}
void JobQueue::close() noexcept { {std::lock_guard<std::mutex> lock(mutex_);closed_=true;} available_.notify_all(); }
bool JobQueue::is_closed() const noexcept {std::lock_guard<std::mutex> lock(mutex_);return closed_;}
std::size_t JobQueue::size() const noexcept {std::lock_guard<std::mutex> lock(mutex_);return queue_.size();}
