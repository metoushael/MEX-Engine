#include "job.h"
void Job::run() noexcept {
    auto state=handle_.state_;
    if (state->cancellation_requested.load(std::memory_order_acquire)) {
        state->status.store(JobHandle::Status::cancelled,std::memory_order_release);
    } else {
        state->status.store(JobHandle::Status::running,std::memory_order_release);
        try {
            execute();
            state->status.store(state->cancellation_requested.load(std::memory_order_acquire)
                ? JobHandle::Status::cancelled : JobHandle::Status::completed,std::memory_order_release);
        } catch (...) {
            { std::lock_guard<std::mutex> lock(state->mutex); state->failure=std::current_exception(); }
            state->status.store(JobHandle::Status::failed,std::memory_order_release);
        }
    }
    state->changed.notify_all();
}
