#include "job_scheduler.h"

#include <algorithm>

namespace {
thread_local JobScheduler *current_worker_scheduler = nullptr;
}

void JobDependency::on_complete(std::function<void()> p_continuation) const {
	if (!state) throw std::invalid_argument("invalid job dependency");
	bool run_now = false;
	{
		std::lock_guard<std::mutex> lock(state->mutex);
		if (state->completed) run_now = true;
		else state->continuations.push_back(std::move(p_continuation));
	}
	if (run_now) p_continuation();
}

void JobDependency::complete() const noexcept {
	if (!state) return;
	std::vector<std::function<void()>, mex::memory::MemoryAllocator<std::function<void()>>> continuations;
	try {
		{
			std::lock_guard<std::mutex> lock(state->mutex);
			if (state->completed) return;
			state->completed = true;
			continuations.swap(state->continuations);
		}
		for (auto &continuation : continuations) {
			try { continuation(); } catch (...) { /* signal every continuation even if one fails */ }
		}
	} catch (...) {
		// Completion is used by scope guards during exception unwinding.
	}
}

bool JobDependency::is_completed() const noexcept {
	if (!state) return false;
	std::lock_guard<std::mutex> lock(state->mutex);
	return state->completed;
}

void JobFence::add() {
	std::lock_guard<std::mutex> lock(state->mutex);
	++state->pending;
}

void JobFence::complete() noexcept {
	try {
		std::lock_guard<std::mutex> lock(state->mutex);
		if (state->pending > 0 && --state->pending == 0) state->changed.notify_all();
	} catch (...) {
		// A fence guard runs during unwinding; never replace a job exception with a lock error.
	}
}

void JobFence::wait() const {
	std::unique_lock<std::mutex> lock(state->mutex);
	if (state->pending != 0 && current_worker_scheduler) {
		throw std::logic_error("a worker cannot block on a pending JobFence; wait from the coordinating thread");
	}
	state->changed.wait(lock, [this]() { return state->pending == 0; });
}

std::size_t JobFence::pending() const noexcept {
	std::lock_guard<std::mutex> lock(state->mutex);
	return state->pending;
}

JobScheduler::JobScheduler(std::size_t worker_count) : main_thread_id(std::this_thread::get_id()) {
#if !defined(__EMSCRIPTEN__)
	if (worker_count == 0) {
		const unsigned int hardware_threads = std::thread::hardware_concurrency();
		worker_count = hardware_threads > 1 ? std::min<std::size_t>(hardware_threads - 1, 16) : 1;
	}
	workers.reserve(worker_count);
	try {
		for (std::size_t i = 0; i < worker_count; ++i) workers.emplace_back([this]() { worker_loop(); });
	} catch (...) {
		{
			std::lock_guard<std::mutex> lock(mutex);
			stopping = true;
		}
		work_available.notify_all();
		for (std::thread &worker : workers) if (worker.joinable()) worker.join();
		throw;
	}
#else
	(void)worker_count;
#endif
}

JobScheduler::JobScheduler(const JobSystemConfig &config) : JobScheduler(config.worker_count) {
    max_queued_jobs = config.max_queued_jobs;
    enable_priority_aging = config.enable_priority_aging;
    priority_aging_interval_ms = config.priority_aging_interval_ms == 0 ? 1 : config.priority_aging_interval_ms;
}

JobHandle JobScheduler::submit_job(std::unique_ptr<Job> job) {
    if (!job) return {};
    JobHandle handle = job->handle();
    const JobPriority priority = job->priority();
    auto owned = std::shared_ptr<Job>(std::move(job));
    enqueue(priority, [this, owned]() {
        owned->run();
        std::lock_guard<std::mutex> lock(mutex);
        ++completed_jobs;
        if (owned->handle().status() == JobHandle::Status::failed) ++failed_jobs;
    });
    return handle;
}

JobScheduler::~JobScheduler() { shutdown(); }

void JobScheduler::enqueue(JobPriority priority, std::function<void()> job) {
#if defined(__EMSCRIPTEN__)
	{
		std::lock_guard<std::mutex> lock(mutex);
		if (stopping) throw std::runtime_error("JobScheduler is shutting down");
		++submitted_jobs;
		++active_jobs;
	}
	job();
	{
		std::lock_guard<std::mutex> lock(mutex);
		--active_jobs;
		idle.notify_all();
	}
#else
	{
		std::lock_guard<std::mutex> lock(mutex);
		if (stopping) throw std::runtime_error("JobScheduler is shutting down");
		if (max_queued_jobs != 0 && jobs.size() >= max_queued_jobs)
			throw std::length_error("JobScheduler queue capacity reached");
		jobs.push_back({ priority, next_sequence++, std::chrono::steady_clock::now(), std::move(job) });
		++submitted_jobs;
	}
	work_available.notify_one();
#endif
}

