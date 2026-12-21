#pragma once
#include "job_handle.h"
#include "job_priority.h"
#include <exception>
#include <memory>
#include <utility>

class Job {
    JobHandle handle_{std::make_shared<JobHandle::State>()};
    JobPriority priority_ = JobPriority::normal;
protected:
    virtual void execute() = 0;
public:
    explicit Job(JobPriority priority = JobPriority::normal) : priority_(priority) {}
    virtual ~Job() = default;
    Job(const Job&) = delete;
    Job& operator=(const Job&) = delete;
    JobId id() const noexcept { return handle_.id(); }
    JobPriority priority() const noexcept { return priority_; }
    bool cancellation_requested() const noexcept { return handle_.cancellation_requested(); }
    JobHandle handle() const noexcept { return handle_; }
    void run() noexcept;
};

template<class Function>
class FunctionJob final : public Job {
    Function function_;
protected:
    void execute() override { function_(); }
public:
    explicit FunctionJob(Function function, JobPriority priority=JobPriority::normal)
        : Job(priority), function_(std::move(function)) {}
};

template<class Function>
std::unique_ptr<Job> make_job(Function&& function, JobPriority priority=JobPriority::normal) {
    return std::make_unique<FunctionJob<std::decay_t<Function>>>(std::forward<Function>(function),priority);
}
