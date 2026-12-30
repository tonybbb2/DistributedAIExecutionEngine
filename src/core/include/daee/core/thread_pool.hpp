#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <stop_token>
#include <thread>
#include <vector>

namespace daee {

// A fixed number of threads that run submitted work.
//
// Work starts in the order it was submitted. With more than one thread, it may
// finish in any order. The queue has no size limit.
//
// The destructor finishes all submitted work before it returns, so work that
// never ends blocks it forever.
class ThreadPool {
public:
    // Throws std::invalid_argument if thread_count is zero, because submitted
    // work would never run.
    explicit ThreadPool(std::size_t thread_count);

    // Safe to call from any thread, including from work running on this pool.
    // Other threads must not call it once destruction has begun.
    //
    // Work must not be empty and must not let an exception escape: the pool has
    // nowhere to report it, so the program would terminate.
    void submit(std::function<void()> work);

private:
    void run_worker(const std::stop_token& stop);

    std::mutex mutex_;
    std::condition_variable_any work_available_;
    std::queue<std::function<void()>> queue_;    // guarded by mutex_

    // Must stay last. Members are destroyed in reverse order, so the threads
    // stop and join while the members they use still exist.
    std::vector<std::jthread> workers_;
};

}  // namespace daee
