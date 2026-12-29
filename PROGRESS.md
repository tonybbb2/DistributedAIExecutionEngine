# Progress

Last updated: 2026-12-28

## Current state

| | |
|---|---|
| Current phase | Phase 0, Foundations: all blocks complete |
| Last completed block | 0.3 Learning documentation |
| Block in progress | None |
| Next proposed block | 1.1 Domain models |
| Approval for next block | **Not given** |

What works today: the project builds and runs one test. There is no workflow
functionality yet.

## Test status

| Configuration | Result | Last run |
|---|---|---|
| Windows, MSVC 19.44, Debug | 1 of 1 passed | 2026-12-28 |
| Windows, MSVC 19.44, Release | 1 of 1 passed | 2026-12-28 |
| Linux, GCC or Clang | Never run | |

Benchmarks: none yet.

## Roadmap

**Phase 0: Foundations**

- [x] 0.1 Environment inspection
- [x] 0.2 Minimal build setup
- [x] 0.3 Learning documentation

**Phase 1: Core workflow engine**

- [ ] 1.1 Domain models
- [ ] 1.2 Graph representation and validation
- [ ] 1.3 Cycle detection and topological sorting
- [ ] 1.4 Handler registration
- [ ] 1.5 Sequential executor

**Phase 2: Local concurrency**

- [ ] 2.1 Threads, data races and locks
- [ ] 2.2 Thread pool
- [ ] 2.3 Concurrent workflow execution
- [ ] 2.4 Bounded concurrency
- [ ] 2.5 Scheduling policies
- [ ] 2.6 Bounded queue and backpressure
- [ ] 2.7 First benchmarks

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
| `daee` as the namespace | The full project name is too long to repeat in code |

Proposed libraries, each to be confirmed in the block that first needs it:
nlohmann/json, spdlog, redis-plus-plus, libpqxx, cpp-httplib, libcurl and
Google Benchmark.

## Open items

| Item | Needed by |
|---|---|
| Choose a Linux environment (WSL2 or GitHub Actions) for ThreadSanitizer, which MSVC lacks | Phase 2 |
| Enable virtualization in the BIOS (it was reported as disabled) and install Docker | Phase 3 |
| Attempt the Block 0.2 exercise and interview questions (optional) | Any time |

## Known bugs

None known.

## Technical debt and limitations

- GoogleTest is rebuilt separately for Debug and Release.
- The first configure needs internet access.
- There is no continuous integration.

## Deferred features

Dashboard, full budget reservations, semantic retrieval, additional AI
providers, command-line tool, C++ coroutines, package publishing, authentication
and Kubernetes.
