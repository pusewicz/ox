# ox

A C23 framework for 2D games. The design is in `docs/DESIGN.md`. Read it
before you change the architecture, and do not edit it unless the user asks.

## Commands

- `rake setup`: point git at `.githooks`. Run once per clone.
- `rake build`, `rake test`: debug build and tests.
- `rake sanitize`: tests under ASan and UBSan.
- `rake format`, `rake format:check`: clang-format.
- `rake lint`: clang-tidy, warnings are errors. It runs `lint:sources` and
  `lint:fixtures`.
- `rake lint:fixtures`: clang-tidy on each `test/lint_fail/` file, with one
  result line for each file.
- `rake check`: all of the above. The commit hook and the Stop hook run it.

## Layout

- `include/`: public headers. `src/`: library code. `test/`: tests.
- `test/compile_fail/`: files that must not compile. A CTest builds each one
  and checks for the expected diagnostic. clang-tidy skips them.
- `test/lint_fail/`: files that must not pass lint. `rake lint` runs clang-tidy
  on each one and checks for exactly one `custom-scalar-types` error.
- `test/lint_pass/`: system macros and system headers that lint must accept.
- `test/lint_system/`: a fake system header for the lint fixtures.
- `test/gate/`: fixture that proves the allocation gate fails. The gate
  (`cmake/check_allocation_calls.cmake`) is a CTest. It rejects C library
  allocation calls in all `ox` objects except `src/heap.c`.
- `tools/hooks/`: Ruby helpers shared by `.githooks/` and `.claude/hooks/`.

## Hooks

- `.githooks/pre-commit`: blocks `TODO-UPDATE-COMMENT` markers and unformatted
  staged C. When code or build files are staged, it refuses unstaged or
  untracked code, then runs `rake check`.
- `.claude/hooks/format.rb` (PostToolUse): formats each C file you edit.
- `.claude/hooks/verify.rb` (Stop, SubagentStop): runs `rake check` when code or
  build files are dirty and their content changed since the last pass.
- `.claude/hooks/git_guard.rb` (PreToolUse): denies destructive git commands and
  `--no-verify`; asks before `git commit` and `git push`.

## CI

- `.github/workflows/ci.yml` tests GCC 15 and 16, Clang 20 and 23, Apple Clang,
  clang-cl 20 and 23, and Emscripten. The reasons are in `docs/adr/0001`.
- The lint job pins clang-format and clang-tidy 23. Use the same major version
  on your computer, or the format check fails in CI.
- Run `actionlint` after you change a workflow.

## Communication

- Write all replies, docs, commit messages, and PR text in ASD-STE100
  Simplified Technical English: short sentences, one instruction per sentence,
  active voice, one meaning per word.
- Keep replies compact. Give the result first. Do not repeat the request or
  narrate steps.

## Rules

- Write tests first. Each change is verified by `rake check` before it is done.
- Use the types in `include/ox/types.h` (`docs/adr/0002`). `rake lint` rejects
  `int`, `size_t`, `uint32_t` and the other C names. `char`, `bool` and `void`
  are permitted.
- In public headers, spell attributes with double underscores, for example
  `[[__nodiscard__]]` and `[[__gnu__::__format__(__printf__, 1, 2)]]`. A Game
  macro can replace a bare word such as `nodiscard`, but not a reserved name.
  `.c` files use the bare spelling.
- Never bypass hooks.

## Agent skills

### Issue tracker

GitHub Issues on pusewicz/ox, through the `gh` CLI. See
`docs/agents/issue-tracker.md`.

### Triage labels

The five default labels: needs-triage, needs-info, ready-for-agent,
ready-for-human, wontfix. See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: `GLOSSARY.md` and `docs/adr/` at the repo root. See
`docs/agents/domain.md`.
