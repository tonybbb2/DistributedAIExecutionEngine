#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <limits>
#include <mutex>
#include <queue>
#include <stop_token>
#include <thread>
#include <vector>

namespace daee {

inline constexpr std::size_t no_queue_limit = std::numeric_limits<std::size_t>::max();

// A fixed number of threads that run submitted work.
//
// Work starts in the order it was submitted. With more than one thread, it may
// finish in any order.
//
// The destructor finishes all submitted work before it returns, so work that
// never ends blocks it forever.
class ThreadPool {
public:
    // max_queued limits the work that is waiting for a thread; running work does
    // not count. Throws std::invalid_argument if either number is zero, because
    // no work could ever run.
    explicit ThreadPool(std::size_t thread_count, std::size_t max_queued = no_queue_limit);

    // Blocks while the queue is full. This is backpressure: whoever creates work
    // too fast is slowed down to the speed of the pool.
    //
    // Safe to call from any thread, but other threads must not call it once
    // destruction has begun. If the queue has a limit, do not call it from work
    // running on this pool: when every thread waits for space, nobody is left to
    // make any.
    //
    // Work must not be empty and must not let an exception escape: the pool has
    // nowhere to report it, so the program would terminate.
    void submit(std::function<void()> work);

private:
    void run_worker(const std::stop_token& stop);

    const std::size_t max_queued_;

    std::mutex mutex_;
    std::condition_variable_any work_available_;
    std::condition_variable space_available_;
    std::queue<std::function<void()>> queue_;    // guarded by mutex_

    // Must stay last. Members are destroyed in reverse order, so the threads
    // stop and join while the members they use still exist.
    std::vector<std::jthread> workers_;
};

}  // namespace daee
