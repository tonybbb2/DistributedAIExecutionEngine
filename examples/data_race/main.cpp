// Counts to the same total in three ways. The first contains a data race ON
// PURPOSE, which is undefined behavior: never copy it into real code. It exists
// to be observed and to confirm that ThreadSanitizer detects races.

#include <atomic>
#include <iostream>
#include <mutex>
#include <thread>

namespace {

constexpr int per_thread = 1'000'000;

template <typename Increment>
void count_on_two_threads(Increment increment) {
    const auto work = [&increment] {
        for (int i = 0; i < per_thread; ++i) {
            increment();
        }
    };
    const std::jthread first(work);
    const std::jthread second(work);
}

}  // namespace

int main() {
    int unprotected = 0;
    count_on_two_threads([&] { ++unprotected; });

    std::atomic<int> atomic = 0;
    count_on_two_threads([&] { atomic.fetch_add(1); });

    std::mutex mutex;
    int locked = 0;
    count_on_two_threads([&] {
        const std::scoped_lock lock(mutex);
        ++locked;
    });

    std::cout << "expected:    " << 2 * per_thread << '\n'
              << "unprotected: " << unprotected << '\n'
              << "atomic:      " << atomic.load() << '\n'
              << "mutex:       " << locked << '\n';
}
