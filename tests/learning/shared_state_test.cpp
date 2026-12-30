// Experiments that show how threads interfere with each other and how to
// prevent it. They test C++ concurrency tools, not the engine.
//
// Barriers force the interesting order of events, so the results do not depend
// on lucky timing. None of these tests contains a data race.

#include <gtest/gtest.h>

#include <atomic>
#include <barrier>
#include <mutex>
#include <thread>

namespace {

// Runs work on two threads. A jthread joins when it is destroyed, so both have
// finished when this returns.
template <typename Work>
void run_on_two_threads(const Work& work) {
    const std::jthread first(work);
    const std::jthread second(work);
}

TEST(SharedStateTest, SeparateAtomicStepsLoseAnUpdate) {
    std::atomic<int> counter = 0;
    std::barrier both_have_read(2);

    run_on_two_threads([&] {
        const int seen = counter.load();
        both_have_read.arrive_and_wait();
        counter.store(seen + 1);
    });

    // Two increments, but both started from 0.
    EXPECT_EQ(counter.load(), 1);
}

TEST(SharedStateTest, OneAtomicStepLosesNothing) {
    constexpr int per_thread = 100'000;
    std::atomic<int> counter = 0;

    run_on_two_threads([&] {
        for (int i = 0; i < per_thread; ++i) {
            counter.fetch_add(1);
        }
    });

    EXPECT_EQ(counter.load(), 2 * per_thread);
}

TEST(SharedStateTest, MutexKeepsRelatedValuesConsistent) {
    constexpr int per_thread = 20'000;
    std::mutex mutex;
    int tasks = 0;             // guarded by mutex
    int tokens = 0;            // guarded by mutex; always 5 * tasks
    bool consistent = true;    // guarded by mutex

    run_on_two_threads([&] {
        for (int i = 0; i < per_thread; ++i) {
            const std::scoped_lock lock(mutex);
            consistent = consistent && tokens == 5 * tasks;
            tasks += 1;
            tokens += 5;
        }
    });

    EXPECT_TRUE(consistent);
    EXPECT_EQ(tasks, 2 * per_thread);
    EXPECT_EQ(tokens, 5 * tasks);
}

TEST(SharedStateTest, CheckingThenSpendingCanOverspend) {
    std::atomic<int> budget = 100;
    std::barrier both_have_checked(2);

    run_on_two_threads([&] {
        const bool affordable = budget.load() >= 60;
        both_have_checked.arrive_and_wait();
        if (affordable) {
            budget.fetch_sub(60);
        }
    });

    // Each step is atomic, but the decision was made on an old value.
    EXPECT_EQ(budget.load(), -20);
}

TEST(SharedStateTest, LockingCheckAndSpendTogetherPreventsOverspending) {
    std::mutex mutex;
    int budget = 100;      // guarded by mutex
    int approved = 0;      // guarded by mutex
    std::barrier start_together(2);

    run_on_two_threads([&] {
        start_together.arrive_and_wait();
        const std::scoped_lock lock(mutex);
        if (budget >= 60) {
            budget -= 60;
            ++approved;
        }
    });

    EXPECT_EQ(approved, 1);
    EXPECT_EQ(budget, 40);
}

TEST(SharedStateTest, ScopedLockTakesTwoMutexesWithoutDeadlock) {
    constexpr int transfers = 20'000;
    std::mutex first_mutex;
    std::mutex second_mutex;
    int first = 0;     // guarded by first_mutex
    int second = 0;    // guarded by second_mutex

    {
        // The threads name the mutexes in opposite orders. Locking them one at a
        // time in these orders could leave each thread waiting for the other.
        const std::jthread forward([&] {
            for (int i = 0; i < transfers; ++i) {
                const std::scoped_lock lock(first_mutex, second_mutex);
                --first;
                ++second;
            }
        });
        const std::jthread backward([&] {
            for (int i = 0; i < transfers; ++i) {
                const std::scoped_lock lock(second_mutex, first_mutex);
                --second;
                ++first;
            }
        });
    }

    EXPECT_EQ(first, 0);
    EXPECT_EQ(second, 0);
}

}  // namespace
