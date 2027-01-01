#include "core/jobs/job_scheduler.h"
#include "core/jobs/job_queue.h"
#include "core/jobs/worker_thread.h"
#include "core/memory/memory_manager.h"

#include <atomic>
#include <cassert>
#include <future>
#include <mutex>
#include <stdexcept>
#include <vector>

int main() {
	JobScheduler scheduler(2);
	std::atomic<int> total = 0;
	std::vector<std::future<int>> results;
	for (int i = 0; i < 100; ++i) {
		results.push_back(scheduler.submit([&total, i]() {
			total.fetch_add(1, std::memory_order_relaxed);
			return i * i;
		}));
	}
	for (int i = 0; i < 100; ++i) {
		assert(results[static_cast<std::size_t>(i)].get() == i * i);
	}
	scheduler.wait_idle();
	assert(total.load(std::memory_order_relaxed) == 100);
	assert(scheduler.get_pending_count() == 0);
	assert(scheduler.get_active_count() == 0);

	auto failed = scheduler.submit([]() -> int {
		throw std::runtime_error("expected job failure");
	});
	bool exception_received = false;
	try {
		(void)failed.get();
	} catch (const std::runtime_error &) {
		exception_received = true;
	}
	assert(exception_received);
	auto scheduler_stats=scheduler.stats();
	assert(scheduler_stats.submitted==101&&scheduler_stats.completed==101&&scheduler_stats.failed==1);

	JobFence fence;
	auto fenced=scheduler.submit_fenced(fence, []() { return 42; });
	fence.wait();
	assert(fence.pending()==0&&fenced.get()==42);
	auto fenced_failure=scheduler.submit_fenced(fence, []() -> int { throw std::runtime_error("fenced failure"); });
	bool fenced_exception=false;
	try { (void)fenced_failure.get(); } catch(const std::runtime_error &) { fenced_exception=true; }
	assert(fenced_exception&&fence.pending()==0);

	std::atomic<int> main_thread_value=0;
	auto posted=scheduler.submit([&scheduler,&main_thread_value]() {
		scheduler.post_to_main_thread([&main_thread_value]() { main_thread_value.store(1,std::memory_order_release); });
		return scheduler.drain_main_thread_completions();
	});
	assert(posted.get()==0);
	assert(main_thread_value.load(std::memory_order_acquire)==0);
	assert(scheduler.drain_main_thread_completions(1)==1);
	assert(main_thread_value.load(std::memory_order_acquire)==1);
	auto self_wait=scheduler.submit([&scheduler]() {
		try { scheduler.wait_idle(); } catch(const std::logic_error &) { return true; }
		return false;
	});
	assert(self_wait.get());

	const auto tracked_baseline=mex::memory::MemoryManager::stats().bytes_live;
	{
		auto tracked=scheduler.submit([]() { return 7; });
		assert(tracked.get()==7);
	}
	scheduler.wait_idle();
	assert(mex::memory::MemoryManager::stats().bytes_live==tracked_baseline);

	JobScheduler priority_scheduler(1);
	std::promise<void> priority_started;
	std::promise<void> release_priority;
	auto priority_gate=release_priority.get_future().share();
	auto priority_blocker=priority_scheduler.submit([&]() { priority_started.set_value(); priority_gate.wait(); });
	priority_started.get_future().wait();
	std::vector<int> order;
	std::mutex order_mutex;
	auto low=priority_scheduler.submit_with_priority(JobPriority::low,[&]() { std::lock_guard<std::mutex> lock(order_mutex);order.push_back(1); });
	auto high=priority_scheduler.submit_with_priority(JobPriority::high,[&]() { std::lock_guard<std::mutex> lock(order_mutex);order.push_back(2); });
	release_priority.set_value();
	priority_blocker.get();high.get();low.get();
	assert(order.size()==2&&order[0]==2&&order[1]==1);
	priority_scheduler.shutdown();

	JobScheduler dependency_scheduler(2);
	std::promise<void> release_task;
	auto task_gate=release_task.get_future().share();
	auto first_task=dependency_scheduler.submit_task([&]() { task_gate.wait(); return 20; });
	std::atomic<int> dependent_ran=0;
	std::vector<JobDependency> dependencies{first_task.dependency};
	auto dependent_task=dependency_scheduler.submit_dependent(dependencies,JobPriority::high,[&]() { dependent_ran.store(1,std::memory_order_release); return 22; });
	assert(dependent_ran.load(std::memory_order_acquire)==0);
	release_task.set_value();
	assert(first_task.result.get()==20&&dependent_task.result.get()==22);
	assert(dependent_ran.load(std::memory_order_acquire)==1);
	auto failed_dependency=dependency_scheduler.submit_task([]() -> int { throw std::runtime_error("upstream failed"); });
	auto after_failure=dependency_scheduler.submit_dependent(std::vector<JobDependency>{failed_dependency.dependency},JobPriority::normal,[]() { return 9; });
	bool upstream_error=false;try { (void)failed_dependency.result.get(); } catch(const std::runtime_error &) { upstream_error=true; }
	assert(upstream_error&&after_failure.result.get()==9);
	dependency_scheduler.wait_idle();
	assert(dependency_scheduler.stats().pending==0);
	JobFence dependency_fence;
	std::promise<void> dependency_started;
	std::promise<void> release_dependency;
	auto dependency_gate=release_dependency.get_future().share();
	auto dependency=dependency_scheduler.submit_fenced(dependency_fence,[&]() { dependency_started.set_value();dependency_gate.wait(); });
	dependency_started.get_future().wait();
	auto forbidden_wait=dependency_scheduler.submit([dependency_fence]() {
		try { dependency_fence.wait(); } catch(const std::logic_error &) { return true; }
		return false;
	});
	assert(forbidden_wait.get());
	release_dependency.set_value();dependency.get();dependency_fence.wait();
	dependency_scheduler.shutdown();

	JobScheduler cancellable_scheduler(1);
	std::promise<void> blocker_started;
	std::promise<void> release_blocker;
	auto release_signal = release_blocker.get_future().share();
	auto blocker = cancellable_scheduler.submit([&]() {
		blocker_started.set_value();
		release_signal.wait();
	});
	blocker_started.get_future().wait();
	JobCancellationSource cancellation;
	auto cancellable = cancellable_scheduler.submit_cancellable(cancellation.token(),
		[](JobCancellationToken token) { return token.is_cancelled(); });
	cancellation.cancel();
	release_blocker.set_value();
	blocker.get();
	assert(cancellable.get());
	cancellable_scheduler.shutdown();

	std::atomic<int> shutdown_completion = 0;
	assert(scheduler.post_to_main_thread([&shutdown_completion]() { shutdown_completion.store(1, std::memory_order_release); }));
	scheduler.shutdown();
	assert(scheduler.drain_main_thread_completions() == 1);
	assert(shutdown_completion.load(std::memory_order_acquire) == 1);
	assert(!scheduler.post_to_main_thread([]() {}));
	bool rejected_after_shutdown=false;
	try { (void)scheduler.submit([]() {}); } catch(const std::runtime_error &) { rejected_after_shutdown=true; }
	assert(rejected_after_shutdown);

	JobScheduler shutdown_scheduler(1);
	std::promise<void> shutdown_job_started;
	std::promise<void> release_shutdown_job;
	auto shutdown_gate = release_shutdown_job.get_future().share();
	std::atomic<int> shutdown_posted = 0;
	auto finishing_job = shutdown_scheduler.submit([&]() {
		shutdown_job_started.set_value();
		shutdown_gate.wait();
		return shutdown_scheduler.post_to_main_thread([&shutdown_posted]() {
			shutdown_posted.store(1, std::memory_order_release);
		});
	});
	shutdown_job_started.get_future().wait();
	std::thread release_thread([&release_shutdown_job]() { release_shutdown_job.set_value(); });
	shutdown_scheduler.shutdown();
	release_thread.join();
	assert(finishing_job.get());
	assert(shutdown_scheduler.drain_main_thread_completions() == 1);
	assert(shutdown_posted.load(std::memory_order_acquire) == 1);
	assert(!shutdown_scheduler.post_to_main_thread([]() {}));
	// Standalone queue/worker primitives are also available for specialized subsystems.
	JobQueue queue;
	std::atomic<int> worker_result{0};
	WorkerThread worker(queue);
	assert(queue.push(make_job([&worker_result]() { worker_result.store(5); }, JobPriority::high)));
	while (worker_result.load(std::memory_order_acquire) != 5) std::this_thread::yield();
	queue.close();
	worker.join();

	JobSystemConfig config;
	config.worker_count = 1;
	JobScheduler configured_scheduler(config);
	auto direct_job = configured_scheduler.submit_job(make_job([&worker_result]() { worker_result.store(9); }));
	direct_job.wait();
	assert(direct_job.status() == JobHandle::Status::completed);
	assert(worker_result.load(std::memory_order_acquire) == 9);
	return 0;
}
