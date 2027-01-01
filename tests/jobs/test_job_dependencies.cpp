#include "core/jobs/job_scheduler.h"
#include <atomic>
#include <cassert>
#include <future>
#include <vector>

int main() {
    JobScheduler scheduler(2);
    std::promise<void> release;
    auto gate=release.get_future().share();
    auto first=scheduler.submit_task([gate]{gate.wait();return 40;});
    std::atomic<int> observed{0};
    auto second=scheduler.submit_dependent(std::vector<JobDependency>{first.dependency},JobPriority::high,[&]{observed.store(42);return 2;});
    assert(observed.load()==0);
    release.set_value();
    assert(first.result.get()==40);
    assert(second.result.get()==2);
    assert(observed.load()==42);
    assert(first.dependency.is_completed() && second.dependency.is_completed());
    scheduler.wait_idle();
}
