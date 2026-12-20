#pragma once
#include "job_id.h"
#include <atomic>
#include <exception>
#include <memory>
#include <mutex>
#include <condition_variable>
#include <utility>

class JobHandle final {
public:
    enum class Status { invalid, queued, running, completed, failed, cancelled };
    struct State {
        JobId id = JobId::generate();
        std::atomic<Status> status{Status::queued};
        std::atomic_bool cancellation_requested{false};
        mutable std::mutex mutex;
        std::condition_variable changed;
        std::exception_ptr failure;
    };
private:
    std::shared_ptr<State> state_;
    explicit JobHandle(std::shared_ptr<State> state) : state_(std::move(state)) {}
    friend class Job;
    friend class JobScheduler;
public:
    JobHandle() = default;
    bool is_valid() const noexcept { return static_cast<bool>(state_); }
    JobId id() const noexcept { return state_ ? state_->id : JobId{}; }
    Status status() const noexcept { return state_ ? state_->status.load(std::memory_order_acquire) : Status::invalid; }
    bool is_finished() const noexcept {
        const auto s=status(); return s==Status::completed || s==Status::failed || s==Status::cancelled;
    }
    void cancel() const noexcept { if (state_) state_->cancellation_requested.store(true,std::memory_order_release); }
    bool cancellation_requested() const noexcept { return state_ && state_->cancellation_requested.load(std::memory_order_acquire); }
    void wait() const {
        if (!state_) return;
        std::unique_lock<std::mutex> lock(state_->mutex);
        state_->changed.wait(lock,[this]{ return is_finished(); });
    }
    void rethrow_if_failed() const {
        if (!state_) return;
        std::exception_ptr error;
        { std::lock_guard<std::mutex> lock(state_->mutex); error=state_->failure; }
        if (error) std::rethrow_exception(error);
    }
};
