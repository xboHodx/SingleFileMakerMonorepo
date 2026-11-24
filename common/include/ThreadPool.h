#pragma once
#include "sfm_prelude.h"

class ThreadPool {
public:
    explicit ThreadPool(size_t thread_count);

    // 提交任务（带返回值）
    template<class F, class... Args>
    auto submit(F&& f, Args&&... args)
        -> std::future<typename std::invoke_result<F, Args...>::type> {

        using return_type = typename std::invoke_result<F, Args...>::type;

        // 打包任务
            // std::packaged_task<R()> 是一个可调用对象，会执行某个函数，并把其结果传给一个 std::future<R>
        auto task = std::make_shared<std::packaged_task<return_type()>>(
            // std::bind(...) 是把函数和参数绑定起来，得到一个无参数的可调用对象
            std::bind(std::forward<F>(f), std::forward<Args>(args)...)
        );

        std::future<return_type> res = task->get_future();

        // 加入任务队列
        {
            std::unique_lock<std::mutex> lock(queue_mutex);
            if (stop)
                throw std::runtime_error("线程池已停止，无法加入新的任务");

            tasks.emplace([task]() { (*task)(); });
        }

        // 唤醒一个等待中的线程来执行刚放入的任务
        condition.notify_one();
        return res;
    }

    // 关闭线程池
    ~ThreadPool();

private:
    std::vector<std::thread> workers;              // 工作线程
    std::queue<std::function<void()>> tasks;       // 任务队列

    std::mutex queue_mutex;
    std::condition_variable condition;
    bool stop;
};

