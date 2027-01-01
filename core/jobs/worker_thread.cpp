#include "worker_thread.h"
#include <stdexcept>
WorkerThread::~WorkerThread(){ if(thread_.joinable()){ if(queue_) queue_->close(); thread_.join(); } }
void WorkerThread::start(JobQueue& queue){
    if(thread_.joinable()) throw std::logic_error("WorkerThread already started");
    queue_=&queue; thread_=std::thread([this]{loop();});
}
void WorkerThread::join(){if(thread_.joinable())thread_.join();}
void WorkerThread::loop() noexcept { if(!queue_)return; for(;;){auto job=queue_->wait_pop();if(!job)break;job->run();} }
