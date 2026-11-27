#include "sfm_prelude.h"
#include "ThreadPool.h"


ThreadPool::ThreadPool(size_t thread_count) {
    // hardware_concurrency() 可能返回 0；至少留一个线程，避免 submit 后永远没人取任务
    if (thread_count == 0)
        thread_count = 1;

    for (size_t i = 0; i < thread_count; ++i) {
        workers.emplace_back([this](std::stop_token stoken) {
            while (true) {
                std::function<void()> task;

                // 取任务；stop 被请求后如果队列还有任务，会先做完再退出
                {
                    std::unique_lock lock(this->queue_mutex);
                    if (!this->condition.wait(lock, stoken, [this] {
                            return !this->tasks.empty();
                        }))
                        return;

                    task = std::move(this->tasks.front());
                    this->tasks.pop();
                }

                // 执行任务
                task();
            }
        });
    }
}

ThreadPool::~ThreadPool()
{
    {
        std::lock_guard lock(queue_mutex);
        stop_requested = true;
    }

    // jthread 的 stop_token 会唤醒 condition_variable_any 的 wait，worker 自行退出
    for (std::jthread& worker : workers)
        worker.request_stop();

    condition.notify_all();

    // 显式 join：保证 queue_mutex / tasks 还活着的时候 worker 已经结束
    workers.clear();
}
