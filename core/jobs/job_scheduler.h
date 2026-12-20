// CPU jobs run on the shared worker pool. Workers must not mutate SceneTree or call GPU APIs.
#pragma once

#include "core/memory/memory_manager.h"
#include "job_priority.h"
#include "job_system_config.h"
#include "job.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

class JobScheduler;

class JobCancellationToken {
	std::shared_ptr<const std::atomic_bool> cancelled;
	explicit JobCancellationToken(std::shared_ptr<const std::atomic_bool> state) : cancelled(std::move(state)) {}
	friend class JobCancellationSource;
public:
	JobCancellationToken() = default;
	bool is_cancelled() const noexcept { return cancelled && cancelled->load(std::memory_order_acquire); }
};

class JobCancellationSource {
	std::shared_ptr<std::atomic_bool> cancelled = std::allocate_shared<std::atomic_bool>(
			mex::memory::MemoryAllocator<std::atomic_bool>{}, false);
public:
	JobCancellationToken token() const noexcept { return JobCancellationToken(cancelled); }
	void cancel() noexcept { cancelled->store(true, std::memory_order_release); }
	bool is_cancelled() const noexcept { return cancelled->load(std::memory_order_acquire); }
};

class JobDependency final {
	struct State {
		std::mutex mutex;
		bool completed = false;
		JobScheduler *owner = nullptr;
		std::vector<std::function<void()>, mex::memory::MemoryAllocator<std::function<void()>>> continuations;
		explicit State(JobScheduler *p_owner) : owner(p_owner) {}
	};
	std::shared_ptr<State> state;
	explicit JobDependency(JobScheduler *p_owner) : state(std::allocate_shared<State>(mex::memory::MemoryAllocator<State>{}, p_owner)) {}
	void on_complete(std::function<void()> p_continuation) const;
	void complete() const noexcept;
	friend class JobScheduler;
	friend class JobDependencyCompletion;
public:
	JobDependency() = default;
	bool is_valid() const noexcept { return (bool)state; }
	bool is_completed() const noexcept;
};

class JobDependencyCompletion final {
	JobDependency dependency;
public:
	explicit JobDependencyCompletion(JobDependency p_dependency) : dependency(std::move(p_dependency)) {}
	~JobDependencyCompletion() { dependency.complete(); }
};

template <class Result>
struct JobTask {
	std::future<Result> result;
	JobDependency dependency;
};


struct JobSchedulerStats {
	std::uint64_t submitted = 0;
	std::uint64_t completed = 0;
	std::uint64_t failed = 0;
	std::size_t pending = 0;
	std::size_t active = 0;
	std::size_t workers = 0;
};

// Copyable fence: each submitted job holds a shared completion count until it exits.
class JobFence final {
	struct State { mutable std::mutex mutex; std::condition_variable changed; std::size_t pending = 0; };
	std::shared_ptr<State> state = std::allocate_shared<State>(mex::memory::MemoryAllocator<State>{});
	void add();
	void complete() noexcept;
	friend class JobScheduler;
	friend class JobFenceCompletion;
public:
	void wait() const;
	std::size_t pending() const noexcept;
};

class JobFenceCompletion final {
	JobFence fence;
public:
	explicit JobFenceCompletion(JobFence p_fence) : fence(std::move(p_fence)) {}
	~JobFenceCompletion() { fence.complete(); }
};

