#include "core/jobs/job_scheduler.h"
#include <cassert>
#include <future>

int main() {
    JobScheduler scheduler(1);
    std::promise<void> started, release;
    auto gate=release.get_future().share();
    auto blocker=scheduler.submit([&]{started.set_value();gate.wait();});
    started.get_future().wait();
    auto job=make_job([]{});
    JobHandle handle=scheduler.submit_job(std::move(job));
    handle.cancel();
    release.set_value();
    blocker.get();
    handle.wait();
    assert(handle.status()==JobHandle::Status::cancelled);
    scheduler.shutdown();
}
