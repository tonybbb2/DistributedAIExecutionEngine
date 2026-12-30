#include "daee/core/concurrent_executor.hpp"

#include "call_handler.hpp"

#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace daee {
namespace {

// The shared state of one workflow run. It lives on the stack of the thread
// that called execute_concurrently(), so it must outlive every task it starts.
class Run {
public:
    // Every handler the workflow names must exist.
    Run(const WorkflowGraph& workflow, const HandlerRegistry& handlers, std::string_view input,
        ThreadPool& pool)
        : workflow_(workflow),
          handlers_(handlers),
          input_(input),
          pool_(pool),
          received_(workflow.size()),
          result_{.outcomes = std::vector<TaskOutcome>(workflow.size())} {}

    WorkflowResult wait_for_result() {
        std::unique_lock lock(mutex_);
        for (TaskIndex index = 0; index < workflow_.size(); ++index) {
            if (workflow_.dependency_count(index) == 0) {
                start(index);
            }
        }
        all_done_.wait(lock, [this] { return active_ == 0; });
        return std::move(result_);
    }

private:
    // Requires mutex_. noexcept: if memory runs out here the program ends,
    // because unwinding would destroy state that running tasks still use.
    void start(TaskIndex index) noexcept {
        ++active_;
        pool_.submit([this, index] { run_task(index); });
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
                // task starts at most once.
                if (inputs.size() == workflow_.dependency_count(dependent)) {
                    start(dependent);
                }
            }
            result_.outcomes[index] = TaskSucceeded{std::move(*outcome)};
        } else {
            result_.outcomes[index] = TaskFailed{std::move(outcome.error().message)};
        }

        // Dependents were counted above, so zero means nothing is left to run.
        // Tasks that never started keep their initial outcome, skipped.
        --active_;
        if (active_ == 0) {
            // Notify while holding the lock. Otherwise the waiting thread could
            // wake first and destroy this object while it is still in use.
            all_done_.notify_one();
        }
    }

    const WorkflowGraph& workflow_;
    const HandlerRegistry& handlers_;
    const std::string input_;
    ThreadPool& pool_;

    std::mutex mutex_;
    std::condition_variable all_done_;
    // Guarded by mutex_, except where run_task() says otherwise. received_[i]
    // holds the outputs delivered to task i so far.
    std::vector<std::unordered_map<TaskId, std::string>> received_;
    WorkflowResult result_;     // guarded by mutex_
    std::size_t active_ = 0;    // guarded by mutex_; tasks queued or running
};

}  // namespace

std::expected<WorkflowResult, MissingHandler> execute_concurrently(const WorkflowGraph& workflow,
                                                                   const HandlerRegistry& handlers,
                                                                   std::string_view input,
                                                                   ThreadPool& pool) {
    if (const auto checked = handlers.check(workflow); !checked) {
        return std::unexpected(checked.error());
    }
    return Run(workflow, handlers, input, pool).wait_for_result();
}

}  // namespace daee