class JobScheduler {
	struct JobItem {
		JobPriority priority;
		std::uint64_t sequence;
		std::chrono::steady_clock::time_point queued_at;
		std::function<void()> run;
	};
	mutable std::mutex mutex;
	std::mutex shutdown_mutex;
	std::condition_variable work_available;
	std::condition_variable idle;
	std::vector<JobItem, mex::memory::MemoryAllocator<JobItem>> jobs;
	std::vector<std::function<void()>, mex::memory::MemoryAllocator<std::function<void()>>> main_thread_completions;
	std::vector<std::thread> workers;
	std::thread::id main_thread_id;
	std::uint64_t next_sequence = 0;
	std::uint64_t submitted_jobs = 0;
	std::uint64_t completed_jobs = 0;
	std::uint64_t failed_jobs = 0;
	std::size_t active_jobs = 0;
	std::size_t deferred_jobs = 0;
	std::size_t max_queued_jobs = 0;
	bool enable_priority_aging = true;
	unsigned int priority_aging_interval_ms = 1000;
	bool stopping = false;
	bool shutdown_complete = false;
	void worker_loop();
	void enqueue(JobPriority priority, std::function<void()> job);
	void enqueue_dependent(JobPriority priority, std::function<void()> job);

public:
	// 0 selects a conservative default based on the available hardware.
	explicit JobScheduler(std::size_t worker_count = 0);
	explicit JobScheduler(const JobSystemConfig &config);
	JobHandle submit_job(std::unique_ptr<Job> job);
	~JobScheduler();
	JobScheduler(const JobScheduler &) = delete;
	JobScheduler &operator=(const JobScheduler &) = delete;

	template <typename Function, typename... Args>
	auto submit(Function &&function, Args &&...args) -> std::future<std::invoke_result_t<Function, Args...>> {
		return submit_with_priority(JobPriority::normal, std::forward<Function>(function), std::forward<Args>(args)...);
	}

	template <typename Function, typename... Args>
	auto submit_with_priority(JobPriority priority, Function &&function, Args &&...args)
			-> std::future<std::invoke_result_t<Function, Args...>> {
		using Result = std::invoke_result_t<Function, Args...>;
		auto callable = [this, function = std::forward<Function>(function),
				arguments = std::make_tuple(std::forward<Args>(args)...)]() mutable -> Result {
			try {
				if constexpr (std::is_void_v<Result>) {
					std::apply([&](auto &&...values) { std::invoke(function, std::forward<decltype(values)>(values)...); }, std::move(arguments));
					{ std::lock_guard<std::mutex> lock(mutex); ++completed_jobs; }
					return;
				} else {
					Result value = std::apply([&](auto &&...values) { return std::invoke(function, std::forward<decltype(values)>(values)...); }, std::move(arguments));
					{ std::lock_guard<std::mutex> lock(mutex); ++completed_jobs; }
					return value;
				}
			} catch (...) {
				std::lock_guard<std::mutex> lock(mutex);
				++failed_jobs;
				++completed_jobs;
				throw;
			}
		};
		auto task = std::allocate_shared<std::packaged_task<Result()>>(
				mex::memory::MemoryAllocator<std::packaged_task<Result()>>{}, std::move(callable));
		std::future<Result> result = task->get_future();
		enqueue(priority, [task]() { (*task)(); });
		return result;
	}

	template <typename Function, typename... Args>
	auto submit_fenced(JobFence fence, Function &&function, Args &&...args)
			-> std::future<std::invoke_result_t<Function, Args...>> {
		fence.add();
		try {
			return submit([fence, function = std::forward<Function>(function),
					arguments = std::make_tuple(std::forward<Args>(args)...)]() mutable {
				JobFenceCompletion completion(fence);
				return std::apply([&](auto &&...values) {
					return std::invoke(function, std::forward<decltype(values)>(values)...);
				}, std::move(arguments));
			});
		} catch (...) {
			fence.complete();
			throw;
		}
	}

	template <typename Function, typename... Args>
	auto submit_cancellable(JobCancellationToken token, Function &&function, Args &&...args)
			-> std::future<std::invoke_result_t<Function, JobCancellationToken, Args...>> {
		return submit([token = std::move(token), function = std::forward<Function>(function),
				arguments = std::make_tuple(std::forward<Args>(args)...)]() mutable {
			return std::apply([&](auto &&...values) {
				return std::invoke(function, token, std::forward<decltype(values)>(values)...);
			}, std::move(arguments));
		});
	}

	// Submit a task and return a completion token that can gate later tasks.
	template <typename Function, typename... Args>
	auto submit_task(Function &&function, Args &&...args)
			-> JobTask<std::invoke_result_t<Function, Args...>> {
		return submit_dependent({}, JobPriority::normal, std::forward<Function>(function), std::forward<Args>(args)...);
	}

