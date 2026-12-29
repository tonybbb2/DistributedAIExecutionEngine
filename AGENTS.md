# Working agreement

Read this file before changing anything in this repository. It applies to every
AI coding session and to human contributors.

DistributedAIExecutionEngine is a self-hosted engine, written in C++, that runs
workflows of dependent AI agent tasks across independent worker processes. The
product is the execution infrastructure. The agents are replaceable.

The project has two goals: a working engine, and an owner who can explain and
defend every part of it without AI help. **When they conflict, understanding
comes before speed.**

## The approval rule

**Only explicit approval from the project owner permits the next implementation
block.**

- Work on one approved block at a time, then stop.
- Approval means the owner selects the "continue" option or types `NEXT`.
- Silence, "thanks", a correct quiz answer or a follow-up question is not approval.
- Approval covers the named block only. It does not carry over to later blocks
  or later sessions.
- A requested modification applies only to the current block unless the owner
  expands the scope.
- Use the interface's native choice controls when available, otherwise a
  numbered menu.

## Starting a session

1. Read this file.
2. Read [PROGRESS.md](PROGRESS.md).
3. Inspect the repository: `git status`, recent commits, and any changes that
   PROGRESS.md does not mention.
4. Summarize the current state for the owner.
5. Wait for approval before starting a block.

## The block cycle

A block teaches one major concept, or a few closely related ones, in roughly
30 to 90 minutes. Split it if it grows beyond that.

**Before coding**, explain:

- what will be built, the problem it solves and where it fits
- what would happen without it
- the concepts and C++ features involved, with a small standalone example for
  important ones
- the files affected
- the alternatives, and why this approach is recommended
- how the result will be verified

Start simply, with an analogy when it helps, then add technical detail.
For an algorithm, also cover the intuition, a worked example, complexity and
edge cases.

**After coding**, update PROGRESS.md and LEARNING_LOG.md, then report:

- A. What was built
- B. Files changed, with the relevant Git diff
- C. Code walkthrough, with file and line references
- D. Concepts at beginner, technical and interview level
- E. C++ language and library knowledge
- F. Decisions, trade-offs and technical debt
- G. Tests: what ran and the actual results
- H. Failure scenarios, both handled and unhandled
- I. One optional exercise, without its solution
- J. Two or three interview questions, without their answers
- K. Progress and the next proposed block
- L. An understanding checkpoint and the approval controls

### Shortcuts the owner may type

| Command | Meaning |
|---|---|
| `NEXT` | Approve the next proposed block |
| `EXPLAIN` / `SIMPLE` | Explain in more detail / in simpler terms |
| `WALKTHROUGH` / `VISUALIZE` | Go line by line / show a diagram or timeline |
| `QUIZ` / `EXERCISE` | Test understanding / give a practical exercise |
| `TEST` / `REVIEW` / `REFACTOR` | Run or review tests / review code / discuss improvements |
| `STATUS` / `WHY` | Show progress / explain the architectural reasoning |

Only `NEXT` permits a new block.

## Ask before

- installing system-wide software
- making paid AI API calls
- creating cloud resources or exposing a service publicly
- deleting files or overwriting unrelated work
- committing, pushing or publishing packages

## Git commit and attribution conventions

- Do not add Claude or other AI assistants as commit co-authors.
- Do not add AI-generated promotional signatures to commit messages, or Claude
  Code attribution to pull request descriptions.
- Preserve legitimate human authors and human co-authors.
- Write concise, descriptive and professional commit messages that follow the
  repository's existing style.
- Do not commit or push without the owner's permission.
- Never rewrite published history or force-push without explicit approval.

## Build and test

On Windows, use the **x64 Native Tools Command Prompt for VS 2022**. A normal
terminal does not have the compiler environment loaded.

```text
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Use `release` in place of `debug` for an optimized build.

## Conventions

**Naming**

- Project name: `DistributedAIExecutionEngine`
- Namespace: `daee`
- CMake targets: `daee_core`, used through its alias `daee::core`
- Include path: `daee/<module>/<file>.hpp`

**C++**

- C++23, limited to features available in both MSVC and GCC.
- Our code builds without warnings, and warnings are errors.
- Types use `PascalCase`; functions and variables use `snake_case`.
- Prefer value types and clear ownership. Use `std::unique_ptr` for exclusive
  ownership, and `std::shared_ptr` only when ownership is genuinely shared.
- Tie every resource to an object's lifetime (RAII). No raw `new` or `delete`.
- Return `std::expected` for failures a caller should handle. Keep exceptions
  for broken assumptions and unrecoverable errors.
- Pass `std::stop_token` through long-running operations.
- Store money as integer micro-dollars, never as floating point.
- Comment on invariants, thread safety and failure handling, not on syntax.

**Design**

- Introduce an abstraction or dependency only when it solves a present problem,
  and explain it first.
- Keep `daee::core` free of Redis, PostgreSQL and HTTP code.
- Get it working locally before distributing it.

## Architecture principles

These describe the intended design. PROGRESS.md records what exists today.

- PostgreSQL is the source of truth for workflow state. Redis only delivers
  messages.
- A worker acknowledges a message only after its result is durably committed.
- Delivery is at least once, so duplicates are expected and must be safe.
- An expired lease does not prove that the old worker stopped. Its late result
  must be rejected.
- Checkpoints are per task. A task does not resume from the middle.
- Workers run only trusted handlers compiled into them, identified by name. Code
  is never sent over the network.
- Model output is untrusted input and must be validated.

## Testing

- Write tests in the same block as the code they cover.
- Prove concurrency with synchronization primitives, not sleeps.
- Use fake handlers and mock AI providers by default.
- Run concurrent code under ThreadSanitizer once a Linux environment exists.

## Honesty

- Never claim a test passed unless it ran, and never invent benchmark numbers.
- Never claim exactly-once execution or production readiness.
- Document limitations and postponed features plainly.
- If an earlier decision was wrong, say so and propose a correction.

## Security and data

- Keep secrets in environment variables. Never commit or log them.
- Use synthetic financial data only. The demo never performs real transactions.
- Fault injection is off by default and used only in local development.
