# Learning log

A study guide built from this project's own code. Each block adds one entry.
Interview questions are listed without answers so they can be practised.

- [Block 0.2: Minimal build setup](#block-02-minimal-build-setup)
- [Block 0.3: Learning documentation](#block-03-learning-documentation)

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
   ([src/core/CMakeLists.txt](src/core/CMakeLists.txt#L13)).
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
