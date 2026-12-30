#include "daee/core/thread_pool.hpp"

#include <stdexcept>
#include <utility>

namespace daee {

ThreadPool::ThreadPool(std::size_t thread_count) {
    if (thread_count == 0) {
        throw std::invalid_argument("a thread pool needs at least one thread");
    }

    // If starting a thread fails, the ones already started are stopped and
    // joined by their destructors.
    workers_.reserve(thread_count);
    for (std::size_t i = 0; i < thread_count; ++i) {
        workers_.emplace_back([this](const std::stop_token& stop) { run_worker(stop); });
    }
}

void ThreadPool::submit(std::function<void()> work) {
    {
        const std::scoped_lock lock(mutex_);
        queue_.push(std::move(work));
    }
    // Notify after unlocking, so the woken thread can take the lock at once.
    work_available_.notify_one();
}

void ThreadPool::run_worker(const std::stop_token& stop) {
    while (true) {
        std::function<void()> work;
        {
            std::unique_lock lock(mutex_);
            // Sleeps until there is work or a stop request. Returns false only
            // when stopping with an empty queue, so queued work is never lost.
            if (!work_available_.wait(lock, stop, [this] { return !queue_.empty(); })) {
                return;
            }
            work = std::move(queue_.front());
            queue_.pop();
        }
        // Run without the lock. Holding it would allow only one item at a time.
        work();
    }
}

}  // namespace daee
