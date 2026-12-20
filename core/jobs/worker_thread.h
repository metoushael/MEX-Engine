#pragma once
#include "job_queue.h"
#include <thread>

class WorkerThread final {
    JobQueue* queue_=nullptr;
    std::thread thread_;
    void loop() noexcept;
public:
    WorkerThread()=default;
    explicit WorkerThread(JobQueue& queue) { start(queue); }
    ~WorkerThread();
    WorkerThread(const WorkerThread&)=delete;
    WorkerThread& operator=(const WorkerThread&)=delete;
    void start(JobQueue& queue);
    void join();
    bool joinable() const noexcept { return thread_.joinable(); }
};
