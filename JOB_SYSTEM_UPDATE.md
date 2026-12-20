# Job System update

This update preserves the existing `JobScheduler` implementation and its integrations with `SceneTree` and the asynchronous import pipeline. The scheduler remains the central execution service; the added components provide reusable job primitives and a standalone queue/worker pair for specialized subsystems.

## Added under `core/jobs/`

- `job.h/.cpp`: abstract job, callable job factory, execution status and exception capture.
- `job_id.h`: unique, thread-safe job identifiers.
- `job_priority.h`: shared priority enum used by the scheduler and queue.
- `job_queue.h/.cpp`: thread-safe priority queue with FIFO ordering within a priority and close/drain behavior.
- `job_scheduler.h/.cpp`: retained existing worker-pool scheduler; added configuration constructor and `submit_job` integration.
- `worker_thread.h/.cpp`: worker consuming the reusable `JobQueue`.
- `job_dependency.h/.cpp` and `job_fence.h/.cpp`: public modular include points for the scheduler-owned dependency and fence implementations. Their state and worker-context checks remain centralized in `JobScheduler`.
- `job_handle.h`: observable job ID/status, cancellation request, wait and exception rethrow.
- `job_system_config.h/.cpp`: worker count, queue capacity and priority-aging options.

## Tests

- Existing `tests/jobs/test_job_scheduler.cpp` extended to exercise `JobQueue`, `WorkerThread`, configuration construction and `submit_job`.
- Added `tests/jobs/test_job_dependencies.cpp`.
- Added `tests/jobs/test_job_cancellation.cpp`.
- CMake registers the two additional test executables; the recursive source glob already includes all `core/jobs/*.cpp` files.

## Validation performed

- All translation units in `core/jobs/` and `tests/jobs/` compiled individually with GCC in C++23 mode.
- All three job test executables linked against the job system and the existing memory manager/allocation tracker, then ran successfully.
- This is not a full project CMake build and not an MSVC/Visual Studio build. Run the project build and CTest on the target Windows environment to verify the complete dependency graph.
