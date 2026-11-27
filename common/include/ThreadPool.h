#pragma once
#include "sfm_prelude.h"

// 线程池 (C++20)
//   - std::jthread + std::stop_token 取代手写的 bool stop / join 流程
//   - std::condition_variable_any 支持带 stop_token 的 wait
//   - std::bind_front 取代 std::bind (bind 对重载/引用语义不友好)
//   - requires std::invocable 让模板实参错误在调用点就报出来
class ThreadPool {
public:
    explicit ThreadPool(size_t thread_count = std::thread::hardware_concurrency());

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    // 提交任务（带返回值）
    template<class F, class... Args>
        requires std::invocable<F, Args...>
    auto submit(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<F, Args...>> {

        using return_type = std::invoke_result_t<F, Args...>;

        // 打包任务
        // std::packaged_task<R()> 是一个可调用对象，会执行某个函数，并把其结果传给一个 std::future<R>
        auto task = std::make_shared<std::packaged_task<return_type()>>(
            std::bind_front(std::forward<F>(f), std::forward<Args>(args)...)
        );

        std::future<return_type> res = task->get_future();

        // 加入任务队列
        {
            std::lock_guard lock(queue_mutex);
            if (stop_requested)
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
    std::queue<std::function<void()>> tasks;       // 任务队列

    std::mutex queue_mutex;
    std::condition_variable_any condition;         // 支持 wait(lock, stop_token, pred)
    bool stop_requested = false;

    // 最后声明: 成员按声明逆序析构, 保证 jthread 先 join 再销毁队列/锁
    std::vector<std::jthread> workers;             // 工作线程
};
