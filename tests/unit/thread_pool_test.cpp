#include "daee/core/thread_pool.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <barrier>
#include <latch>
#include <mutex>
#include <numeric>
#include <semaphore>
#include <set>
#include <stdexcept>
#include <thread>
#include <vector>

namespace {

using daee::ThreadPool;

// Leaving a pool's scope finishes its work, so results are checked after it.

TEST(ThreadPoolTest, RunsEveryItemExactlyOnce) {
    std::vector<std::atomic<int>> runs(1'000);
    {
        ThreadPool pool(4);
        for (auto& count : runs) {
            pool.submit([&count] { count.fetch_add(1); });
        }
    }
    for (const auto& count : runs) {
        EXPECT_EQ(count.load(), 1);
    }
}

TEST(ThreadPoolTest, RunsAsManyItemsAtOnceAsItHasThreads) {
    constexpr int threads = 4;
    std::barrier all_running(threads);
    std::atomic<int> finished = 0;
    {
        ThreadPool pool(threads);
        for (int i = 0; i < threads; ++i) {
            // Passes the barrier only if all four items are running together.
            pool.submit([&] {
                all_running.arrive_and_wait();
                finished.fetch_add(1);
            });
        }
    }
    EXPECT_EQ(finished.load(), threads);
}

TEST(ThreadPoolTest, UsesOnlyItsOwnFixedSetOfThreads) {
    std::mutex mutex;
    std::set<std::thread::id> seen;    // guarded by mutex
    {
        ThreadPool pool(3);
        for (int i = 0; i < 1'000; ++i) {
            pool.submit([&] {
                const std::scoped_lock lock(mutex);
                seen.insert(std::this_thread::get_id());
            });
        }
    }
    EXPECT_LE(seen.size(), 3U);
    EXPECT_FALSE(seen.contains(std::this_thread::get_id()));
}

TEST(ThreadPoolTest, OneThreadRunsItemsInSubmissionOrder) {
    std::vector<int> order;    // used only by the pool's single thread
    {
        ThreadPool pool(1);
        for (int i = 0; i < 100; ++i) {
            pool.submit([&order, i] { order.push_back(i); });
        }
    }
    std::vector<int> expected(100);
    std::iota(expected.begin(), expected.end(), 0);
    EXPECT_EQ(order, expected);
}

TEST(ThreadPoolTest, WakesUpForWorkAfterBeingIdle) {
    std::binary_semaphore done(0);
    ThreadPool pool(2);
    for (int round = 0; round < 100; ++round) {
        pool.submit([&done] { done.release(); });
        done.acquire();
    }
}

TEST(ThreadPoolTest, AcceptsWorkFromSeveralThreads) {
    std::atomic<int> finished = 0;
    {
        ThreadPool pool(4);
        std::vector<std::jthread> submitters;
        for (int i = 0; i < 4; ++i) {
            submitters.emplace_back([&] {
                for (int j = 0; j < 1'000; ++j) {
                    pool.submit([&finished] { finished.fetch_add(1); });
                }
            });
        }
    }
    EXPECT_EQ(finished.load(), 4'000);
}

TEST(ThreadPoolTest, FinishesQueuedWorkBeforeDestruction) {
    constexpr int items = 10'000;
    std::atomic<int> finished = 0;
    std::latch everything_queued(1);
    {
        ThreadPool pool(1);
        pool.submit([&] { everything_queued.wait(); });
        for (int i = 0; i < items; ++i) {
            pool.submit([&finished] { finished.fetch_add(1); });
        }
        everything_queued.count_down();
    }
    EXPECT_EQ(finished.load(), items);
}

TEST(ThreadPoolTest, RunningWorkCanSubmitMoreWork) {
    bool second_ran = false;    // read only after the pool has joined
    {
        ThreadPool pool(1);
        pool.submit([&] { pool.submit([&] { second_ran = true; }); });
    }
    EXPECT_TRUE(second_ran);
}

TEST(ThreadPoolTest, StopsWhenItNeverReceivedWork) {
    const ThreadPool pool(4);
}

TEST(ThreadPoolTest, RejectsZeroThreads) {
    EXPECT_THROW(ThreadPool(0), std::invalid_argument);
}

TEST(ThreadPoolTest, RejectsAQueueWithoutRoom) {
    EXPECT_THROW(ThreadPool(1, 0), std::invalid_argument);
}

TEST(ThreadPoolTest, QueueFillsToItsLimitButNotBeyond) {
    constexpr int items = 2'000;
    constexpr int max_queued = 3;
    std::atomic<int> accepted = 0;
    std::atomic<int> violations = 0;
    int started = 0;    // used only by the pool's single thread
    {
        ThreadPool pool(1, max_queued);
        for (int i = 0; i < items; ++i) {
            pool.submit([&] {
                ++started;
                // Everything accepted has either started or is in the queue, so
                // this is the count when the queue is full.
                const int full = std::min(started + max_queued, items);
                while (accepted.load() < full) {
                    std::this_thread::yield();
                }
                // Give the submitter a chance to go too far.
                for (int j = 0; j < 20; ++j) {
                    std::this_thread::yield();
                }
                if (accepted.load() > full) {
                    violations.fetch_add(1);
                }
            });
            accepted.fetch_add(1);
        }
    }
    EXPECT_EQ(violations.load(), 0);
    EXPECT_EQ(started, items);
}

TEST(ThreadPoolTest, BlockedSubmittersAllContinue) {
    std::atomic<int> finished = 0;
    {
        ThreadPool pool(2, 1);
        std::vector<std::jthread> submitters;
        for (int i = 0; i < 4; ++i) {
            submitters.emplace_back([&] {
                for (int j = 0; j < 1'000; ++j) {
                    pool.submit([&finished] { finished.fetch_add(1); });
                }
            });
        }
    }
    EXPECT_EQ(finished.load(), 4'000);
}

}  // namespace
