# Progress

Last updated: 2026-12-31

## Current state

| | |
|---|---|
| Current phase | Phase 2, Local concurrency: all blocks complete |
| Last completed block | 2.7 First benchmarks (Linux build pending) |
| Block in progress | None |
| Next proposed block | 3.1 Docker and Redis |
| Approval for next block | **Not given** |

What works today: a workflow can be described in C++ with validated identifiers.
It can be turned into a graph, which rejects empty workflows, duplicate tasks and
missing, repeated, self- or circular dependencies. A valid graph provides a task
order that respects every dependency. Handlers can be registered by name, and a
workflow can be checked for missing ones. The engine runs a whole workflow in one
process, passing outputs forward and skipping tasks behind a failure. Tasks run
either one at a time or concurrently on a thread pool, with the same results.
A run can limit how many of its tasks are active at once, and choose which
waiting task starts first: the earliest, or the one with the longest chain of
work behind it. The pool's queue can have a maximum size, which slows down
whoever submits work too fast.
State is kept in memory only.

## Test status

| Configuration | Result | Last run |
|---|---|---|
| Windows, MSVC 19.44, Debug | 76 of 76 passed | 2026-12-31 |
| Windows, MSVC 19.44, Release | 76 of 76 passed | 2026-12-31 |
| Linux, GCC, Debug and Release | Passed for Block 2.6; not yet run for 2.7 | 2026-12-30 |
| Linux, GCC, ThreadSanitizer | Passed for Block 2.6; not yet run for 2.7 | 2026-12-30 |

Of the 76 tests, 70 cover the engine and 6 are concurrency experiments.

Benchmarks: measured on Windows with simulated work. See
[BENCHMARKS.md](BENCHMARKS.md).

## Roadmap

**Phase 0: Foundations**

- [x] 0.1 Environment inspection
- [x] 0.2 Minimal build setup
- [x] 0.3 Learning documentation

**Phase 1: Core workflow engine**

- [x] 1.1 Domain models
- [x] 1.2 Graph representation and validation
- [x] 1.3 Cycle detection and topological sorting
- [x] 1.4 Handler registration
- [x] 1.5 Sequential executor

**Phase 2: Local concurrency**

- [x] 2.1 Threads, data races and locks
- [x] 2.2 Thread pool
- [x] 2.3 Concurrent workflow execution
- [x] 2.4 Bounded concurrency
- [x] 2.5 Scheduling policies
- [x] 2.6 Bounded queue and backpressure
- [x] 2.7 First benchmarks

**Phase 3: Distributed execution**

- [ ] 3.1 Docker and Redis
- [ ] 3.2 Redis Streams producer
- [ ] 3.3 Redis Streams consumer
- [ ] 3.4 Worker process
- [ ] 3.5 Multiple workers

**Phase 4: Persistence and reliability**

- [ ] 4.1 PostgreSQL schema and migrations
- [ ] 4.2 Durable execution state
- [ ] 4.3 Transactional outbox
- [ ] 4.4 Timeouts and cancellation
- [ ] 4.5 Retries
- [ ] 4.6 Worker recovery
- [ ] 4.7 Idempotency

**Phase 5: AI integration**

- [ ] 5.1 Provider contract and mock provider
- [ ] 5.2 Cohere integration
- [ ] 5.3 Five demonstration agents
- [ ] 5.4 Usage tracking
- [ ] 5.5 Budget enforcement

**Phase 6: Observability and experiments**

- [ ] 6.1 Structured logging
- [ ] 6.2 Metrics
- [ ] 6.3 Distributed tracing
- [ ] 6.4 Fault injection
- [ ] 6.5 Reliability benchmarks

**Phase 7: Developer-facing product**

- [ ] 7.1 SDK refinement
- [ ] 7.2 REST API
- [ ] 7.3 Installation experience
- [ ] 7.4 Dashboard (optional)
- [ ] 7.5 Release preparation

If time runs short, protect Phases 0 to 4 plus a demonstration using the mock
provider.

## Decisions so far

| Decision | Reason |
|---|---|
| C++23 instead of the C# in the original plan | Owner's choice; exposes concurrency and resource management directly |
| CMake with Ninja | Works on Windows and Linux |
| GoogleTest through FetchContent, pinned by checksum | Reproducible, with no system-wide installation |
| Separate types for workflow, task and handler IDs | Mixing them up becomes a compile error |
| `std::expected` for invalid input | Bad input is an ordinary outcome, not an exception |
| Reject empty workflows and repeated dependencies | Both are almost certainly mistakes, and silence would hide them |
| Kahn's algorithm inside graph construction | Not recursive, cannot be skipped, and its counts suit the scheduler |
| Handlers are `std::function` objects found by name | Simple to write, and names can be sent to other processes |
| Task outputs are text | They must be stored and sent between processes later |
| After a failure, skip dependents and run the rest | Keeps useful work from unrelated branches |
| GitHub Actions for Linux and ThreadSanitizer | MSVC lacks ThreadSanitizer, and nothing needs installing locally |
| The thread pool finishes queued work before stopping | Accepted work should not vanish silently |
| Start each task as soon as it is ready, not level by level | A slow task does not delay unrelated ones |
| Limit active tasks per run, before they reach the pool | No thread is blocked while a task waits |
| FIFO by default, longest chain first as an option | Keeps existing behavior and lets benchmarks compare them |
| A full queue blocks the submitter | No task may be lost, and the caller waits anyway |
| Only the calling thread submits a run's tasks | Pool threads that wait for space in their own queue can deadlock |
| A small benchmark program instead of Google Benchmark | We measure milliseconds, so a new dependency is not justified |
| `daee` as the namespace | The full project name is too long to repeat in code |

Proposed libraries, each to be confirmed in the block that first needs it:
nlohmann/json, spdlog, redis-plus-plus, libpqxx, cpp-httplib and libcurl.

## Open items

| Item | Needed by |
|---|---|
| Push, then confirm that the benchmark program builds on Linux | Block 3.1 |
| Enable virtualization in the BIOS (it was reported as disabled) and install Docker | Phase 3 |
| Attempt the exercises and interview questions in LEARNING_LOG.md (optional) | Any time |

## Known bugs

None known.

## Technical debt and limitations

- GoogleTest is rebuilt separately for Debug and Release.
- The first configure needs internet access.
- Continuous integration covers Linux only.
- ThreadSanitizer cannot run on the Windows development machine.
- Graph and handler checks report only the first problem they find.
- A handler that never returns blocks the whole workflow. Timeouts and
  cancellation come in Block 4.4.
- The task limit applies to one run. Nothing yet limits all runs together, which
  AI provider calls will need in Phase 5.
- Running a workflow from work on the same thread pool can deadlock.
- Running out of memory during concurrent execution ends the program.
- Benchmarks use simulated work and have only been run on one Windows machine.
- Longest chain first counts tasks, not time, because durations are unknown.
- The thread pool's queue has no size limit unless one is requested.
- Work running on a pool with a limited queue must not submit to that pool,
  because it could deadlock.
- Each task receives its own copy of its inputs, which could be costly for large
  outputs.

## Deferred features

Dashboard, full budget reservations, semantic retrieval, additional AI
providers, command-line tool, C++ coroutines, package publishing, authentication
and Kubernetes.
