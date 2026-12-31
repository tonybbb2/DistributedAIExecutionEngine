# Learning log

A study guide built from this project's own code. Each block adds one entry.
Interview questions are listed without answers so they can be practised.

- [Block 0.2: Minimal build setup](#block-02-minimal-build-setup)
- [Block 0.3: Learning documentation](#block-03-learning-documentation)
- [Block 1.1: Domain models](#block-11-domain-models)
- [Block 1.2: Graph representation and validation](#block-12-graph-representation-and-validation)
- [Block 1.3: Cycle detection and topological sorting](#block-13-cycle-detection-and-topological-sorting)
- [Block 1.4: Handler registration](#block-14-handler-registration)
- [Block 1.5: Sequential executor](#block-15-sequential-executor)
- [Block 2.1: Threads, data races and locks](#block-21-threads-data-races-and-locks)
- [Block 2.2: Thread pool](#block-22-thread-pool)
- [Block 2.3: Concurrent workflow execution](#block-23-concurrent-workflow-execution)
- [Block 2.4: Bounded concurrency](#block-24-bounded-concurrency)
- [Block 2.5: Scheduling policies](#block-25-scheduling-policies)
- [Block 2.6: Bounded queue and backpressure](#block-26-bounded-queue-and-backpressure)
- [Block 2.7: First benchmarks](#block-27-first-benchmarks)

---

## Block 0.2: Minimal build setup

**Date:** 2026-12-28 · **Phase:** 0, Foundations

### The big idea

C++ programs are built in two main steps. The **compiler** translates each
`.cpp` file on its own. The **linker** then joins the results into a program.

A header is like a restaurant menu: it says what exists. The `.cpp` file is the
kitchen: it says how it is made. You can order from the menu without seeing the
kitchen, but if the kitchen cannot make the dish, the order fails later.

### Key terms

| Term | Meaning | In this project |
|---|---|---|
| Declaration | States that something exists | `version()` in [version.hpp](src/core/include/daee/core/version.hpp#L9) |
| Definition | Provides the actual code | `version()` in [version.cpp](src/core/src/version.cpp#L5) |
| Translation unit | One `.cpp` file plus everything it includes | `version.cpp`, `version_test.cpp` |
| Object file | The compiled form of one translation unit | `version.cpp.obj` |
| Static library | A bundle of object files, copied into each program that needs them | `daee_core.lib` |
| CMake target | Something CMake can build or link to | `daee_core`, `daee_unit_tests` |

### How it works here

```text
version.cpp ──compile──► version.cpp.obj ──► daee_core.lib ─┐
                                                            ├─link─► daee_unit_tests.exe
version_test.cpp ─compile─► version_test.cpp.obj ───────────┤
                                                            │
GoogleTest (provides main) ─────────────────────────────────┘
```

1. The version number is written once, in [CMakeLists.txt](CMakeLists.txt#L4).
2. CMake passes it to the core library as `DAEE_VERSION`
   ([src/core/CMakeLists.txt](src/core/CMakeLists.txt#L24)).
3. `version()` returns it ([version.cpp](src/core/src/version.cpp#L8)).
4. The test checks it ([version_test.cpp](tests/unit/version_test.cpp#L8)).

The test compiles knowing only the declaration. We proved this by linking it
without `daee_core.lib`. Compilation had already succeeded, but the linker
reported `LNK2019: unresolved external symbol`. Adding the library fixed it.

### PUBLIC and PRIVATE in CMake

- `PUBLIC`: I need this, and so does anyone who links to me. Our include folder
  is `PUBLIC` because users of the library need its headers.
- `PRIVATE`: only I need this. Our warning rules are `PRIVATE` so that they are
  not forced on users of the library.

### C++ features used

- **`std::string_view`** is a pointer and a length. It owns nothing, so the text
  must outlive it. Ours refers to a string literal, which lives for the whole
  program.
- **`[[nodiscard]]`** warns when a caller ignores the return value.
- **`noexcept`** promises that no exception escapes. Breaking the promise
  terminates the program.
- **An anonymous namespace** makes names private to one `.cpp` file.

### Why we built it this way

| Choice | Alternative | Reason |
|---|---|---|
| CMake | Visual Studio projects, Bazel | Works on Windows and Linux without being too heavy |
| Static library | DLL | Nothing extra to ship while the project is small |
| Warnings as errors | Warnings only | Problems are fixed immediately instead of piling up |
| Pinned checksum for GoogleTest | Latest version | Everyone builds the same code |

### Common mistakes

- Reading a linker error as a compiler error. `LNK` codes mean the code compiled
  but a definition was missing or duplicated.
- Adding a `.cpp` file without listing it in `CMakeLists.txt`.
- Returning a `std::string_view` to a local `std::string`.
- Running `cmake` in a normal Windows terminal, where the compiler environment
  is not loaded.
- Trusting a test that has never failed. We broke ours on purpose to check it.

### Interview questions

1. Why can code compile successfully but fail to link?
2. When is returning a `std::string_view` dangerous?
3. In CMake, what breaks if the include directory is `PRIVATE` instead of
   `PUBLIC`?

### Exercise

Rename `version` to `Version` in `version.cpp` only. Predict whether the compiler
or the linker complains, and in which step. Then build, check and undo it.

---

## Block 0.3: Learning documentation

**Date:** 2026-12-28 · **Phase:** 0, Foundations

### The big idea

Important state must live somewhere that survives a restart. A new AI session
remembers nothing, so the rules and progress are written to files in the
repository, like a patient's chart at a shift handover.

### The link to distributed systems

This is the same problem the engine will solve for its workers:

| This project | The engine, in later phases |
|---|---|
| A session ends and its memory is lost | A worker crashes and its memory is lost |
| `PROGRESS.md` records completed blocks | PostgreSQL records completed tasks |
| A new session reads it before acting | A new worker continues from saved state |
| Update the file, then ask for approval | Commit the result, then acknowledge the message |

The comparison has a limit: a person can notice and repair a stale file. The
engine needs transactions and conditional updates to stay correct on its own.

### Why there are separate files

Each file changes at its own pace and answers one question.

| File | Question |
|---|---|
| [AGENTS.md](AGENTS.md) | How do we work? |
| [PROGRESS.md](PROGRESS.md) | Where are we? |
| This file | What have I learned? |
| [CLAUDE.md](CLAUDE.md) | None. It imports `AGENTS.md` for Claude Code |

Keeping each fact in one place means that two copies cannot disagree. This is
also why the version number is written only in `CMakeLists.txt`.

### Common mistakes

- Letting documentation claim something works before it has been tested.
- Copying the same fact into several files, so that they drift apart.

### Interview questions

1. What is a "source of truth", and why should a system have only one for each
   piece of data?
2. A worker finishes a task and crashes before saving the result. What should
   the system do next, and what makes that safe?

### Exercise

Without looking at the files, explain to someone where a new session would find
the approval rule, the next block and the reason we chose a static library.

---

## Block 1.1: Domain models

**Date:** 2026-12-28 · **Phase:** 1, Core workflow engine

### The big idea

A definition is a blueprint and an execution is a house built from it. This block
adds only the blueprint: which tasks exist, what runs them and what they wait
for. Status and output belong to an execution, which arrives in Block 1.5.

### Key terms

| Term | Meaning | In this project |
|---|---|---|
| Domain model | Types that represent the problem itself | [workflow_definition.hpp](src/core/include/daee/core/workflow_definition.hpp#L12) |
| Strong type | A type that gives a plain value a specific meaning | `TaskId` instead of `std::string` |
| Tag type | An empty type used only to tell others apart | `TaskIdTag` |
| Invariant | Something always true about an object | A created `TaskId` holds valid text |
| Value semantics | A copy is a separate object | Changing a copied workflow leaves the original alone |

### How it works here

Creating `TaskId::create("two words")`:

1. [create()](src/core/include/daee/core/identifier.hpp#L36) receives the text.
2. It calls [validate_identifier()](src/core/src/identifier.cpp#L17), which checks
   for empty text, then length, then characters.
3. The space is not allowed, so it returns `IdentifierError::invalid_character`.
4. `create()` passes that error to the caller. No `TaskId` ever exists.

With valid text, `create()` moves the string into a new `TaskId`. Validation
takes O(n) time for n characters, and n is at most 128.

### Struct or class?

- `Identifier` is a **class** because it has a rule to protect. Its constructor
  is private, so `create()` is the only way in.
- `TaskDefinition` and `WorkflowDefinition` are **structs** because they only
  group data. Their fields already protect themselves.

### C++ features used

- **Templates:** `Identifier<Tag>` is written once. The compiler generates a
  separate type for each tag.
- **`std::expected<T, E>`** holds either a value or an error. Calling `.value()`
  on an error throws, so check it first.
- **`std::move`** lets a string's contents be transferred instead of copied. It
  does not move anything itself: it marks the object as safe to take from.
- **`operator== = default`** compares every member.
- **Designated initializers**, such as `.id = ...`, name the fields being set.
- **`static_assert`** checks a fact during compilation.

### Why we built it this way

| Choice | Alternative | Reason |
|---|---|---|
| Strong IDs | `std::string` | Swapping a task and a handler does not compile |
| `std::expected` | Exceptions | Invalid input is normal, and the return type makes that visible |
| Limited characters | Any text | IDs will appear in URLs, logs and Redis keys |
| Graph checks later | Check everything now | An ID is checked alone; a graph needs all the tasks |

### Common mistakes

- Putting `status` on a task definition. Two runs would overwrite each other.
- Calling `.value()` on user input without checking for an error.
- Using an object after moving from it.
- Assuming a `WorkflowDefinition` is runnable. It may still contain a cycle.

### Interview questions

1. How do strong types prevent bugs, and what do they cost at run time?
2. When would you choose `std::expected` over an exception?
3. Why should a workflow definition not store the status of its tasks?

### Exercise

Add a test proving that `TaskId::create` reports `too_long`, not
`invalid_character`, for 129 spaces. Predict the result first. Which line of
`validate_identifier` decides it?

---

## Block 1.2: Graph representation and validation

**Date:** 2026-12-28 · **Phase:** 1, Core workflow engine

### The big idea

A list of flights and a route map hold the same facts, but the map answers
"where can I go from here?" at once. When a task finishes, the engine must know
which tasks were waiting for it. The graph stores that answer directly.

### Key terms

| Term | Meaning | In the diamond workflow |
|---|---|---|
| Vertex (V) | A node in the graph | A task, such as `retrieval` |
| Edge (E) | A directed connection | `retrieval` → `anomaly` |
| Adjacency list | For each vertex, the vertices it points to | `retrieval` → `[anomaly, knowledge]` |
| In-degree | Number of incoming edges | 2 for `investigation` |
| Out-degree | Number of outgoing edges | 2 for `retrieval` |

### How it works here

[WorkflowGraph::build()](src/core/src/workflow_graph.cpp#L54)
makes two passes:

1. [Map every task ID to its index](src/core/src/workflow_graph.cpp#L62).
   A repeated ID is an error.
2. [Turn each dependency into an edge](src/core/src/workflow_graph.cpp#L72).
   Missing, repeated and self-dependencies are errors.

```text
index  task            dependents   dependency count
  0    retrieval       [1, 2]       0
  1    anomaly         [3]          1
  2    knowledge       [3]          1
  3    investigation   []           2
```

There are two passes because a task may be listed before its dependency. A
single pass would report that dependency as missing.

### Complexity

- **Time:** O(V + E) on average. Each task and each dependency is handled once,
  with one hash lookup each. In the rare worst case, where many IDs collide in
  the hash map, lookups become linear.
- **Space:** O(V + E). An adjacency matrix would need O(V²).

### The duplicate dependency trick

Tasks are visited in order, so all edges added for the current task come last.
If a dependency's list already ends with the current task, that dependency was
listed twice. This takes O(1) time and no extra set.

### C++ features used

- **`std::unordered_map`** is a hash map. `try_emplace` inserts only if the key is
  new and reports whether it did, so one lookup does both jobs.
- **`std::hash` specialization** tells the standard library how to hash our
  identifiers.
- **`std::variant`** holds exactly one of several types. Each error type carries
  only the details that apply to it.
- **`std::span`** is a view of contiguous items. Like `std::string_view`, it owns
  nothing, so the graph must outlive it.
- **`.at()`** checks bounds and throws, whereas `[]` does not check.

### Why we built it this way

| Choice | Alternative | Reason |
|---|---|---|
| Adjacency list | Adjacency matrix | Workflows have few edges per task |
| Integer indexes | IDs everywhere | Hashing happens once, during construction |
| Separate graph type | Validate the definition in place | Holding a graph proves that the checks ran |
| Count taken from the dependency list | Stored separately | Two copies cannot disagree |
| Reject empty workflows | Succeed immediately | An empty workflow is almost certainly a mistake |

### Common mistakes

- Reversing the edges. `dependencies` points backward; `dependents` points
  forward.
- Counting a repeated dependency twice, so the task waits forever.
- Keeping a `std::span` after its graph has been destroyed.

### Interview questions

1. When would you prefer an adjacency matrix to an adjacency list?
2. Why is hash map lookup O(1) on average but O(n) in the worst case?
3. Why does `build()` return a new type instead of a `bool`?

### Exercise

On paper, build the table above for these tasks, listed in this order: `d`
depends on `b` and `c`; `b` depends on `a`; `c` depends on `a`; `a` depends on
nothing. Then write it as a test.

---

## Block 1.3: Cycle detection and topological sorting

**Date:** 2026-12-29 · **Phase:** 1, Core workflow engine

### The big idea

Getting dressed has rules: socks before shoes, shirt before jacket. Socks and
shirt can go in either order. A topological sort finds one order that respects
every rule, or shows that none exists because the rules go in a circle.

### Key terms

| Term | Meaning |
|---|---|
| DAG | Directed acyclic graph: edges have a direction and never form a loop |
| Topological order | Every task appears after all of its dependencies |
| Cycle | Tasks that wait for each other, directly or through others |
| Ready task | A task with no unfinished dependencies |

### Kahn's algorithm

[Pass 3 of build()](src/core/src/workflow_graph.cpp#L93) works like this:

1. Put every task with no dependencies in the order.
2. Take the next task in the order and reduce the count of each dependent.
3. When a count reaches zero, add that task to the end of the order.
4. If some tasks were never added, there is a cycle.

One vector serves as both the queue and the result. Entries before `next` have
been processed. Entries from `next` onward are ready and waiting.

**Complexity:** O(V + E) time, since each task and edge is handled once, and O(V)
extra space.

### Finding the real cycle

Suppose `x` and `y` wait for each other, and `blocked` waits for `y`. All three
are left over, but `blocked` is not the cause.

[find_cycle()](src/core/src/workflow_graph.cpp#L12)
starts at a leftover task and keeps stepping to one that blocks it:

```text
blocked → y → x → y     y was seen before, so the cycle is x and y
```

Every leftover task has a leftover blocker, so the walk never gets stuck. There
are finitely many tasks, so some task must be seen twice.

### Order is not concurrency

`[retrieval, anomaly, knowledge, investigation]` lists `anomaly` first, but
nothing requires that. The order is a list. The dependencies are the rules. A
concurrent executor follows the rules and may run both tasks at once.

### A gap found in the tests

We broke the algorithm on purpose so that a task was released after its *first*
dependency instead of its last. Every ordering test still passed, and only a
cycle test failed. In a diamond, first-in-first-out order hides the bug.

The bug appears when dependencies are at different depths:

```text
start → end
start → middle → end      end must wait for middle too
```

[This case](tests/unit/workflow_graph_test.cpp#L148)
is now a test. A passing suite shows only that the cases you thought of work.

### Why we built it this way

| Choice | Alternative | Reason |
|---|---|---|
| Kahn's algorithm | Depth-first search | Same cost, no recursion, and its counts are what a scheduler needs |
| Run inside `build()` | A separate check | Nobody can forget to call it |
| Report the cycle itself | Report all stuck tasks | Points to what must be fixed |
| Definition order among ready tasks | Any order | The same input always gives the same result |

### Common mistakes

- Releasing a task when one dependency finishes instead of all of them.
- Testing for one exact order when several are valid.
- Blaming every leftover task for the cycle.
- Using recursion on input that could be very deep.

### Interview questions

1. How does Kahn's algorithm detect a cycle?
2. A graph has several valid topological orders. What does that tell you about
   its tasks?
3. How would you use the same dependency counts to run tasks concurrently?

### Exercise

Tasks: `a`; `b` depends on `a`; `c` depends on `a`; `d` depends on `b`. How many
valid topological orders are there? List them, then predict which one our code
returns.

---

## Block 1.4: Handler registration

**Date:** 2026-12-29 · **Phase:** 1, Core workflow engine

### The big idea

A task names the code it needs, such as `detect_anomaly`. The registry is a phone
book: look up the name and get something you can call. The engine never needs to
know which agents exist.

### Key terms

| Term | Meaning | In this project |
|---|---|---|
| Handler | The code that performs a task | [TaskHandler](src/core/include/daee/core/task_handler.hpp#L33) |
| Registry | A lookup table from names to handlers | [HandlerRegistry](src/core/include/daee/core/handler_registry.hpp#L32) |
| Execution context | What a handler receives for one run | [TaskContext](src/core/include/daee/core/task_handler.hpp#L14) |
| Callable | Anything that can be called like a function | A lambda, function or function object |
| Fake | A simple working stand-in used in tests | `returns("1")` in the tests |

### How it works here

1. At startup, the application calls
   [add()](src/core/src/handler_registry.cpp#L7) for each
   handler. Empty handlers and repeated names are errors.
2. Before a run, [check()](src/core/src/handler_registry.cpp#L24)
   confirms that every task's handler exists.
3. To run a task, [find()](src/core/src/handler_registry.cpp#L19)
   returns the handler, which is called with a `TaskContext`.
4. The handler returns output text or a `TaskFailure`.

Adding and finding take O(1) time on average. Checking a workflow takes O(V).

### Names, not code

Workers will be separate processes. A name can be sent between them safely, but a
C++ function cannot: it is an address inside one program. Looking names up in a
local registry also means a workflow can only run code that was deployed with
the worker.

### C++ features used

- **Lambda:** `[output](const TaskContext&) { ... }`. The brackets list what it
  captures, here a copy of `output`.
- **`std::function`** stores any callable with a matching signature. This is
  called type erasure. It costs an indirect call and sometimes a memory
  allocation, which is tiny next to an AI request.
- **Pointer as an optional reference:** `find()` returns `nullptr` when there is
  no match and does not transfer ownership.
- **Pointer stability:** `std::unordered_map` never moves its elements when it
  grows, so pointers to them stay valid. `std::vector` does not promise this.

### Why we built it this way

| Choice | Alternative | Reason |
|---|---|---|
| `std::function` | Interface with a virtual method | A short handler does not need its own class |
| Text outputs | Any C++ type | Must be stored and sent between processes later |
| Context owns its data | References to shared data | No lifetime or sharing bugs; costs some copying |
| Duplicate names are errors | Last one wins | Silent replacement would run the wrong code |
| Check before running | Fail when the task is reached | Finds a typo before any work is done |

### Common mistakes

- Capturing a local variable by reference (`[&]`) in a handler that outlives it.
- Keeping a pointer from `find()` after the registry is gone.
- Adding handlers while other threads are reading the registry.
- Reporting a normal failure with an exception instead of `TaskFailure`.

### Interview questions

1. Why should a distributed worker receive a handler's name instead of its code?
2. When would you choose an interface over `std::function`?
3. What must be true of a handler that several threads call at once?

### Exercise

Write a handler that captures a `std::string prefix` and returns the prefix
followed by the workflow input. Register it and test it. Should it capture by
value or by reference, and why?

---

## Block 1.5: Sequential executor

**Date:** 2026-12-29 · **Phase:** 1, Core workflow engine

### The big idea

The graph is a recipe and the handlers are cooks' skills. The executor is one
cook who follows the recipe step by step and carries each finished item to the
steps that need it.

### Key terms

| Term | Meaning | In this project |
|---|---|---|
| Executor | The part that runs tasks | [execute_sequentially()](src/core/src/sequential_executor.cpp#L12) |
| Outcome | How one task ended | Succeeded, failed or skipped |
| Failure policy | What happens to other tasks after a failure | Dependents are skipped, the rest run |
| Failure isolation | Keeping one failure from spreading | [call_handler()](src/core/src/call_handler.cpp#L8) |
| Fail fast | Report a problem before doing any work | Missing handlers stop the run at the start |

### How it works here

1. If a handler is missing, return an error. Nothing has run.
2. Visit the tasks in topological order.
3. If a task has fewer inputs than dependencies, leave it as skipped.
4. Otherwise call its handler.
5. On success, copy the output to each dependent. On failure, deliver nothing.

Example: `anomaly` fails in the investigation workflow.

| Task | Inputs received | Outcome |
|---|---|---|
| `retrieval` | 0 of 0 | Succeeded |
| `anomaly` | 1 of 1 | Failed |
| `knowledge` | 1 of 1 | Succeeded |
| `investigation` | 1 of 2 | Skipped |
| `verification` | 0 of 1 | Skipped |

Skipping spreads by itself: a skipped task also delivers nothing.

**Complexity:** O(V + E) steps, plus the time spent in handlers and copying each
output once per dependent.

### Two levels of failure

- **The run could not start:** a handler is missing. This is the error value of
  `std::expected`.
- **The run finished, but some tasks failed:** this is a normal
  `WorkflowResult`, and `succeeded()` returns false.

Keeping them apart matters because the caller reacts differently: fix the setup,
or look at the failed tasks.

### Definition and execution

`WorkflowGraph` never changes. Everything about a run lives in local variables
inside the function, so the same graph can run many times without the runs
affecting each other. This is the difference between a definition and an
execution, introduced in Block 1.1.

### C++ features used

- **`std::variant` starts as its first type.** `TaskSkipped` is listed first, so
  every task begins as skipped.
- **`std::holds_alternative<T>`** asks which type a variant holds.
- **`catch (...)`** catches anything, including types that are not exception
  classes. C++ allows `throw 42`.
- **Moving a map** hands its contents to the context without copying. The
  original is not used again.

### Why we built it this way

| Choice | Alternative | Reason |
|---|---|---|
| A function | An `Executor` class | There is no state to keep between runs |
| Continue unrelated branches | Stop at the first failure | Keeps useful work |
| Deliver outputs to dependents | One shared map | A task sees only what it declared |
| Catch exceptions at the handler | Let them escape | One bad agent must not stop the engine |

### Common mistakes

- Running a task when only some of its dependencies succeeded.
- Treating "skipped" as "failed". Only one of them has something to fix.
- Storing results in the workflow definition, so that two runs collide.
- Catching only `std::exception`.

### Interview questions

1. A task fails in a workflow with several branches. What are the options for
   the remaining tasks, and what does each one cost?
2. Why catch exceptions around the handler and not around the whole workflow?
3. What would have to change in this function to run independent tasks at the
   same time?

### Exercise

`a` fails. `b` depends on `a`. `c` depends on nothing. `d` depends on `b` and
`c`. Predict the outcome of each task, then write it as a test.

---

## Block 2.1: Threads, data races and locks

**Date:** 2026-12-30 · **Phase:** 2, Local concurrency

### The big idea

Two people read a shared balance of $100. Each adds $10 and writes $110. One
deposit is lost. Threads that share memory can do the same, because `counter++`
is really three steps: read, add, write.

### Key terms

| Term | Meaning | In this project |
|---|---|---|
| Thread | An independent line of execution that shares the program's memory | [run_on_two_threads()](tests/learning/shared_state_test.cpp#L19) |
| Data race | Unsynchronized access to the same memory, where at least one is a write | [The demo](examples/data_race/main.cpp#L29) |
| Race condition | A result that depends on timing | [Overspending](tests/learning/shared_state_test.cpp#L72) |
| Atomic operation | A step that no other thread can see half done | [fetch_add](tests/learning/shared_state_test.cpp#L44) |
| Mutex | A lock that one thread can hold at a time | [Guarded fields](tests/learning/shared_state_test.cpp#L51) |
| Deadlock | Threads waiting for each other forever | [Two mutexes](tests/learning/shared_state_test.cpp#L107) |

### Data race or race condition?

- A **data race** is undefined behavior in C++. The program has no guaranteed
  result at all, not just a wrong number.
- A **race condition** can happen in valid code. Two threads check a budget of
  100, both see that 60 is affordable, and both spend. The balance is -20, even
  though every step was atomic.

Removing data races is necessary, but not enough. The check and the action must
happen as one step.

### What we observed

Two threads each added 1 a million times. Expected total: 2,000,000. Windows,
MSVC, five runs per build:

| Version | Debug | Release |
|---|---|---|
| Unprotected | 1,007,463 to 1,380,286 | 1,018,991 to 1,263,208 |
| Atomic | 2,000,000 every time | 2,000,000 every time |
| Mutex | 2,000,000 every time | 2,000,000 every time |

These numbers illustrate the bug. They are not a benchmark, and another compiler
could even print the right total. A correct result does not prove that a race is
absent.

### Atomic or mutex?

| Use | When |
|---|---|
| `std::atomic` | One independent value, such as a counter |
| `std::mutex` | Several values, or several steps, that must stay consistent |

### C++ features used

- **`std::jthread`** starts a thread and joins it when destroyed. A plain
  `std::thread` that is still joinable when destroyed ends the program.
- **`std::scoped_lock`** locks when created and unlocks when destroyed, even if
  an exception is thrown. Given several mutexes, it locks them without deadlock.
- **`std::barrier`** holds threads until all of them arrive. The tests use it to
  force a bad order every time instead of hoping for it.

### ThreadSanitizer

ThreadSanitizer is a compiler feature that watches memory accesses while a
program runs and reports data races. It finds only races in code that actually
ran, and it does not find budget-style race conditions. MSVC does not have it,
so [GitHub Actions](.github/workflows/ci.yml#L19) runs it on Linux. One
[test](examples/CMakeLists.txt#L9) passes only if the
demo's race is reported. Without it, a broken setup would look like clean code.

### Common mistakes

- Using `volatile` for thread safety. In C++ it does not provide any.
- Protecting writes but not reads.
- Making every field atomic and expecting them to stay consistent together.
- Taking two locks in different orders in different places.
- Testing concurrency with sleeps.

### Interview questions

1. What is the difference between a data race and a race condition? Give an
   example of one without the other.
2. When is an atomic not enough?
3. How can two mutexes cause a deadlock, and what are two ways to prevent it?

### Exercise

Add a test where two threads record the highest value they have seen in a
`std::atomic<int>`. Why is "load, compare, store" wrong? Fix it with
`compare_exchange_weak`.

---

## Block 2.2: Thread pool

**Date:** 2026-12-30 · **Phase:** 2, Local concurrency

### The big idea

A kitchen has a fixed number of cooks and one rail of order tickets. A free cook
takes the next ticket. With no tickets, the cooks rest until a bell rings. At
closing time they finish the remaining tickets, then go home.

### Key terms

| Term | Meaning | In this project |
|---|---|---|
| Thread pool | A fixed group of threads that is reused for many pieces of work | [ThreadPool](src/core/include/daee/core/thread_pool.hpp#L24) |
| Producer and consumer | One side adds work, the other takes it | [submit()](src/core/src/thread_pool.cpp#L25) and [run_worker()](src/core/src/thread_pool.cpp#L35) |
| Condition variable | Lets a thread sleep until it is notified | [The wait](src/core/src/thread_pool.cpp#L42) |
| Spurious wakeup | Waking up without a notification | The wait checks the queue again |
| Lost wakeup | A notification sent before anyone is waiting for it | Prevented by checking under the lock |
| Stop token | A polite request to finish | Sent by the `std::jthread` destructor |
| Graceful shutdown | Finish accepted work, then stop | The destructor's behavior |

### How it works here

1. The constructor starts the threads. Each one waits for work.
2. `submit()` adds work under the lock, unlocks, then wakes one thread.
3. The thread takes the oldest item, unlocks, then runs it.
4. When the pool is destroyed, each thread is asked to stop. It leaves only when
   the queue is empty.

The lock protects the queue, not the work. Holding it while working would let
only one item run at a time.

### Why the wait is correct

`wait(lock, stop, condition)` checks the condition while holding the lock, and
goes to sleep and unlocks as one step. `submit()` needs the same lock to add
work, so work cannot arrive unnoticed between the check and the sleep.

### Why member order matters

C++ destroys members in reverse order. `workers_` is
[declared last](src/core/include/daee/core/thread_pool.hpp#L55), so
the threads finish before the queue and the mutex disappear. In a copy with
`workers_` first, the first test hung.

### Why we built it this way

| Choice | Alternative | Reason |
|---|---|---|
| Finish queued work at shutdown | Drop it | Accepted work should not vanish silently |
| One shared queue | One queue per thread | Simpler; measure before optimizing |
| `submit()` returns nothing | Return a `std::future` | The scheduler will not wait for single results |
| Exceptions end the program | Catch and ignore them | Hiding them would hide bugs; handlers are already guarded |

### Common mistakes

- Waiting without a condition, or checking it with `if` instead of a loop.
- Running the work while holding the lock.
- Work that waits for other work in the same pool. If every thread is waiting,
  nobody is left to run what they wait for.
- Capturing a reference to something destroyed before the pool.

### Interview questions

1. Why does a condition variable need a mutex and a condition?
2. How do you shut down a thread pool without losing work?
3. How can a thread pool deadlock even though its own locking is correct?

### Exercise

Write a test that submits work from a pool with one thread, where the first item
waits for the second. Predict what happens before running it. How would you
redesign the two items so that nobody waits?

---

## Block 2.3: Concurrent workflow execution

**Date:** 2026-12-30 · **Phase:** 2, Local concurrency

### The big idea

Think of a relay. A runner starts once every baton they need has arrived. Nobody
directs the whole race: each finishing runner hands over their batons, and the
last baton to arrive starts the next runner.

### Key terms

| Term | Meaning | In this project |
|---|---|---|
| Ready task | A task whose dependencies have all succeeded | [The check](src/core/src/concurrent_executor.cpp#L124) |
| Fan-out | One task makes several ready | `retrieval` starts `anomaly` and `knowledge` |
| Fan-in | One task waits for several | `investigation` waits for both |
| Active task | A task that is queued or running | [active_](src/core/src/concurrent_executor.cpp#L154) |
| Critical path | The longest chain of dependent tasks | It limits how fast a workflow can finish |
| Happens-before | A guarantee that one thread sees another's earlier writes | Created by locking and by submitting work |

### How it works here

1. [The caller](src/core/src/concurrent_executor.cpp#L66) submits
   every task without dependencies, then sleeps until a task finishes.
2. [run_task()](src/core/src/concurrent_executor.cpp#L105) calls the handler
   without holding the lock.
3. [finish()](src/core/src/concurrent_executor.cpp#L116) takes the lock,
   delivers the output and marks any dependent that is now ready. The caller
   wakes up and submits it.
4. When no task is active, nothing can become ready any more. The caller returns.

Until Block 2.6, `finish()` submitted the next tasks itself. That block explains
why this had to change.

This is Kahn's algorithm again. In Block 1.3 a loop removed tasks from the graph.
Here, finishing tasks do it.

Example with two threads:

| Step | Thread 1 | Thread 2 | Active |
|---|---|---|---|
| 1 | `retrieval` runs | idle | 1 |
| 2 | `anomaly` runs | `knowledge` runs | 2 |
| 3 | delivers 1 of 2 inputs | still running | 1 |
| 4 | idle | delivers 2 of 2, `investigation` is ready | 1 |

### Why skipped tasks need no code

A failed task delivers nothing, so its dependents never have all their inputs and
never start. They are never counted as active, so the run still ends.

### Ending safely

The shared state is a local object of the waiting caller. If the last worker
unlocked first and notified afterwards, the caller could wake in between, return
and destroy the condition variable that the worker is about to use. So the worker
[notifies while holding the lock](src/core/src/concurrent_executor.cpp#L136).

In the thread pool we notify after unlocking. That is safe there because the pool
outlives its threads.

### Testing against a simpler version

The sequential executor is easy to trust, so it serves as the expected answer.
[One test](tests/unit/concurrent_executor_test.cpp#L337) runs 400
generated workflows through both and compares every outcome. This is called
differential testing. The random seed is fixed, so a failure can be repeated.

### Why we built it this way

| Choice | Alternative | Reason |
|---|---|---|
| Start tasks as they become ready | Run level by level | A slow task would delay unrelated ones |
| Count active tasks | Track every skipped task | Less code, and nothing can be forgotten |
| One mutex per run | Several atomics | Inputs, results and the count change together |
| The caller provides the pool | One pool per run | Several runs can share threads |

### Common mistakes

- Calling handlers while holding the lock, which makes the engine sequential
  again.
- Decreasing the count before recording new ready tasks without a lock, so
  the run appears finished too early.
- Starting a workflow from work on the same pool, then waiting for it.

### Interview questions

1. How do you know that a concurrent graph execution has finished, when some
   tasks may never run?
2. Two dependencies finish at the same moment. What stops their shared dependent
   from starting twice, or not at all?
3. Why can adding threads stop making a workflow faster?

### Exercise

Tasks take: `a` 1 s, `b` 4 s, `c` 2 s (after `a`), `d` 1 s (after `b` and `c`).
How long does the workflow take with one, two and ten threads? Which chain is
the critical path?

---

## Block 2.4: Bounded concurrency

**Date:** 2026-12-30 · **Phase:** 2, Local concurrency

### The big idea

A ride has three seats. A rider boards only when a seat is free, and the others
wait in line. Each rider who leaves lets the next one board.

### Key terms

| Term | Meaning | In this project |
|---|---|---|
| Bounded concurrency | A maximum number of things in progress at once | [max_active_tasks](src/core/include/daee/core/concurrent_executor.hpp#L22) |
| Permit | The right to start one task | `max_active_` minus `active_` are free |
| Counting semaphore | A counter of permits that makes threads wait | `std::counting_semaphore`, not used in the engine |
| Starvation | Work that never gets its turn because others take everything | What a greedy workflow could cause |
| Compare and swap | Change an atomic only if it still has the expected value | [Used in a test](tests/unit/concurrent_executor_test.cpp#L171) |

### How it works here

1. A task whose inputs are complete joins the [ready queue](src/core/src/concurrent_executor.cpp#L152).
2. [The calling thread](src/core/src/concurrent_executor.cpp#L66) moves
   tasks from there to the pool while places are free.
3. When a task finishes, its place is freed and the calling thread wakes up.

Example with a limit of 2 and four independent tasks:

| Event | Active | Ready |
|---|---|---|
| Start | `a`, `b` | `c`, `d` |
| `b` finishes | `a`, `c` | `d` |
| `a` finishes | `c`, `d` | |

### Waiting tasks, not waiting threads

A semaphore inside each task would also work, but every waiting task would hold a
pool thread that does nothing. With two threads and a limit of one, the second
thread would sleep instead of serving another workflow. Here, a waiting task is
only a number in a queue.

### Why we built it this way

| Choice | Alternative | Reason |
|---|---|---|
| Hold tasks back before the pool | Semaphore in each task | No pool thread is blocked |
| A limit for each run | One for the whole engine | The number of threads already limits the total |
| No limit unless requested | A fixed default | Existing calls behave as before |
| Zero throws an exception | Zero means unlimited | A silent special meaning hides mistakes |

### Limits of this approach

The limit counts tasks, not cost or memory. It also applies to one run. Ten runs
with a limit of 5 can still make 50 calls to an AI provider, if there are enough
threads. A shared provider limit is needed in Phase 5.

### Common mistakes

- Blocking pool threads while waiting for a permit.
- Forgetting to return a permit when a task fails.
- Allowing one too many, by using `<=` instead of `<`.
- Believing that a limit gives fairness. It only leaves room for others.

### Interview questions

1. How does a semaphore differ from a mutex?
2. Why can blocking on a semaphore inside a thread pool be harmful?
3. How would you choose the limit for tasks that mostly wait for a network, and
   for tasks that mostly compute?

### Exercise

Ten independent tasks take 1 second each. The pool has 8 threads. How long does
the workflow take with limits of 1, 3, 5 and 20? Which setting is the bottleneck
in each case?

---

## Block 2.5: Scheduling policies

**Date:** 2026-12-31 · **Phase:** 2, Local concurrency

### The big idea

You cook with two burners. The stew takes three steps, and three side dishes take
one step each. If you start with the sides, everyone waits for the stew at the
end. If you start the stew first, the sides fit in around it.

### Key terms

| Term | Meaning | In this project |
|---|---|---|
| Scheduling policy | The rule that picks the next task | [SchedulingPolicy](src/core/include/daee/core/scheduling.hpp#L12) |
| FIFO | First in, first out | The default |
| Longest chain | The most tasks in a row that start with this one | [longest_chains()](src/core/src/scheduling.cpp#L8) |
| Priority queue | A queue where the most important element leaves first | [ready_](src/core/src/concurrent_executor.cpp#L152) |
| Makespan | Time from the start of the first task to the end of the last | What the policy tries to shorten |
| Heuristic | A rule that usually helps, without a guarantee | Longest chain first |

### How it works here

1. Before the run, each task gets a number. With FIFO they are all 0.
2. With longest chain first, a task without dependents gets 1. Any other task
   gets 1 plus the largest number among its dependents.
3. Ready tasks wait in a priority queue. The largest number starts first, and
   equal numbers start in arrival order.

Going backwards through the topological order means every dependent is finished
before it is needed. One pass is enough.

### Worked example

`s1`, `s2` and `s3` are independent, and `a → b → c` is a chain. There are two
places, and each task takes one step.

| Step | FIFO | Longest chain first |
|---|---|---|
| 1 | `s1`, `s2` | `a`, `s1` |
| 2 | `s3`, `a` | `b`, `s2` |
| 3 | `b` | `s3`, `c` |
| 4 | `c` | finished |

FIFO wastes a place in steps 3 and 4, because `c` cannot run beside `b`.

### Complexity

| Operation | Cost |
|---|---|
| Calculating all numbers | O(V + E), once per run |
| Adding or removing a ready task | O(log n) for n waiting tasks |

FIFO uses the same priority queue. A plain queue would be slightly cheaper, but
one structure means one code path to test.

### Limits of this approach

- Each task counts as one step. A single slow AI call can matter more than a
  chain of quick tasks. Real durations could replace the count later.
- Finding the best possible schedule is very hard in general (NP-hard), so
  practical schedulers use heuristics.
- The policy orders tasks inside one run. The pool itself is still FIFO.

### C++ features used

- **`std::priority_queue`** returns the *greatest* element first. Its comparison
  therefore answers "does this one start later?"
- **`std::views::reverse`** walks through a range backwards without copying it.
- **Designated initializers:** `{.max_active_tasks = 3}` names the value it sets.

### Common mistakes

- Turning the comparison around, so the least important task leaves first.
- Forgetting ties, which makes the order hard to predict.
- Counting dependents instead of the length of the chain.
- Expecting a policy to help when there is room for every ready task.

### Interview questions

1. Why does longest chain first often shorten a workflow? When does it not help?
2. Why process the topological order backwards?
3. In a system that never stops receiving work, how can priorities cause
   starvation, and how can it be prevented?

### Exercise

Add a policy that starts the task with the most direct dependents first. Find a
small workflow where it beats longest chain first, or explain why you could not.

---

## Block 2.6: Bounded queue and backpressure

**Date:** 2026-12-31 · **Phase:** 2, Local concurrency

### The big idea

A sink with a small drain overflows if the tap stays fully open. A bigger sink
only delays it. Backpressure turns the tap down to match the drain.

### Key terms

| Term | Meaning | In this project |
|---|---|---|
| Bounded queue | A queue with a maximum size | [max_queued](src/core/include/daee/core/thread_pool.hpp#L29) |
| Backpressure | Slowing down whoever creates the work | [submit() waits](src/core/src/thread_pool.cpp#L28) |
| Load shedding | Refusing work in order to stay healthy | Not used yet; fits the REST API |
| Dispatcher | The one thread that hands out work | [run_to_completion()](src/core/src/concurrent_executor.cpp#L66) |
| Circular wait | Threads that each wait for another one in the circle | What the old design could cause |

### How it works here

The pool now has two reasons to wait, each with its own condition variable:

| Who waits | For what | Woken by |
|---|---|---|
| A worker | Work in the queue | `submit()` |
| A submitter | Space in the queue | A worker that took an item |

### The deadlock we avoided

In Blocks 2.3 to 2.5, a worker that finished a task also submitted the next ones.
With a bounded queue, every worker can end up waiting for space while no worker
is left to make any. We ran that old version with two threads and a queue of one:
it hung in three runs out of three.

Now workers only record which tasks are ready. The thread that called
`execute_concurrently()` submits them. If it blocks, the workers still empty the
queue, so it always continues.

It also releases the run's lock before submitting. Otherwise it could wait for
space while a worker waits for that lock.

### What to do when a queue is full

| Response | Fits | Cost |
|---|---|---|
| Block | Callers in the same program | A thread waits; deadlock if it is the wrong one |
| Reject | Web APIs | The caller must retry or give up |
| Drop the oldest | Live data | Work is lost |

### Why we built it this way

| Choice | Alternative | Reason |
|---|---|---|
| Block | Reject | No task may be lost, and the caller waits anyway |
| Only the caller submits | Workers submit | Workers never wait for space |
| No limit unless requested | A fixed default | Existing pools behave as before |

The price is one wake-up of the calling thread for each finished task.

### A gap in the first test

A deliberately broken queue that held one item too many passed the first version
of the limit test. The items were so short that the queue was rarely full while
one was running. Each item now waits until the queue is full before it checks.
A test that cannot fail proves nothing, which is why we try broken versions.

### Common mistakes

- Choosing a huge limit "to be safe". It hides the problem and adds waiting time.
- Blocking a worker on the queue it is supposed to empty.
- Holding a lock while waiting for something that needs the same lock.
- Bounding one queue while an unbounded one sits in front of it.

### Interview questions

1. Why is an unbounded queue dangerous even on a machine with a lot of memory?
2. When would you reject work instead of blocking?
3. How do you find and break a circular wait?

### Exercise

Add `try_submit()`, which returns `false` instead of waiting when the queue is
full. Write a test for both answers. Where in this project would you use it?

---

## Block 2.7: First benchmarks

**Date:** 2026-12-31 · **Phase:** 2, Local concurrency

### The big idea

Timing a runner once, on a windy day, says little. Run several times, alternate
the runners, and report the typical time and the spread.

### Key terms

| Term | Meaning | In this project |
|---|---|---|
| Speedup | Old time divided by new time | [report()](benchmarks/main.cpp#L107) |
| Median | The middle value, which one odd result barely affects | [measure()](benchmarks/main.cpp#L83) |
| Warm-up | A first run that is not counted | The first round |
| I/O-bound | Mostly waiting | AI and database calls |
| CPU-bound | Mostly computing | Processing data |
| Overhead | Time spent on managing work instead of doing it | About 1 to 3 µs per task |

### What we learned

All results are in [BENCHMARKS.md](BENCHMARKS.md).

| Question | Answer |
|---|---|
| Does concurrency help while waiting? | Yes, 15.75x with 16 threads |
| Does it help with computing? | Yes, until all 12 hardware threads are busy |
| Does it help the investigation workflow? | Only 1.23x; its longest chain allows 1.25x |
| Does the policy matter? | It can: 1.49x in an example chosen to show it |
| Is the engine slow? | Not for AI calls; yes for tasks that do almost nothing |

### Choosing the number of threads

- **Computing:** about as many threads as the processor can run at once.
- **Waiting:** more, limited by memory and by what the other service allows.

### The first results were wrong

The first version reported 50.89x with 48 threads and 1.43x for the
investigation workflow. Both are impossible. Windows was rounding each sleep up
to a tick of about 15.6 ms, so the "same" work took a different time in each
configuration. The [fix](benchmarks/main.cpp#L35) asks Windows for ticks of
1 ms.

Knowing the theoretical limit in advance is what exposed the mistake. A result
that looks too good is a reason to check the measurement.

### C++ features used

- **`std::chrono::steady_clock`** never jumps, unlike the wall clock.
- **RAII for a system setting:** the constructor requests the precise timer and
  the destructor gives it back, even after an exception.
- **`std::format`** builds text from a pattern, such as `{:.2f}` for two decimals.

### Common mistakes

- Measuring a Debug build.
- Reporting only the best run.
- Letting the compiler remove work whose result is never used.
- Running all rounds of one configuration first, so that a temporary slowdown
  affects only that one.
- Presenting simulated results as if they came from production.

### Interview questions

1. Why did 24 threads not beat 12 for computing, while 48 beat 16 for waiting?
2. What is the most a workflow can gain from more threads, and how do you
   calculate it?
3. How would you find out where the overhead per task comes from?

### Exercise

Before running it, predict the time for 48 waiting tasks with 5 threads. Then add
that configuration and compare. Why is the speedup not exactly 5?