	// Dependencies are continuations, not worker-side waits: blocked tasks never occupy workers.
	// All dependencies must have been produced by this scheduler to keep shutdown ownership clear.
	template <typename Function, typename... Args>
	auto submit_dependent(const std::vector<JobDependency> &dependencies, JobPriority priority,
			Function &&function, Args &&...args) -> JobTask<std::invoke_result_t<Function, Args...>> {
		using Result = std::invoke_result_t<Function, Args...>;
		for (const JobDependency &dependency : dependencies) {
			if (!dependency.state || dependency.state->owner != this) throw std::invalid_argument("job dependency belongs to another scheduler");
		}
		JobTask<Result> submitted;
		submitted.dependency = JobDependency(this);
		JobDependency completion = submitted.dependency;
		auto registration_failure = std::allocate_shared<std::exception_ptr>(mex::memory::MemoryAllocator<std::exception_ptr>{});
		auto callable = [this, completion, function = std::forward<Function>(function),
				arguments = std::make_tuple(std::forward<Args>(args)...), registration_failure]() mutable -> Result {
			JobDependencyCompletion completion_guard(completion);
			try {
				if (*registration_failure) std::rethrow_exception(*registration_failure);
				if constexpr (std::is_void_v<Result>) {
					std::apply([&](auto &&...values) { std::invoke(function, std::forward<decltype(values)>(values)...); }, std::move(arguments));
					{ std::lock_guard<std::mutex> lock(mutex); ++completed_jobs; }
					return;
				} else {
					Result value = std::apply([&](auto &&...values) { return std::invoke(function, std::forward<decltype(values)>(values)...); }, std::move(arguments));
					{ std::lock_guard<std::mutex> lock(mutex); ++completed_jobs; }
					return value;
				}
			} catch (...) {
				std::lock_guard<std::mutex> lock(mutex);
				++failed_jobs;
				++completed_jobs;
				throw;
			}
		};
		auto task = std::allocate_shared<std::packaged_task<Result()>>(
				mex::memory::MemoryAllocator<std::packaged_task<Result()>>{}, std::move(callable));
		submitted.result = task->get_future();
		std::function<void()> run = [task]() { (*task)(); };
		if (dependencies.empty()) {
			enqueue(priority, std::move(run));
			return submitted;
		}
		auto remaining = std::allocate_shared<std::atomic_size_t>(mex::memory::MemoryAllocator<std::atomic_size_t>{}, dependencies.size());
		auto scheduled = std::allocate_shared<std::atomic_bool>(mex::memory::MemoryAllocator<std::atomic_bool>{}, false);
		{
			std::lock_guard<std::mutex> lock(mutex);
			if (stopping) throw std::runtime_error("JobScheduler is shutting down");
			++submitted_jobs;
			++deferred_jobs;
		}
		try {
			for (const JobDependency &dependency : dependencies) {
				dependency.on_complete([this, remaining, scheduled, priority, run]() mutable {
					if (remaining->fetch_sub(1, std::memory_order_acq_rel) == 1 && !scheduled->exchange(true, std::memory_order_acq_rel)) {
						enqueue_dependent(priority, std::move(run));
					}
				});
			}
		} catch (...) {
			// A callback allocation can fail after earlier dependencies were registered.
			// Fail the returned future and release the deferred slot without violating ordering.
			*registration_failure = std::current_exception();
			if (!scheduled->exchange(true, std::memory_order_acq_rel)) enqueue_dependent(priority, std::move(run));
		}
		return submitted;
	}

	// Worker results may be posted back, then applied on the thread that created the scheduler.
	// Returns false for an empty callback or after shutdown has completed.
	bool post_to_main_thread(std::function<void()> completion);
	std::size_t drain_main_thread_completions(std::size_t maximum = static_cast<std::size_t>(-1));
	void wait_idle();
	void shutdown();
	std::size_t get_worker_count() const;
	std::size_t get_pending_count() const;
	std::size_t get_active_count() const;
	JobSchedulerStats stats() const;
};