void JobScheduler::worker_loop() {
	current_worker_scheduler = this;
	for (;;) {
		std::function<void()> job;
		{
			std::unique_lock<std::mutex> lock(mutex);
			work_available.wait(lock, [this]() { return !jobs.empty() || (stopping && deferred_jobs == 0); });
			if (stopping && jobs.empty() && deferred_jobs == 0) { current_worker_scheduler = nullptr; return; }
			const auto now = std::chrono::steady_clock::now();
			auto best = jobs.begin();
			auto score = [this, now](const JobItem &item) {
				if (!enable_priority_aging) return static_cast<std::int64_t>(item.priority);
				const auto waited_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - item.queued_at).count();
				return static_cast<std::int64_t>(item.priority) + waited_ms / priority_aging_interval_ms;
			};
			for (auto it = jobs.begin() + 1; it != jobs.end(); ++it) {
				if (score(*it) > score(*best) || (score(*it) == score(*best) && it->sequence < best->sequence)) best = it;
			}
			job = std::move(best->run);
			jobs.erase(best);
			++active_jobs;
		}
		try { job(); } catch (...) { /* packaged_task forwards exceptions to the future */ }
		job = {}; // release task captures before reporting the worker as idle
		{
			std::lock_guard<std::mutex> lock(mutex);
			--active_jobs;
			if (jobs.empty() && active_jobs == 0 && deferred_jobs == 0) idle.notify_all();
			if (stopping && jobs.empty() && deferred_jobs == 0) work_available.notify_all();
		}
	}
}

void JobScheduler::enqueue_dependent(JobPriority priority, std::function<void()> job) {
#if defined(__EMSCRIPTEN__)
	{
		std::lock_guard<std::mutex> lock(mutex);
		if (deferred_jobs > 0) --deferred_jobs;
		++active_jobs;
	}
	try { job(); } catch (...) {}
	{
		std::lock_guard<std::mutex> lock(mutex);
		--active_jobs;
		if (jobs.empty() && active_jobs == 0 && deferred_jobs == 0) idle.notify_all();
	}
#else
	bool execute_inline = false;
	{
		std::lock_guard<std::mutex> lock(mutex);
		if (deferred_jobs > 0) --deferred_jobs;
		try {
			jobs.push_back({ priority, next_sequence++, std::chrono::steady_clock::now(), std::move(job) });
		} catch (...) {
			++active_jobs;
			execute_inline = true;
		}
	}
	if (execute_inline) {
		try { job(); } catch (...) {}
		std::lock_guard<std::mutex> lock(mutex);
		--active_jobs;
		if (jobs.empty() && active_jobs == 0 && deferred_jobs == 0) idle.notify_all();
		return;
	}
	work_available.notify_one();
#endif
}

bool JobScheduler::post_to_main_thread(std::function<void()> completion) {
	if (!completion) return false;
	std::lock_guard<std::mutex> lock(mutex);
	if (shutdown_complete) return false;
	main_thread_completions.push_back(std::move(completion));
	return true;
}

std::size_t JobScheduler::drain_main_thread_completions(std::size_t maximum) {
	if (std::this_thread::get_id() != main_thread_id || maximum == 0) return 0;
	std::size_t count = 0;
	while (count < maximum) {
		std::function<void()> completion;
		{
			std::lock_guard<std::mutex> lock(mutex);
			if (main_thread_completions.empty()) break;
			completion = std::move(main_thread_completions.front());
			main_thread_completions.erase(main_thread_completions.begin());
		}
		try { completion(); } catch (...) { /* one callback must not block later completions */ }
		++count;
	}
	return count;
}

void JobScheduler::wait_idle() {
 if (current_worker_scheduler == this) throw std::logic_error("wait_idle cannot block one of its own workers");
#if !defined(__EMSCRIPTEN__)
	std::unique_lock<std::mutex> lock(mutex);
	idle.wait(lock, [this]() { return jobs.empty() && active_jobs == 0 && deferred_jobs == 0; });
#endif
}

void JobScheduler::shutdown() {
	if (current_worker_scheduler == this) throw std::logic_error("shutdown cannot join the calling worker");
	std::lock_guard<std::mutex> shutdown_lock(shutdown_mutex);
#if !defined(__EMSCRIPTEN__)
	{
		std::lock_guard<std::mutex> lock(mutex);
		stopping = true;
	}
	work_available.notify_all();
	for (std::thread &worker : workers) if (worker.joinable()) worker.join();
	{
		std::lock_guard<std::mutex> lock(mutex);
		workers.clear();
		shutdown_complete = true;
		if (jobs.empty() && active_jobs == 0 && deferred_jobs == 0) idle.notify_all();
	}
#else
	std::lock_guard<std::mutex> lock(mutex);
	stopping = true;
	shutdown_complete = true;
#endif
}

std::size_t JobScheduler::get_worker_count() const {
	std::lock_guard<std::mutex> lock(mutex);
	return workers.size();
}

std::size_t JobScheduler::get_pending_count() const { std::lock_guard<std::mutex> lock(mutex); return jobs.size() + deferred_jobs; }
std::size_t JobScheduler::get_active_count() const { std::lock_guard<std::mutex> lock(mutex); return active_jobs; }

JobSchedulerStats JobScheduler::stats() const {
	std::lock_guard<std::mutex> lock(mutex);
	return { submitted_jobs, completed_jobs, failed_jobs, jobs.size() + deferred_jobs, active_jobs, workers.size() };
}
