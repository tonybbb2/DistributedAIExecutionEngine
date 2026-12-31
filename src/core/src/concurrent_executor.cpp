#include "daee/core/concurrent_executor.hpp"

#include "call_handler.hpp"

#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace daee {
namespace {

// A task waiting inside the run for a free place.
struct ReadyTask {
    std::size_t priority;    // higher starts first
    std::size_t arrival;     // breaks ties: lower starts first
    TaskIndex index;
};

// std::priority_queue puts the greatest element first, so "less" here means
// "starts later".
struct StartsLater {
    bool operator()(const ReadyTask& a, const ReadyTask& b) const noexcept {
        if (a.priority != b.priority) {
            return a.priority < b.priority;
        }
        return a.arrival > b.arrival;
    }
};

// Equal priorities leave only the arrival order, which is FIFO.
std::vector<std::size_t> priorities(const WorkflowGraph& workflow, SchedulingPolicy policy) {
    if (policy == SchedulingPolicy::longest_chain_first) {
        return longest_chains(workflow);
    }
    return std::vector<std::size_t>(workflow.size(), 0);
}

// The shared state of one workflow run. It lives on the stack of the thread
// that called execute_concurrently(), so it must outlive every task it starts.
//
// Only that thread gives tasks to the pool. Pool threads just record what has
// become ready. If they submitted tasks themselves, they could all end up
// waiting for space in a full queue that only they can empty.
class Run {
public:
    // Every handler the workflow names must exist, and the limit must not be zero.
    Run(const WorkflowGraph& workflow, const HandlerRegistry& handlers, std::string_view input,
        ThreadPool& pool, const ExecutionOptions& options)
        : workflow_(workflow),
          handlers_(handlers),
          input_(input),
          pool_(pool),
          max_active_(options.max_active_tasks),
          priority_(priorities(workflow, options.policy)),
          received_(workflow.size()),
          result_{.outcomes = std::vector<TaskOutcome>(workflow.size())} {}

    // noexcept: if memory runs out here the program ends, because unwinding
    // would destroy state that running tasks still use.
    WorkflowResult run_to_completion() noexcept {
        std::unique_lock lock(mutex_);
        for (TaskIndex index = 0; index < workflow_.size(); ++index) {
            if (workflow_.dependency_count(index) == 0) {
                add_ready(index);
            }
        }
        while (true) {
            task_finished_.wait(lock, [this] { return can_start_task() || active_ == 0; });
            if (!can_start_task()) {
                // Nothing is running and nothing is waiting, so nothing can
                // become ready any more. Tasks that never started keep their
                // initial outcome, skipped.
                return std::move(result_);
            }
            const TaskIndex index = ready_.top().index;
            ready_.pop();
            ++active_;

            // Not under the lock: submit() may block until a running task
            // finishes, and finishing needs the lock.
            lock.unlock();
            pool_.submit([this, index] { run_task(index); });
            lock.lock();
        }
    }

private:
    // Requires mutex_.
    void add_ready(TaskIndex index) {
        ready_.push({.priority = priority_[index], .arrival = arrivals_++, .index = index});
    }

    // Requires mutex_. The limit is at least one, so when nothing is active this
    // is false only if no task is waiting.
    [[nodiscard]] bool can_start_task() const noexcept {
        return active_ < max_active_ && !ready_.empty();
    }

    void run_task(TaskIndex index) {
        const auto& task = workflow_.task(index);
        // No lock needed: the last write to this element happened before the
        // task was submitted, and no other thread uses it afterwards.
        const TaskContext context{.task_id = task.id,
                                  .workflow_input = input_,
                                  .dependency_outputs = std::move(received_[index])};
        // Not under the lock, or only one handler could run at a time.
        finish(index, call_handler(*handlers_.find(task.handler), context));
    }

    void finish(TaskIndex index, TaskResult outcome) noexcept {
        const std::scoped_lock lock(mutex_);
        if (outcome) {
            for (const TaskIndex dependent : workflow_.dependents(index)) {
                auto& inputs = received_[dependent];
                inputs.emplace(workflow_.task(index).id, *outcome);
                // Only the last dependency to finish sees a full set, so each
                // task becomes ready at most once.
                if (inputs.size() == workflow_.dependency_count(dependent)) {
                    add_ready(dependent);
                }
            }
            result_.outcomes[index] = TaskSucceeded{std::move(*outcome)};
        } else {
            result_.outcomes[index] = TaskFailed{std::move(outcome.error().message)};
        }

        --active_;
        // Notify while holding the lock. Otherwise the waiting thread could see
        // that the run is over and destroy this object while it is still in use.
        task_finished_.notify_one();
    }

    const WorkflowGraph& workflow_;
    const HandlerRegistry& handlers_;
    const std::string input_;
    ThreadPool& pool_;
    const std::size_t max_active_;
    const std::vector<std::size_t> priority_;    // indexed by TaskIndex

    std::mutex mutex_;
    std::condition_variable task_finished_;
    // Guarded by mutex_, except where run_task() says otherwise. received_[i]
    // holds the outputs delivered to task i so far.
    std::vector<std::unordered_map<TaskId, std::string>> received_;
    // All guarded by mutex_.
    std::priority_queue<ReadyTask, std::vector<ReadyTask>, StartsLater> ready_;
    std::size_t arrivals_ = 0;    // how many tasks have become ready so far
    std::size_t active_ = 0;      // tasks given to the pool and not finished
    WorkflowResult result_;
};

}  // namespace

std::expected<WorkflowResult, MissingHandler> execute_concurrently(const WorkflowGraph& workflow,
                                                                   const HandlerRegistry& handlers,
                                                                   std::string_view input,
                                                                   ThreadPool& pool,
                                                                   const ExecutionOptions& options) {
    if (options.max_active_tasks == 0) {
        throw std::invalid_argument("a workflow run needs room for at least one active task");
    }
    if (const auto checked = handlers.check(workflow); !checked) {
        return std::unexpected(checked.error());
    }
    return Run(workflow, handlers, input, pool, options).run_to_completion();
}

}  // namespace daee
